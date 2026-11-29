# dwl-autoswitch v0.2.2 Design

## Intent & Why
Recover high-frequency 3-letter Russian words (`моя`, `раз`, `вас`, `для`, `кто`, `как`), smooth the `< 0` threshold cliff (`new`, `knew`, `его`, `наш`, `идти`), add RU->US vowel-less awareness (`him` = `ршь`), and fix trailing `!`/`?`/ellipsis, all-caps RU openers (`ХОРОШО`), and US trailing `,`/`.` (`клуб` = `rke,`) without sacrificing `hdtv` or CLI safety.

## Goals, Non-Goals, Anti-Goals
- **Goals:** Lower `!has_en_vowel` floor to `0` for `len == 3` (keep `10` for `len == 4` to protect `hdtv`); replace `< 0` 48-point cliff with `margin - 2 * target`; add `!s.has_ru_vowel && s.has_en_vowel && s.en >= 0` RU->US path; exempt trailing `!`/`?` and repeated `.`/`/` from `as_is_code_or_symbol_key`; allow `allow_ru_cap` before shifted letters (`ХОРОШО`); scope trailing `,`/`.` `skip_en` to `AS_LAYOUT_RU`.
- **Non-Goals:** Changing `len == 4` `hdtv` protection or adding trigram tables.
- **Anti-Goals:** Breaking `hdtv`, `ru,` (`кгб`), or 0% FP terminal/chat torture tests.

## Approaches Considered
1. **Targeted scoring & punctuation refinements in `autoswitch.h` (Chosen):** Zero extra memory, preserves `hdtv` and `ru,` protection, and directly targets the remaining Zipf and sentence edge cases.
2. **Drop `len == 4` floor too:** Rejected because it flips `hdtv`.

## Design (`autoswitch.h`)
1. **Vowelless & `< 0` Smoothing:**
   - In US `!s.has_en_vowel`: check `s.ru < (s.letters == 4 ? 10 : 0)`, and require `(s.ru - s.en) >= (s.letters == 3 ? margin + 14 : margin + 8)` so `plz` (`diff=25`) and `ltd` (`diff=27`) stay blocked while `кто`, `для`, `вас`, `раз`, `моя` recover.
   - Replace `(target - active) < 48` when `target < 0` with `(target - active) < (margin - 2 * target)` for both US and RU.
   - In RU layout, when `s.words == 1 && !s.has_ru_vowel && s.has_en_vowel && !s.hard_ru && s.en >= 6`, allow flip (catches `him` = `ршь` while keeping `кгб`/`млн` safe).
2. **Trailing Punctuation & Casing:**
   - Exempt trailing `!` (`Shift+KEY_1`), `?` (`Shift+KEY_7`), `KEY_SLASH`, and repeated trailing `KEY_DOT` (`..`/`...`, never a single trailing `KEY_DOT` so Russian `ю` in `знаю`/`мою` stays intact) when `cur_word_len > 0` and only trailing punctuation follows to word end.
   - Set `allow_ru_cap = (cur_word_len == 0 && i + 1 < len && !buf[i + 1].is_space)` (allowing `ХОРОШО` while `all_caps && letters <= 5` still skips short acronyms).
   - Apply trailing `,`/`.` `skip_en` when `active_layout == AS_LAYOUT_US || cur_word_len > 5` so `клуб` (`rke,`, 4 chars in RU) is penalized normally while `hello.` (6 chars in RU) and US trailing `,`/`.` still pass.
