#!/usr/bin/env python3
import math
import sys

EN_ALPHA = "abcdefghijklmnopqrstuvwxyz"
RU_ALPHA = "абвгдежзийклмнопрстуфхцчшщъыьэюяё"

EN_IDX = {c: i for i, c in enumerate(EN_ALPHA)}
RU_IDX = {c: i for i, c in enumerate(RU_ALPHA)}

KEY_TO_EN_RU = [
    ("q", 16, 9), ("w", 22, 22), ("e", 4, 19), ("r", 17, 10),
    ("t", 19, 5), ("y", 24, 13), ("u", 20, 3), ("i", 8, 24),
    ("o", 14, 25), ("p", 15, 7), ("[", -1, 21), ("]", -1, 26),
    ("a", 0, 20), ("s", 18, 27), ("d", 3, 2), ("f", 5, 0),
    ("g", 6, 15), ("h", 7, 16), ("j", 9, 14), ("k", 10, 11),
    ("l", 11, 4), (";", -1, 6), ("'", -1, 29), ("`", -1, 32),
    ("z", 25, 31), ("x", 23, 23), ("c", 2, 17), ("v", 21, 12),
    ("b", 1, 8), ("n", 13, 18), ("m", 12, 28), (",", -1, 1),
    (".", -1, 30),
]

RU_TO_EN = [-1] * 33
EN_TO_RU = [-1] * 26
for _k, _en, _ru in KEY_TO_EN_RU:
    RU_TO_EN[_ru] = _en
    if _en >= 0:
        EN_TO_RU[_en] = _ru

TRI_BOUND = 33
TRI_BASE = 34


def load_words(path, idx_map, power=0.5):
    words = []
    with open(path, "r", encoding="utf-8") as f:
        for line in f:
            parts = line.strip().split()
            if len(parts) != 2:
                continue
            w = parts[0].lower()
            try:
                cnt = float(parts[1])
            except ValueError:
                continue
            if len(w) < 2 or not all(c in idx_map for c in w):
                continue
            words.append(([idx_map[c] for c in w], cnt ** power))
    return words


def train_model(words, v_size, alpha=0.5, scale=4.0, lo=-32, hi=24):
    start_cnt = [0.0] * v_size
    end_cnt = [0.0] * v_size
    bg_cnt = [[0.0] * v_size for _ in range(v_size)]
    total_w = 0.0
    row_tot = [0.0] * v_size
    v_ref = 32.0
    p_end_ref = 0.20

    for seq, w in words:
        total_w += w
        start_cnt[seq[0]] += w
        end_cnt[seq[-1]] += w
        for a, b in zip(seq, seq[1:]):
            bg_cnt[a][b] += w
            row_tot[a] += w

    def score_prob(cnt, tot, ref):
        p = (cnt + alpha) / (tot + v_size * alpha)
        val = round(scale * math.log2(p / ref))
        return max(lo, min(hi, int(val)))

    start_tbl = [score_prob(start_cnt[i], total_w, 1.0 / v_ref) for i in range(v_size)]
    end_tbl = [
        score_prob(end_cnt[i], row_tot[i] + end_cnt[i], p_end_ref)
        for i in range(v_size)
    ]
    bg_tbl = [
        [score_prob(bg_cnt[i][j], row_tot[i] + end_cnt[i], 1.0 / v_ref)
         for j in range(v_size)]
        for i in range(v_size)
    ]
    return start_tbl, end_tbl, bg_tbl


def collect_trigrams(words, to_slot):
    bi = {}
    bi_tot = {}
    tri = {}
    tri_tot = {}
    tot_events = 0.0
    for seq, w in words:
        slots = [to_slot(x) for x in seq]
        padded = [TRI_BOUND] + slots + [TRI_BOUND]
        for i in range(2, len(padded)):
            a, b, c = padded[i - 2], padded[i - 1], padded[i]
            bi[(b, c)] = bi.get((b, c), 0.0) + w
            bi_tot[b] = bi_tot.get(b, 0.0) + w
            tri[(a, b, c)] = tri.get((a, b, c), 0.0) + w
            tri_tot[(a, b)] = tri_tot.get((a, b), 0.0) + w
            tot_events += w
    return bi, bi_tot, tri, tri_tot, tot_events


def train_trigrams(en_words, ru_words, top_k=1500, scale=4.0,
                   alpha_bi=0.5, k_smooth=20.0, clamp=14):
    en_bi, en_bi_tot, en_tri, en_tri_tot, en_tot = collect_trigrams(
        en_words, lambda x: EN_TO_RU[x]
    )
    ru_bi, ru_bi_tot, ru_tri, ru_tri_tot, ru_tot = collect_trigrams(
        ru_words, lambda x: x
    )

    def residual(t, bi, bi_tot, tri, tri_tot, v_size, valid_fn):
        a, b, c = t
        if not (valid_fn(a) and valid_fn(b) and valid_fn(c)):
            return 0
        p_bi = (bi.get((b, c), 0.0) + alpha_bi) / (bi_tot.get(b, 0.0) + v_size * alpha_bi)
        c_ab = tri_tot.get((a, b), 0.0)
        c_abc = tri.get((a, b, c), 0.0)
        p_tri = (c_abc + k_smooth * p_bi) / (c_ab + k_smooth)
        val = round(scale * math.log2(p_tri / p_bi))
        return max(-clamp, min(clamp, int(val)))

    valid_en = lambda s: s == TRI_BOUND or RU_TO_EN[s] >= 0
    valid_ru = lambda s: True

    scored = []
    for t in set(en_tri.keys()) | set(ru_tri.keys()):
        r_en = residual(t, en_bi, en_bi_tot, en_tri, en_tri_tot, 27, valid_en)
        r_ru = residual(t, ru_bi, ru_bi_tot, ru_tri, ru_tri_tot, 34, valid_ru)
        diff = abs(r_en - r_ru)
        if diff == 0:
            continue
        occ = en_tri.get(t, 0.0) / en_tot + ru_tri.get(t, 0.0) / ru_tot
        scored.append((occ * diff, t, r_en, r_ru))

    scored.sort(reverse=True)
    entries = []
    for _, (a, b, c), r_en, r_ru in scored[:top_k]:
        tid = (a * TRI_BASE + b) * TRI_BASE + c
        entries.append((tid, r_en, r_ru))
    entries.sort(key=lambda item: item[0])
    return entries


def fmt_1d(name, arr):
    vals = ", ".join(f"{x:3d}" for x in arr)
    return f"static const int8_t {name}[{len(arr)}] = {{\n\t{vals}\n}};"


def fmt_2d(name, mat):
    n = len(mat)
    lines = [f"static const int8_t {name}[{n}][{n}] = {{"]
    for row in mat:
        vals = ", ".join(f"{x:3d}" for x in row)
        lines.append(f"\t{{ {vals} }},")
    lines.append("};")
    return "\n".join(lines)


def fmt_trigrams(name, entries):
    lines = [f"static const struct as_trigram {name}[{len(entries)}] = {{"]
    for i in range(0, len(entries), 4):
        chunk = entries[i:i + 4]
        items = ", ".join(f"{{ {tid:5d}U, {re:3d}, {rr:3d} }}" for tid, re, rr in chunk)
        lines.append(f"\t{items},")
    lines.append("};")
    return "\n".join(lines)


def main():
    en_path = sys.argv[1] if len(sys.argv) > 1 else "scripts/en_50k.txt"
    ru_path = sys.argv[2] if len(sys.argv) > 2 else "scripts/ru_50k.txt"
    top_k = int(sys.argv[3]) if len(sys.argv) > 3 else 1500

    en_words = load_words(en_path, EN_IDX)
    ru_words = load_words(ru_path, RU_IDX)

    en_train = en_words[0::2]
    ru_train = ru_words[0::2]

    en_s, en_e, en_bg = train_model(en_train, 26)
    ru_s, ru_e, ru_bg = train_model(ru_train, 33)

    ru_s[32] = max(-32, ru_s[5] - 2)
    ru_e[32] = max(-32, ru_e[5] - 2)
    for j in range(33):
        ru_bg[32][j] = ru_bg[5][j]
        ru_bg[j][32] = max(-32, ru_bg[j][5] - 2)
    ru_bg[32][32] = -32

    tri_entries = train_trigrams(en_train, ru_train, top_k=top_k)

    print(fmt_1d("as_en_start", en_s))
    print(fmt_1d("as_en_end", en_e))
    print(fmt_2d("as_en_bigram", en_bg))
    print(fmt_1d("as_ru_start", ru_s))
    print(fmt_1d("as_ru_end", ru_e))
    print(fmt_2d("as_ru_bigram", ru_bg))
    print(fmt_trigrams("as_trigrams", tri_entries))


if __name__ == "__main__":
    main()
