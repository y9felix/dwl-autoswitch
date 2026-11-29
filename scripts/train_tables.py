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


if __name__ == "__main__":
    main()
