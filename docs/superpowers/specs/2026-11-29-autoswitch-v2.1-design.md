# dwl-autoswitch v0.2.1 Design

## Intent & Why
Eliminate the 1-element OOB write and long-token overflow bug, remove the `v_size` EN/RU score bias in `train_tables.py`, fix punctuation/capitalized-RU/CapsLock edge cases, and recover EN-in-RU and RU-in-US recall without losing `hdtv` or CLI safety.

## Goals, Non-Goals, Anti-Goals
- **Goals:** Fix `last_switch.keys` OOB write and `overflowed` handling; fix `v_size` bias + Markov `P(end | char)` in `train_tables.py`; calibrate vowelless `s.ru` floor for `hdtv` on retrained tables; relax `target < 0` veto when `(target - active) >= 32`; allow capitalized `Х, Ж, Э, Б, Ю, Ё` at `cur_word_len == 1`; ignore trailing `/` in US and trailing `,`/`.` + valid contraction `'` in EN scoring; expand safe 2-letter allowlist (`go`, `by`, `hi` in `en_pairs`; collision-checked `ru_pairs`); swallow unmatched Space/Enter release and track CapsLock (`shift ^ caps`) in `dwl_autoswitch.h`; mark `autoswitch.h` helpers `static inline`.
- **Non-Goals:** Multi-layout (`>2`) dynamic XKB group resolution, trigram hash tables, or modifying `tests/words/ru_1000.txt`.
- **Anti-Goals:** Breaking `hdtv` protection, introducing CLI/valid-word FPs in `ru_pairs`, or training on `tests/words/`.

## Approaches Considered
1. **Targeted v0.2.1 fixes across `train_tables.py`, `autoswitch.h`, and `dwl_autoswitch.h` (Chosen):** Keeps the existing single-header zero-alloc C99 architecture and ~2 KB footprint while fixing every verified safety, bias, and UX gap.
2. **Keep v0.2.0 + only OOB fix:** Rejected because it leaves the `+1.38`/char RU bias, `s.en < 0` misses, and `Это`/`ghbdtn/` failures unresolved.

## Design
1. **Safety & Buffer (`autoswitch.h`):**
   - Size `last_switch.keys[AS_MAX_KEYS + 1]` so `last_switch.keys[as->len]` never writes out of bounds.
   - Add `uint8_t overflowed` to `struct autoswitch_state`: when a single word reaches max buffer capacity, set `overflowed = 1` and ignore chars (keeping `overflowed = 1` across BackSpace; clearing only on boundary/reset) instead of splitting mid-word.
   - Add `uint8_t upper` (`shifted ^ caps`) alongside raw `uint8_t shifted` in `struct as_key` (zero extra struct size): use raw `shifted` for `as_is_code_or_symbol_key()` and replay, and `upper` for `all_caps`/`has_camel`.
   - Mark internal static functions `static inline` to silence `-Wunused-function` in `make bench`.
2. **Balanced Training (`scripts/train_tables.py` + `autoswitch.h`):**
   - Use a shared baseline constant (`V_ref = 32`) in `score_prob()` for `start_tbl` and `bg_tbl` (`row_tot[i] + end_cnt[i]` denominator so probabilities sum to 1) for both EN (`26`) and RU (`33`) so RU gets no `+1.38`/char offset.
   - Compute `end_tbl` as Markov `P(end | char = i) = end_cnt[i] / (row_tot[i] + end_cnt[i])` normalized against a shared reference end rate (`P_end_ref = 0.20`, i.e., `round(scale * log2(P(end | i) / 0.20))`) so word-end scores don't inflate by `+12`.
   - Verify `mean(en - ru)` vs `mean(ru - en)` on balanced held-out text; recalibrate the `hdtv` vowelless `s.ru` floor against the retrained tables.
3. **Scoring, Punctuation & Allowlist (`autoswitch.h`):**
   - Relax `s.words == 1 && target < 0` veto: allow flip if `(target - active) >= 48`.
   - Allow shifted `[`, `;`, `'`, `,`, `.`, `` ` `` at `cur_word_len == 1` when followed by lowercase letters (`Это`, `Хорошо`, `Жизнь`, `Было`), keeping shifted `]` (`}`) rejected since `Ъ` never starts a Russian word: do **not** set `hard_ru = 1` on these shifted opening keys, and treat them as neutral opening punctuation in `en_score` (no `-12` penalty, so `"hello`, `{foo`, `<div`, `~user` stay EN) while scoring them as Russian letters in `ru_score`.
   - Ignore trailing `KEY_SLASH` (`cur_word_len > 0` at word end) in US; in `en_score` **only** (keep `ru_score` unchanged so Russian words ending in `б`/`ю` keep their end scores), skip trailing `KEY_COMMA`/`KEY_DOT` and valid contraction `KEY_APOSTROPHE` instead of penalizing `-24`.
   - Add `go`, `by`, `hi` to `en_pairs` and collision-safe RU words (`та`, `те`, `ни`, `ты`, `до`, `по`, `со`) to `ru_pairs`.
4. **Wayland Glue (`dwl_autoswitch.h`):**
   - Track `swallow_release_keycode` for consumed `KEY_SPACE`/`KEY_ENTER` presses so the matching physical release is swallowed; clear `swallow_release_keycode = 0` inside `autoswitch_reset_all()`.
   - Pass effective uppercase (`(group->mods & WLR_MODIFIER_SHIFT) != 0` XOR CapsLock locked state) as `upper` while keeping raw `shifted` for replay.
