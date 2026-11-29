# Real-World Typing Test Suite Design

## Intent & Why
Make `make test` verify actual end-to-end UTF-8 output under realistic typing (capitals, punctuation, backspaces, code-switching, terminal/code inputs, and memory safety) rather than only checking boolean flips on isolated lowercase words.

## Goals, Non-Goals, Anti-Goals
- **Goals:** Enable `-fsanitize=address,undefined` on `make test`; fix the `prev_wrong == 0` retroactive corruption bug in `tests/test_sentences.c`; build a virtual screen replay simulator in `tests/test_autoswitch.c` covering cold-start paragraphs, bilingual dev chat, a 0% FP terminal/code/chat torture suite, and messy editing/overflow/revert-ring wraparound.
- **Non-Goals:** Adding new corpus files to `tests/words/` or changing `autoswitch.h` behavior unless a real bug is uncovered by the new tests.
- **Anti-Goals:** Rigging tests to skip failing edge cases or breaking `cstyle` / strict C99 compliance.

## Approaches Considered
1. **Virtual screen replay simulator in `tests/test_autoswitch.c` + ASan/UBSan + `test_sentences.c` fix (Chosen):** Zero extra dependencies, tests real backspace/layout-toggle/replay UTF-8 fidelity, and runs under `make test` with sanitizers.
2. **External Python/Wayland integration harness:** Rejected as heavy and non-portable for `make test`.

## Design
1. **`Makefile`:** Add `SANFLAGS ?= -fsanitize=address,undefined` and pass `$(SANFLAGS)` to the `test` target compilation of `tests/test_autoswitch.c` so sanitizers run by default and can be overridden (`make test SANFLAGS=`).
2. **`tests/test_sentences.c`:** When a 2-word flip (`as.last_switch.len > len + 1`) occurs, toggle `prev_word` accounting cleanly: `if (prev_wrong)` decrement `wrong_words` (`en_wrong`/`ru_wrong` by `prev_is_ru`), `else` increment `wrong_words` (`en_wrong`/`ru_wrong` by `prev_is_ru`) — removing the bogus `if (prev_is_ru != is_ru)` re-increment.
3. **Virtual Screen Simulator (`tests/test_autoswitch.c`):**
   - Maintain a `char screen[1024]` UTF-8 buffer, active `layout`, and `caps_lock` state.
   - Render each physical keycode + `shifted` / `caps_lock` into UTF-8 under `layout` (US ASCII where CapsLock only uppercases `a–z`, and RU UTF-8 where CapsLock uppercases all 33 Cyrillic letters).
   - Handle `KEY_BACKSPACE` (erase last UTF-8 codepoint + `autoswitch_pop_backspace`), boundaries (`KEY_SPACE`/`KEY_ENTER` -> on flip, erase `last_switch.len - 1` codepoints, toggle `layout ^= 1`, replay `last_switch.keys`), and simulated `F11` revert (`autoswitch_record_revert`, erase `last_switch.len`, restore `orig_layout`, replay, `autoswitch_clear_revert`).
   - Assert exact expected UTF-8 output on:
     - **Cold-start paragraphs:** Multi-word EN->RU and RU->EN sentences with capitals (`Это`, `Хорошо`, `Жизнь`, `Было`), punctuation (`,`, `.`, `?`, `/`), contractions (`don't`, `it's`), and `Enter`.
     - **Bilingual dev chat:** Russian phrases with inline English terms that respect 2-word recovery and acronym guards (`пофиксил bug в основном`, `запушил fix на сервер`).
     - **Zero-FP torture suite:** Shell commands, C/HTML snippets, and EN/RU chat shorthand (`0` unintended flips).
     - **Messy editing:** Mid-word backspaces, backspace across space, double spaces, CapsLock (`PDF`/`HTTP` vs `ПРИВЕТ`), 70-char URL overflow + backspace + next word, and revert-ring wraparound (`>32` entries).
