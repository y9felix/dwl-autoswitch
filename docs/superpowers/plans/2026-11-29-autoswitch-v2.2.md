# dwl-autoswitch v0.2.2 Implementation Plan

> **For agentic workers:** REQUIRED SUB-SKILL: Use superpowers:subagent-driven-development (recommended) or superpowers:executing-plans to implement this plan task-by-task. Steps use checkbox (`- [ ]`) syntax for tracking.

**Goal:** Implement the v0.2.2 scoring and punctuation refinements in `autoswitch.h` and verify with unit, ASan/UBSan, and benchmark suites.

**Architecture:** All changes live in `autoswitch.h` (`as_score_slice()` and `autoswitch_should_flip()`) with unit tests in `tests/test_autoswitch.c`, synced to `/usr/local/src/dwl/`.

**Tech Stack:** C99, ASan/UBSan, GNU Make.

**Spec:** [2026-11-29-autoswitch-v2.2-design.md](file:///usr/local/src/dwl-autoswitch/docs/superpowers/specs/2026-11-29-autoswitch-v2.2-design.md)

## Global Constraints
- C99 strict flags, zero compiler warnings, zero comments in C code, `cstyle`-clean.
- Preserve `hdtv`, `plz`, `ltd`, `ru,` (`кгб`), `rke,` (`клуб`), and 0% slang/CLI FP.

## Review Focus
- `моя`, `раз`, `вас`, `для`, `кто` recover while `hdtv`, `plz`, `ltd` stay `0`.
- `new`, `knew`, `его`, `наш`, `идти` recover while `ru,` (`кгб`) stays `0`.
- `him` (`ршь`) flips from RU->US while `rke,` (`клуб`) stays `0` in RU.
- `привет!`, `правда?`, `hello!`, `ghbdtn..`, `ХОРОШО` (`{JHJIJ`) flip, while single trailing `KEY_DOT` (`знаю`, `мою`) still scores `ю`.

---

### Task 1: Vowelless, `< 0` Slope, and `!has_ru_vowel` Rules (`autoswitch.h`)

**Files:**
- Modify: `autoswitch.h` (`autoswitch_should_flip`), `tests/test_autoswitch.c`

- [ ] **Step 1: Add failing unit tests in `tests/test_autoswitch.c`**

`check_flip("vjzk", ...)`? Wait: `моя` = `vjz`, `раз` = `hfp`, `вас` = `dfc`, `для` = `lkz`, `кто` = `rnj`, `new`, `knew`, `him` (`hi`? no, `ршь` = `him` in `AS_LAYOUT_RU` -> `check_flip("him", AS_LAYOUT_RU, 1)`), `rke,` (`клуб` in `AS_LAYOUT_RU` -> `0`), `plz` (`AS_LAYOUT_US` -> `0`), `ltd` (`AS_LAYOUT_US` -> `0`).
- [ ] **Step 2: Run `make test` to verify failure**
- [ ] **Step 3: Update `autoswitch_should_flip()` in `autoswitch.h`**
  - In US `!s.has_en_vowel`: `if (!s.has_ru_vowel || s.ru < (s.letters == 4 ? 10 : 0)) return 0; return (s.ru - s.en) >= (s.letters == 3 ? margin + 14 : margin + 8);`
  - Linear `< 0` slope: `if (s.words == 1 && s.ru < 0 && (s.ru - s.en) < (margin - 2 * s.ru)) return 0;` (and symmetrically for `s.en < 0`).
  - In RU layout: `if (s.words == 1 && !s.has_ru_vowel && s.has_en_vowel && s.en >= 6) return 1;` (after `if (s.hard_ru) return 0;`).
- [ ] **Step 4: Run `make test bench`, `cstyle`, and commit**

---

### Task 2: Trailing Punctuation, `ХОРОШО` Opener & `skip_en` Scoping (`autoswitch.h`)

**Files:**
- Modify: `autoswitch.h` (`as_score_slice`), `tests/test_autoswitch.c`
- Sync: `/usr/local/src/dwl/autoswitch.h`

- [ ] **Step 1: Add failing unit tests in `tests/test_autoswitch.c`**

Add tests for: `ghbdtn!` (`AS_LAYOUT_US` -> `1`), `ghbdtn&` (`AS_LAYOUT_US` -> `1`), `hello!` (`AS_LAYOUT_RU` -> `1`), `ghbdtn..` (`AS_LAYOUT_US` -> `1`), `{JHJIJ` (`AS_LAYOUT_US` -> `1`), `rke,` (`AS_LAYOUT_RU` -> `0`), `hello.` (`AS_LAYOUT_RU` -> `1`).
- [ ] **Step 2: Run `make test` to verify failure**
- [ ] **Step 3: Update `as_score_slice()` in `autoswitch.h`**
  - Add `as_is_trail_punct(const struct as_key *buf, size_t len, size_t pos)` checking that `buf[pos]` is `!` (`shifted && KEY_1`), `?` (`shifted && KEY_7`), `KEY_SLASH`, or `KEY_DOT` (when part of a `>= 2` dot run at word end) AND every char after `pos` up to space/end is also trailing punctuation.
  - Set `allow_ru_cap = (cur_word_len == 0 && i + 1 < len && !buf[i + 1].is_space);`
  - Scope `,`/`.` `skip_en` to `(active_layout == AS_LAYOUT_US || cur_word_len > 5)`.
- [ ] **Step 4: Run `cstyle`, `make test`, `make bench`, sync/install `dwl`, commit & push**
