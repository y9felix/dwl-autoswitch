# dwl-autoswitch v0.2.1 Implementation Plan

> **For agentic workers:** REQUIRED SUB-SKILL: Use superpowers:subagent-driven-development (recommended) or superpowers:executing-plans to implement this plan task-by-task. Steps use checkbox (`- [ ]`) syntax for tracking.

**Goal:** Fix the `last_switch.keys` OOB write and long-token overflow, remove the `v_size` EN/RU score bias in `train_tables.py`, handle capitalized `Х/Ж/Э/Б/Ю/Ё` and trailing punctuation cleanly, expand safe 2-letter pairs, and add boundary release swallowing + CapsLock `upper` tracking in `dwl_autoswitch.h`.

**Architecture:** `autoswitch.h` remains a zero-alloc C99 single header containing all scoring, overflow, and revert-ring logic; `scripts/train_tables.py` generates unbiased `V_ref = 32` / `P_end_ref = 0.20` `int8_t` tables; `dwl_autoswitch.h` passes `shifted` and `upper` (`shifted ^ caps`) and swallows unmatched boundary releases.

**Tech Stack:** C99 (`-std=c99 -Wpedantic -Wall -Wextra -Wdeclaration-after-statement -Werror=strict-prototypes`), Python 3 (offline trainer), GNU Make, `dwl` (`wlroots`).

**Spec:** [2026-11-29-autoswitch-v2.1-design.md](file:///usr/local/src/dwl-autoswitch/docs/superpowers/specs/2026-11-29-autoswitch-v2.1-design.md)

## Global Constraints
- C99 strict flags, zero compiler warnings (including `make bench`), zero comments in C code, `cstyle`-clean.
- Zero heap allocations in `autoswitch.h`; never read `tests/words/` during training.
- Preserve `hdtv` protection and all existing `tests/test_autoswitch.c` assertions.

## Review Focus
- Typing `"hello`, `{foo`, `<div`, `~user` in US layout must stay EN (`0`), while `"nj` (`Это`), `{jhjij` (`Хорошо`), `:bpym` (`Жизнь`), `<skj` (`Было`) must flip (`1`), and `}foo` (shifted `]`) must stay `0`.
- Typing 64 chars + Space must not write out of bounds; typing 65+ chars + BackSpace + Space must not partial-flip.
- Trailing `/` in US (`ghbdtn/`) flips to RU; trailing `.`/`,` (`hello.`) and contractions (`don't`) in RU do not incur `-24` in `en_score`, while RU words ending in `б`/`ю` still score `ru_end`.
- `CapsLock` + `pdf` (`shifted=0, upper=1`) is skipped as an all-caps acronym (`0`).
- Consumed Space/Enter press swallows the matching physical release in `dwl_autoswitch.h` and clears on `autoswitch_reset_all()`.

---

### Task 1: Balanced Trainer (`scripts/train_tables.py`) & Retrained Tables

**Files:**
- Modify: `scripts/train_tables.py`, `autoswitch.h` (tables + `hdtv` floor)
- Test: `tests/test_autoswitch.c`

**Interfaces:**
- Produces: Unbiased `as_en_start`, `as_en_end`, `as_en_bigram`, `as_ru_start`, `as_ru_end`, `as_ru_bigram` and calibrated `hdtv` `s.ru` floor in `autoswitch.h`.

- [ ] **Step 1: Update `train_model()` in `scripts/train_tables.py`**

Use shared `v_ref = 32.0` in `score_prob()` for `start_tbl` and `bg_tbl` (with `row_tot[i] + end_cnt[i]` denominator so transition + end probabilities sum to 1), and compute `end_tbl[i]` as `round(scale * math.log2(p_end / 0.20))` where `p_end = (end_cnt[i] + alpha) / (row_tot[i] + end_cnt[i] + alpha)`. Verify `mean(en - ru)` and `mean(ru - en)` on balanced held-out text.

- [ ] **Step 2: Regenerate tables in `autoswitch.h` and recalibrate the `hdtv` `s.ru` floor**

Splice the new tables into `autoswitch.h` and adjust the `s.ru < ...` floor in `autoswitch_should_flip()` so `hdtv` stays `0` while `brhf`/`vsnm`/`gbnm` pass.

- [ ] **Step 3: Run `make test bench` and commit**

Run: `cd /usr/local/src/dwl-autoswitch && make test bench`
```bash
git add scripts/train_tables.py autoswitch.h
git commit -m "fix: remove v_size bias and use Markov P(end|char) in trainer"
```

---

### Task 2: OOB Fix, `overflowed` Flag, `upper` Field & `static inline` (`autoswitch.h`)

**Files:**
- Modify: `autoswitch.h` (`AS_MAX_KEYS`, `struct as_key`, `struct autoswitch_revert`, `struct autoswitch_state`, `autoswitch_push_char`, `autoswitch_pop_backspace`, `autoswitch_reset`, `autoswitch_on_boundary`, `static inline` helpers)
- Modify: `tests/test_autoswitch.c`, `dwl_autoswitch.h` (update `autoswitch_push_char` callers)

**Interfaces:**
- Produces: `static inline void autoswitch_push_char(struct autoswitch_state *as, uint32_t keycode, uint8_t shifted, uint8_t upper, uint32_t layout)`.

- [ ] **Step 1: Write failing tests in `tests/test_autoswitch.c`**

Add tests for:
- 64-char token + `KEY_SPACE` (`last_switch.len == 65` fits safely in `last_switch.keys[AS_MAX_KEYS + 1]`).
- 65-char single word + `autoswitch_pop_backspace` + `KEY_SPACE` -> `overflowed` suppresses partial-word flip (`0`) and clears on boundary.
- `upper = 1, shifted = 0` (`CapsLock` `pdf`) -> skipped (`0`).

- [ ] **Step 2: Run `make test` to verify failure**

- [ ] **Step 3: Implement safety fixes, `upper`, `overflowed`, and `static inline` in `autoswitch.h` (and update `autoswitch_push_char` calls in `tests/test_autoswitch.c` & `dwl_autoswitch.h`)**

- [ ] **Step 4: Run `make test bench` (verify 0 `-Wunused-function` warnings) and commit**

```bash
git add autoswitch.h dwl_autoswitch.h tests/test_autoswitch.c
git commit -m "fix: prevent last_switch OOB write, handle long-token overflow, add upper"
```

---

### Task 3: Capitalized RU Starts, Punctuation Fixes, `< 0` Relaxation & 2-Letter Allowlist

**Files:**
- Modify: `autoswitch.h` (`as_is_code_or_symbol_key`, `as_score_slice`, `autoswitch_should_flip`, `as_allow_two_letter`)
- Test: `tests/test_autoswitch.c`

**Interfaces:**
- Consumes: Task 1 tables, Task 2 `upper` and `static inline` helpers.

- [ ] **Step 1: Write failing tests in `tests/test_autoswitch.c`**

Add assertions:
- `check_flip("\"nj", AS_LAYOUT_US, 1);` (`Это`), `check_flip("{jhjij", AS_LAYOUT_US, 1);` (`Хорошо`), `check_flip(":bpym", AS_LAYOUT_US, 1);` (`Жизнь`), `check_flip("<skj", AS_LAYOUT_US, 1);` (`Было`)
- `check_flip("\"hello", AS_LAYOUT_US, 0);`, `check_flip("{foo", AS_LAYOUT_US, 0);`, `check_flip("<div", AS_LAYOUT_US, 0);`, `check_flip("~user", AS_LAYOUT_US, 0);`, `check_flip("}foo", AS_LAYOUT_US, 0);`
- `check_flip("ghbdtn/", AS_LAYOUT_US, 1);`, `check_flip("hello.", AS_LAYOUT_RU, 1);`, `check_flip("don't", AS_LAYOUT_RU, 1);`
- `check_flip("lookup", AS_LAYOUT_RU, 1);`, `check_flip("toolbox", AS_LAYOUT_RU, 1);`, `check_flip("njdfhbz", AS_LAYOUT_US, 1);` (`товарищ`)
- `check_flip("go", AS_LAYOUT_RU, 1);`, `check_flip("by", AS_LAYOUT_RU, 1);`, `check_flip("hi", AS_LAYOUT_RU, 1);`

- [ ] **Step 2: Run `make test` to verify failure**

- [ ] **Step 3: Implement rules in `autoswitch.h`**

- Allow shifted `[`, `;`, `'`, `,`, `.`, `` ` `` at `cur_word_len == 1` when followed by lowercase letters (`!buf[i + 1].shifted && !buf[i + 1].is_space` or `has_lower`); keep shifted `]` rejected; do not set `hard_ru = 1` on shifted opening keys and treat them as neutral (`0` penalty) in `en_score`.
- Ignore trailing `KEY_SLASH` (`cur_word_len > 0` at word end) in US; in `en_score` only, skip trailing `KEY_COMMA`/`KEY_DOT` and valid contraction `KEY_APOSTROPHE`.
- Relax `s.words == 1 && target < 0` veto when `(target - active) >= 32`.
- Add `go`, `by`, `hi` to `en_pairs` and `та`, `те`, `ни`, `ты`, `до`, `по`, `со` to `ru_pairs` (audited against `tests/test_autoswitch.c` CLI list and corpora).

- [ ] **Step 4: Run `make test bench` and commit**

```bash
git add autoswitch.h tests/test_autoswitch.c
git commit -m "feat: handle capitalized RU starts, punctuation, <0 relaxation, and 2-letter pairs"
```

---

### Task 4: `dwl_autoswitch.h` Release Swallow, CapsLock, `dwl` Build/Install & Verification

**Files:**
- Modify: `dwl_autoswitch.h`
- Sync: `/usr/local/src/dwl/autoswitch.h`, `/usr/local/src/dwl/dwl_autoswitch.h`

- [ ] **Step 1: Update `dwl_autoswitch.h`**

Add `static uint32_t autoswitch_swallow_release;` (cleared in `autoswitch_reset_all()`, set when `autoswitch_on_boundary()` returns `1`, swallowed on matching `WL_KEYBOARD_KEY_STATE_RELEASED`). Compute `caps_locked` via `xkb_keymap_mod_get_index(kb->keymap, XKB_MOD_NAME_CAPS)` and `kb->modifiers.locked`, passing `shifted ^ caps_locked` as `upper` to `autoswitch_push_char()`.

- [ ] **Step 2: Verify `cstyle`, `make test bench`, sync to `/usr/local/src/dwl/`, build & install `dwl`, commit & push**
