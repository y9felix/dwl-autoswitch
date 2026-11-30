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

EN_TO_KEY = {en: key for key, en, _ in KEY_TO_EN_RU if en >= 0}
RU_TO_KEY = {ru: key for key, _, ru in KEY_TO_EN_RU if ru >= 0}
KEY_MAP = {key: (en, ru) for key, en, ru in KEY_TO_EN_RU}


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


def score_seq(seq, start_tbl, end_tbl, bg_tbl, bad_pen=-12):
    if not seq:
        return 0
    s = 0
    if seq[0] >= 0:
        s += start_tbl[seq[0]]
    else:
        s += bad_pen
    for a, b in zip(seq, seq[1:]):
        if a >= 0 and b >= 0:
            s += bg_tbl[a][b]
        else:
            s += bad_pen
    if seq[-1] >= 0:
        s += end_tbl[seq[-1]]
    else:
        s += bad_pen
    return s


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


KEY_CODES = {
    "q": 16, "w": 17, "e": 18, "r": 19, "t": 20, "y": 21, "u": 22, "i": 23,
    "o": 24, "p": 25, "[": 26, "]": 27, "a": 30, "s": 31, "d": 32, "f": 33,
    "g": 34, "h": 35, "j": 36, "k": 37, "l": 38, ";": 39, "'": 40, "`": 41,
    "z": 44, "x": 45, "c": 46, "v": 47, "b": 48, "n": 49, "m": 50, ",": 51,
    ".": 52,
}


def train_trigrams(en_words, ru_words, top_k=1024, tbl_size=2048, scale=2.0):
    from collections import defaultdict
    en_cnt = defaultdict(float)
    ru_cnt = defaultdict(float)
    tot_en = 0.0
    tot_ru = 0.0

    for seq, w in en_words:
        if len(seq) < 3:
            continue
        kcs = [KEY_CODES[EN_TO_KEY[x]] for x in seq]
        for a, b, c in zip(kcs, kcs[1:], kcs[2:]):
            en_cnt[(a, b, c)] += w
            tot_en += w

    for seq, w in ru_words:
        if len(seq) < 3:
            continue
        kcs = [KEY_CODES[RU_TO_KEY[x]] for x in seq]
        for a, b, c in zip(kcs, kcs[1:], kcs[2:]):
            ru_cnt[(a, b, c)] += w
            tot_ru += w

    all_keys = set(en_cnt) | set(ru_cnt)
    n_keys = len(all_keys)
    scored = []
    for k in all_keys:
        ce = en_cnt.get(k, 0.0)
        cr = ru_cnt.get(k, 0.0)
        pe = (ce + 1.0) / (tot_en + n_keys)
        pr = (cr + 1.0) / (tot_ru + n_keys)
        llr = max(-12, min(12, int(round(scale * math.log2(pe / pr)))))
        if llr != 0:
            scored.append(((ce + cr) * abs(llr), k, llr))

    scored.sort(reverse=True)
    tbl = [0] * tbl_size
    for _, (k1, k2, k3), llr in scored[:top_k]:
        key18 = ((k1 & 0x3F) << 12) | ((k2 & 0x3F) << 6) | (k3 & 0x3F)
        slot = (key18 << 8) | (llr & 0xFF)
        idx = ((key18 * 2654435761) >> 21) & (tbl_size - 1)
        while tbl[idx] != 0:
            idx = (idx + 1) & (tbl_size - 1)
        tbl[idx] = slot
    return tbl


def fmt_trigrams(tbl):
    lines = [f"static const uint32_t as_trigram[{len(tbl)}] = {{"]
    for i in range(0, len(tbl), 8):
        chunk = ", ".join(f"0x{x:08x}U" for x in tbl[i:i + 8])
        lines.append(f"\t{chunk},")
    lines.append("};")
    return "\n".join(lines)


def main():
    en_path = sys.argv[1] if len(sys.argv) > 1 else "/tmp/train_corpora/en_50k.txt"
    ru_path = sys.argv[2] if len(sys.argv) > 2 else "/tmp/train_corpora/ru_50k.txt"

    en_words = load_words(en_path, EN_IDX)
    ru_words = load_words(ru_path, RU_IDX)

    en_train = en_words[0::2]
    en_held = en_words[1::2]
    ru_train = ru_words[0::2]
    ru_held = ru_words[1::2]

    en_s, en_e, en_bg = train_model(en_train, 26)
    ru_s, ru_e, ru_bg = train_model(ru_train, 33)

    # Fold yo (32) from ye (5) when sparse in subtitle corpora
    ru_s[32] = max(-32, ru_s[5] - 2)
    ru_e[32] = max(-32, ru_e[5] - 2)
    for j in range(33):
        ru_bg[32][j] = ru_bg[5][j]
        ru_bg[j][32] = max(-32, ru_bg[j][5] - 2)
    ru_bg[32][32] = -32

    en_margins = []
    for seq, _ in en_held[:5000]:
        keys = [EN_TO_KEY[x] for x in seq]
        ru_seq = [KEY_MAP[k][1] for k in keys]
        en_sc = score_seq(seq, en_s, en_e, en_bg)
        ru_sc = score_seq(ru_seq, ru_s, ru_e, ru_bg)
        en_margins.append(en_sc - ru_sc)

    ru_margins = []
    for seq, _ in ru_held[:5000]:
        keys = [RU_TO_KEY[x] for x in seq]
        en_seq = [KEY_MAP[k][0] for k in keys]
        en_sc = score_seq(en_seq, en_s, en_e, en_bg)
        ru_sc = score_seq(seq, ru_s, ru_e, ru_bg)
        ru_margins.append(ru_sc - en_sc)

    print(f"/* Held-out EN mean(en-ru): {sum(en_margins)/len(en_margins):.2f}, "
          f"RU mean(ru-en): {sum(ru_margins)/len(ru_margins):.2f} */")
    print(fmt_1d("as_en_start", en_s))
    print(fmt_1d("as_en_end", en_e))
    print(fmt_2d("as_en_bigram", en_bg))
    print(fmt_1d("as_ru_start", ru_s))
    print(fmt_1d("as_ru_end", ru_e))
    print(fmt_2d("as_ru_bigram", ru_bg))
    tri_tbl = train_trigrams(en_train, ru_train)
    print(fmt_trigrams(tri_tbl))


if __name__ == "__main__":
    main()
