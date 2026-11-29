# Persistent Unbounded F11 Exclusions & Dual-Mode F11 Plan

> **For agentic workers:** REQUIRED SUB-SKILL: Use superpowers:subagent-driven-development (recommended) or superpowers:executing-plans to implement this plan task-by-task. Steps use checkbox (`- [ ]`) syntax for tracking.

**Goal:** Implement unbounded persistent `uint32_t` exclusions, delayed `tail` revert, and symmetric dual-mode `F11` (FP revert/undo + FN manual flip/undo) across `autoswitch.h`, `dwl_autoswitch.h`, and `dwl.c`.

**Architecture:** All state transitions (`excl` dynamic array, `tail` buffer, `last_word` fallback, and `autoswitch_f11()`) live in pure C99 `autoswitch.h` so `tests/test_autoswitch.c` tests everything under ASan/UBSan via `sim_screen`; `dwl_autoswitch.h` handles binary disk I/O (`exclusions.bin`) and Wayland replay.

**Tech Stack:** C99, ASan/UBSan, POSIX file I/O (`mkdir`/`fopen`/`rename`), `dwl` (`wlroots`).

**Spec:** [2026-11-29-f11-persistent-design.md](file:///usr/local/src/dwl-autoswitch/docs/superpowers/specs/2026-11-29-f11-persistent-design.md)

## Global Constraints
- C99 strict flags, zero compiler warnings, zero comments in C code, `cstyle`-clean.
- Zero memory leaks under ASan (`autoswitch_free(&as)` in tests and `cleanup()` in `dwl.c`).

## Review Focus
- Delayed FP revert (`pdf is` → `звф ші` → `F11`) replays `tail` in `orig_layout` (`pdf is`), and a second `F11` replays in `orig_layout ^ 1` and removes the hash from `excl`.
- FN `F11` works both mid-word, post-Space (stripping trailing space for `token_len`), and right after `as_word_clearly_valid()` reset (`event` → `умуте`), and a second `F11` undoes it and adds the hash to `excl`.
- `last_switch` expires on `KEY_ENTER` or `tail_spaces >= 2` so delayed revert never hijacks FN `F11` several words later.

---

### Task 1: Unbounded Exclusion Set (`autoswitch.h`)

**Files:**
- Modify: `autoswitch.h`, `tests/test_autoswitch.c`, `tests/test_sentences.c` (call `autoswitch_free` if needed — note `test_sentences` doesn't call `F11` so `excl` stays `NULL`).

- [ ] **Step 1: Replace `revert_ring[32]`/`revert_idx` with `uint32_t *excl; size_t excl_len; size_t excl_cap;` and add `token_len` to `struct autoswitch_revert`**
- [ ] **Step 2: Implement `autoswitch_excl_has()`, `autoswitch_excl_add()`, `autoswitch_excl_remove()`, and `autoswitch_free()`**
- [ ] **Step 3: Update `tests/test_autoswitch.c` to test >32 entries (no eviction), `autoswitch_excl_remove()`, and `autoswitch_free()` under ASan; commit**

---

### Task 2: Delayed `tail` Buffer, `last_word` Fallback & Expiration (`autoswitch.h`)

**Files:**
- Modify: `autoswitch.h`, `tests/test_autoswitch.c`

- [ ] **Step 1: Add `tail[AS_MAX_KEYS]`, `tail_len`, `tail_spaces`, `reverted` to `struct autoswitch_revert`, and `last_word[AS_MAX_KEYS]`, `last_word_len`, `last_word_layout` to `struct autoswitch_state`**
- [ ] **Step 2: Update `autoswitch_push_char()`, `autoswitch_pop_backspace()`, `autoswitch_on_boundary()`, and `autoswitch_reset()`**
  - Preserve `last_switch` across up to `tail_spaces < 2` without `KEY_ENTER`; pop `tail` on BackSpace and clear `last_switch` only when backspacing past `tail_len == 0`.
  - Save `as->keys` + `KEY_SPACE` into `last_word` when `as_word_clearly_valid()` resets on Space; clear `last_word_len = 0` on next non-space char.
- [ ] **Step 3: Run `cstyle` and `make test` (ASan/UBSan); commit**

---

### Task 3: Symmetric Dual-Mode `F11` (`autoswitch.h` + `tests/test_autoswitch.c`)

**Files:**
- Modify: `autoswitch.h`, `tests/test_autoswitch.c`

**Interfaces:**
- Produces: `struct autoswitch_f11_op { size_t bs_count; uint32_t target_layout; const struct as_key *keys; size_t len; const struct as_key *tail; size_t tail_len; int excl_changed; };` and `static inline int autoswitch_f11(struct autoswitch_state *as, uint32_t cur_layout, struct autoswitch_f11_op *op)`.

- [ ] **Step 1: Implement `autoswitch_f11()` in `autoswitch.h`**
  - `last_switch.valid`: toggle `reverted ^= 1`, set `bs_count = last_switch.len + tail_len`, `target_layout = reverted ? orig_layout : (orig_layout ^ 1)`, update `excl` (`add` when `reverted == 1`, `remove` when `reverted == 0`), set `excl_changed = 1`.
  - `!last_switch.valid`: pick `as.keys` or `as.last_word`, strip trailing space for `token_len`, compare `word2` vs `[word1, word2]` (guarding `as_score_slice() == 0`), remove `token_len` hash from `excl`, populate `last_switch` (`valid = 1, reverted = 0, orig_layout = cur_layout, tail_len = 0`), and return `op` for `cur_layout ^ 1`.
- [ ] **Step 2: Update `sim_f11()` in `tests/test_autoswitch.c` and add tests for delayed FP revert (`pdf is` → `звф ші` → `pdf is`), double-`F11` undo, FN `F11` (`event` after reset, mid-word, post-Space) + double-`F11` undo, and `tail` expiration on `Enter` / 2+ spaces**
- [ ] **Step 3: Run `cstyle`, `make test` (ASan/UBSan), `make bench`; commit**

---

### Task 4: Binary Persistence & `dwl` Integration (`dwl_autoswitch.h`, `dwl.c`, `dwl-autoswitch.patch`)

**Files:**
- Modify: `dwl_autoswitch.h`, `/usr/local/src/dwl/dwl.c`, `dwl-autoswitch.patch`
- Sync: `/usr/local/src/dwl/autoswitch.h`, `/usr/local/src/dwl/dwl_autoswitch.h`

- [ ] **Step 1: Add `autoswitch_excl_path()`, `autoswitch_init_excl()`, `autoswitch_save_excl()` (mkdir parent, same-dir `.tmp` + `rename()`, 1 MiB load cap), and update `revertautoswitch()` in `dwl_autoswitch.h`**
- [ ] **Step 2: Wire `autoswitch_init_excl()` in `setup()` and `autoswitch_free(&autoswitch)` in `cleanup()` in `/usr/local/src/dwl/dwl.c` and update `dwl-autoswitch.patch`**
- [ ] **Step 3: Run `cstyle`, `make test`, `make bench`, rebuild & install `/usr/local/bin/dwl`, commit & push**
