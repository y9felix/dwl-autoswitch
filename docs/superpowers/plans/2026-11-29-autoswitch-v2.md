# dwl-autoswitch v0.2.0 Implementation Plan

> **For agentic workers:** REQUIRED SUB-SKILL: Use superpowers:subagent-driven-development (recommended) or superpowers:executing-plans to implement this plan task-by-task. Steps use checkbox (`- [ ]`) syntax for tracking.

**Goal:** Upgrade `autoswitch.h` and `dwl_autoswitch.h` to fix vowelless/hard-signal/`ё` blind spots, train alphabet-balanced `int8_t` bigram and word-boundary tables, isolate 2-word cross-contamination, add per-word casing guards and a directional 2-letter allowlist, and add a 32-entry `F11` revert hash ring.

**Architecture:** All scoring, word-boundary isolation, allowlist matching, and revert-ring state live inside `autoswitch.h` (`struct autoswitch_state`) so everything is unit-testable in `tests/test_autoswitch.c` without `wlroots`. An offline Python trainer generates the static `int8_t` tables from independent EN/RU corpora, and `dwl_autoswitch.h` only wires `revertautoswitch()` to `autoswitch_record_revert()`.

**Tech Stack:** C99 (`-std=c99 -Wpedantic -Wall -Wextra -Wdeclaration-after-statement -Werror=strict-prototypes`), Python 3 (offline trainer only), GNU Make, `dwl` (`wlroots`).

**Spec:** [2026-11-29-autoswitch-v2-design.md](file:///usr/local/src/dwl-autoswitch/docs/superpowers/specs/2026-11-29-autoswitch-v2-design.md)

## Global Constraints
- C99 strict flags (`-std=c99 -Wpedantic -Wall -Wextra -Wdeclaration-after-statement -Werror=strict-prototypes`), zero compiler warnings, zero comments in C code, `cstyle`-clean.
- Zero heap allocations in `autoswitch.h`; keep total static tables compact (~2 KB).
- Offline training must NOT read `tests/words/en_1000.txt` or `tests/words/ru_1000.txt` (test set stays strictly held-out).
- Do not break `tests/test_autoswitch.c` existing tests or regress `dwl` compilation.

## Review Focus
- `Hello World` (2-word Title Case in US and RU layouts) must not be misclassified as `camelCase` and skipped.
- `don't` and `hello,` in US layout must not trigger `hard_ru`, while `t'c` (`еэс`) and `ru,` (`кгб`) in RU layout must not false-positive to US.
- Reverting a token via `autoswitch_record_revert()` after `Space` or `Enter` must block re-flipping that token in the same layout on either `Space` or `Enter`, while still allowing it in the opposite layout.
- Typing `others ваш` or `instantly октябрь` (valid/unflipped word 1 + mistyped word 2) must flip only `word2` without dragging `word1`.
- Typing Unix CLI commands (`ls`, `cd`, `rg`, `cp`, `mv`, `rm`, `vi`, `ps`, `df`, `du`, `ip`, `id`, `go`, `sh`, `su`, `dd`, `ln`, `wc`, `tr`, `cc`, `ld`, `ar`, `nm`, `jq`, `fd`) in RU or US layout must never false-trigger the 2-letter allowlist.

---

### Task 1: Offline Corpus Trainer & Full-Precision Tables

**Files:**
- Create: `scripts/train_tables.py`
- Modify: `autoswitch.h:71-135` (`as_en_bigram`, `as_ru_bigram`, new `as_en_start`, `as_en_end`, `as_ru_start`, `as_ru_end`), `autoswitch.h:206-294` (`as_score_slice`)
- Test: `tests/test_autoswitch.c`

**Interfaces:**
- Produces: `static const int8_t as_en_bigram[26][26]`, `as_ru_bigram[33][33]`, `as_en_start[26]`, `as_en_end[26]`, `as_ru_start[33]`, `as_ru_end[33]`.

- [ ] **Step 1: Write `scripts/train_tables.py` to compute alphabet-normalized `log2` bigrams and `^c`/`c$` boundary tables**

Use independent EN/RU frequency corpora (excluding `tests/words/`), smooth counts, compute `round(scale * log2(V * P(c2 | c1)))` clamped to `int8_t` range (e.g. `[-32, +24]`) so 26-letter EN and 33-letter RU share the same uniform lift baseline, fold or train `ё` (`32`), and verify `mean(en_score - ru_score)` is near 0 on balanced held-out EN/RU text before printing C99 arrays.

- [ ] **Step 2: Run trainer and update tables + boundary scoring in `autoswitch.h`**

Replace `as_en_bigram` and `as_ru_bigram` with the generated arrays, add `as_en_start`, `as_en_end`, `as_ru_start`, `as_ru_end`, and update `as_score_slice()` to add start scores at `cur_word_len == 1` and end scores at word boundaries (`is_space` or `i + 1 == len`). Scale `ent->en == -1` penalty on both incoming (`prev_en >= 0`) and outgoing (`prev_en == -1` -> `ent->en >= 0` or boundary) transitions.

- [ ] **Step 3: Run `make test` and `make bench` to verify compilation and baseline**

Run: `cd /usr/local/src/dwl-autoswitch && make test bench`
Expected: `test_autoswitch` passes with 0 warnings; record `test_words` and `test_sentences` numbers.

- [ ] **Step 4: Commit**

```bash
git add scripts/train_tables.py autoswitch.h
git commit -m "feat: train full-precision bigram and boundary tables"
```

---

### Task 2: Vowelless Guard, Symmetric Hard Signals, Casing & `as_ru_impossible_pair()`

**Files:**
- Modify: `autoswitch.h:167-337` (`as_ru_impossible_pair`, `as_slice_score`, `as_score_slice`, `autoswitch_should_flip`, `as_word_clearly_valid`)
- Test: `tests/test_autoswitch.c`

**Interfaces:**
- Consumes: Task 1 tables and scale.
- Produces: Updated `struct as_slice_score`, `autoswitch_should_flip()`, `as_word_clearly_valid()`.

- [ ] **Step 1: Write failing unit tests in `tests/test_autoswitch.c`**

Add assertions to `test_detector()` for:
- Vowelless-in-US Russian words: `check_flip("brhf", AS_LAYOUT_US, 1);` (`икра`), `check_flip("vsnm", AS_LAYOUT_US, 1);` (`мыть`), `check_flip("gbnm", AS_LAYOUT_US, 1);` (`пить`)
- Symmetric `hard_ru` in RU layout: `check_flip("t'c", AS_LAYOUT_RU, 0);` (`еэс`), `check_flip("ru,", AS_LAYOUT_RU, 0);` (`кгб`)
- Contractions & punctuation in US layout: `check_flip("don't", AS_LAYOUT_US, 0);`, `check_flip("hello,", AS_LAYOUT_US, 0);`
- `ё` words: `check_flip("`krf", AS_LAYOUT_US, 1);` (`ёлка`)
- Casing: `check_flip("getItem", AS_LAYOUT_US, 0);`, `check_flip("PDF", AS_LAYOUT_US, 0);`, `check_flip("HTTP", AS_LAYOUT_RU, 0);`, `check_flip("Hello World", AS_LAYOUT_US, 0);`, `check_flip("GHBDTN", AS_LAYOUT_US, 1);`

- [ ] **Step 2: Run `make test` to verify the new assertions fail**

Run: `cd /usr/local/src/dwl-autoswitch && make test`
Expected: FAIL on `brhf`, `t'c`, `getItem`, etc.

- [ ] **Step 3: Update `as_ru_impossible_pair()`, `as_score_slice()`, `autoswitch_should_flip()`, and `as_word_clearly_valid()` in `autoswitch.h`**

- Separate `has_en_vowel` and `has_ru_vowel` in `struct as_slice_score`.
- Compute `hard_en` and `hard_ru` regardless of `active_layout`; in `autoswitch_should_flip()`, return `0` if `s.hard_ru` (when RU) or `s.hard_en` (when US).
- Allow mid-word `'` in EN only before valid contraction suffixes (`t`, `s`, `m`, `d`, `re`, `ve`, `ll`).
- Add `26`, `28`, `9` (`ъ`, `ь`, `й`) to `prev_ru` in `as_ru_impossible_pair()` and remove `жю`/`шю` from `hard_en`.
- Track per-word `shifted` (`cur_word_len > 1`): mark `has_camel` if lowercase + mid-word uppercase seen, and `all_caps` if every letter in the word is shifted; skip `has_camel` and `all_caps && letters <= 5`.
- Fold `ё` (`32`) -> `е` (`5`) if not using distinct `ё` rows, and rescale all legacy thresholds (`-3`, `2`, `4`, `5`, `6`) to length-aware margin `base + k * letters`.

- [ ] **Step 4: Run `make test` and `make bench`**

Run: `cd /usr/local/src/dwl-autoswitch && make test bench`
Expected: All `test_autoswitch` assertions pass; compare `test_words` and `test_sentences` against Task 1.

- [ ] **Step 5: Commit**

```bash
git add autoswitch.h tests/test_autoswitch.c
git commit -m "fix: vowelless guard, symmetric hard signals, and per-word casing"
```

---

### Task 3: 2-Word Cross-Contamination Fix & Directional 2-Letter Allowlist

**Files:**
- Modify: `autoswitch.h:296-444` (`autoswitch_should_flip`, `autoswitch_on_boundary`, new `as_allow_two_letter`)
- Test: `tests/test_autoswitch.c`

**Interfaces:**
- Consumes: `autoswitch_should_flip()`, `as_word_clearly_valid()`, `autoswitch_shift_first_word()`.
- Produces: Directional 2-letter allowlist helper + isolated `word2` evaluation in `autoswitch_on_boundary()`.

- [ ] **Step 1: Write failing tests in `tests/test_autoswitch.c`**

Add tests in `test_state_machine()` and `test_detector()`:
- Unflipped word 1 + mistyped word 2: type `"others "` (`AS_LAYOUT_US`), boundary `KEY_SPACE`, type `"dfi"` (`ваш` in US), boundary `KEY_SPACE` -> `autoswitch_on_boundary` must return `1` and `as.last_switch` must contain only `"dfi "` (not `"others dfi "`!).
- Valid word 2 after mistyped word 1 must not flip `word1 + word2` together if `word2` favors `active_layout`.
- Directional 2-letter allowlist: `check_flip("to", AS_LAYOUT_RU, 1);`, `check_flip("on", AS_LAYOUT_RU, 1);`, `check_flip("in", AS_LAYOUT_RU, 1);` and ensure CLI commands (`ls`, `cd`, `rg`, `cp`, `mv`, `rm`, `vi`, `ps`, `df`, `du`, `ip`, `id`, `go`, `sh`, `su`, `dd`, `ln`, `wc`, `tr`, `cc`, `ld`, `ar`, `nm`, `jq`, `fd`) return `0` in both `AS_LAYOUT_US` and `AS_LAYOUT_RU`.

- [ ] **Step 2: Run `make test` to verify failure**

Run: `cd /usr/local/src/dwl-autoswitch && make test`
Expected: FAIL on `"others dfi"` isolation and 2-letter allowlist assertions.

- [ ] **Step 3: Implement `as_allow_two_letter()` and `word2` isolation in `autoswitch_on_boundary()`**

- Add a compact sorted/linear table of unambiguous 2-letter words (audited against all 25 listed Unix CLI commands and valid 2-letter RU/EN words) checked in `autoswitch_should_flip()` when `s.words == 1 && s.letters == 2`.
- In `autoswitch_on_boundary()`, when `as->word_count == 2`, locate `word2` (after the space): if `word2` favors `layout` or triggers its hard signal, skip flipping `[word1, word2]`; if `[word1, word2]` does not flip, test `autoswitch_should_flip(word2, word2_len, layout)` and if it flips, call `autoswitch_shift_first_word(as)` before recording `last_switch`.

- [ ] **Step 4: Run `make test` and `make bench`**

Run: `cd /usr/local/src/dwl-autoswitch && make test bench`
Expected: PASS with zero warnings.

- [ ] **Step 5: Commit**

```bash
git add autoswitch.h tests/test_autoswitch.c
git commit -m "feat: isolate 2-word boundary checks and add 2-letter allowlist"
```

---

### Task 4: 32-Entry Revert Hash Ring, `dwl` Sync & Verification

**Files:**
- Modify: `autoswitch.h:1-27,340-444`, `dwl_autoswitch.h:192-209`, `tests/test_autoswitch.c`
- Sync: `/usr/local/src/dwl/autoswitch.h`, `/usr/local/src/dwl/dwl_autoswitch.h`

**Interfaces:**
- Produces: `uint32_t revert_ring[32]` and `uint8_t revert_idx` in `struct autoswitch_state`; `static void autoswitch_record_revert(struct autoswitch_state *as)`.

- [ ] **Step 1: Write failing tests in `tests/test_autoswitch.c`**

In `test_state_machine()`:
- Flip a word on `KEY_SPACE`, call `autoswitch_record_revert(&as)`, re-type the same word in the same layout and hit `KEY_ENTER` -> `autoswitch_on_boundary` must return `0`.
- Re-type the same keycodes in the opposite layout -> `autoswitch_on_boundary` is NOT blocked by the US revert entry.

- [ ] **Step 2: Run `make test` to verify failure**

Run: `cd /usr/local/src/dwl-autoswitch && make test`
Expected: FAIL (`autoswitch_record_revert` undefined).

- [ ] **Step 3: Implement `as_hash_token()`, `as_revert_has()`, and `autoswitch_record_revert()` in `autoswitch.h` and wire `dwl_autoswitch.h`**

- FNV-1a hash over `layout` + `keys[0..len-1].keycode` (excluding trailing boundary key in `last_switch`, so `last_switch.len - 1` matches `as->len` in `autoswitch_on_boundary()`); map `0` to `1`.
- Call `autoswitch_record_revert(&autoswitch)` inside `revertautoswitch()` in `dwl_autoswitch.h`.

- [ ] **Step 4: Verify tests, `cstyle`, and `dwl` build/install**

Run: `cd /usr/local/src/dwl-autoswitch && make test bench`
Check `cstyle` on `autoswitch.h` and `dwl_autoswitch.h`, sync updated headers to `/usr/local/src/dwl/`, build and `sudo make install` in `/usr/local/src/dwl/`.

- [ ] **Step 5: Commit & Push**

Commit changes in `/usr/local/src/dwl-autoswitch/` and `/usr/local/src/dwl/` (if tracked), and push `dwl-autoswitch` to `origin main`.
