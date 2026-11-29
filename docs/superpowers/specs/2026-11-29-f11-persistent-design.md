# Persistent Unbounded F11 Exclusions & Dual-Mode F11 Design

## Intent & Why
Make `F11` handle both false-positive reverts (even after typing subsequent words) and false-negative manual flips, persist exclusions across sessions without a 32-entry cap, and let a second `F11` press undo an accidental `F11` press and toggle the exclusion entry back.

## Goals, Non-Goals, Anti-Goals
- **Goals:**
  - Unbounded dynamic `uint32_t` exclusion hash table in `autoswitch_state`, persisted as binary `uint32_t` hashes in `$XDG_DATA_HOME/dwl-autoswitch/exclusions.bin` (fallback `~/.local/share/dwl-autoswitch/exclusions.bin`).
  - Delayed `F11` revert: keep `last_switch` valid while recording up to `AS_MAX_KEYS` `tail` keystrokes (`tail[]`, `tail_len`, `tail_layout`) typed after an auto-switch.
  - Dual-mode `F11`: if `last_switch.valid`, toggle between `orig_layout` and `orig_layout ^ 1` (replaying `last_switch.keys` + `tail`) and toggle the token hash in the exclusion set (add on revert, remove on re-apply). If `!last_switch.valid` and `as.len > 0` (FN), analyze `as.keys` (`word2` vs `[word1, word2]`), flip the best candidate, remove any exclusion hash, and populate `last_switch` so a second `F11` can undo it.
- **Non-Goals:** Plain-text exclusion files or word inclusion lists.
- **Anti-Goals:** Losing testability of `autoswitch.h` without `wlroots` or leaking memory on `dwl` exit.

## Approaches Considered
1. **Growable `uint32_t` exclusion array + `tail` buffer + symmetric `F11` toggle in `autoswitch.h`, binary persistence in `dwl_autoswitch.h` (Chosen):** Keeps all state transitions unit-testable under ASan/UBSan in `tests/test_autoswitch.c`, uses compact binary hash storage (`4 B` per entry), and makes `F11` idempotently reversible.
2. **Fixed ring buffer / plain-text file without `tail` replay:** Rejected because it caps history, cannot revert after typing the next word, and cannot toggle cleanly via `F11`.

## Design
1. **Unbounded Exclusion Set (`autoswitch.h`):**
   - Replace `revert_ring[32]` / `revert_idx` in `struct autoswitch_state` with `uint32_t *excl; size_t excl_len; size_t excl_cap;`.
   - `autoswitch_excl_add(as, h)` grows `excl` (`realloc`, deduped), `autoswitch_excl_remove(as, h)` removes `h`, `autoswitch_excl_has(as, h)` checks membership, and `autoswitch_free(as)` frees `excl`.
2. **Delayed Revert `tail` & `last_word` Fallback (`autoswitch.h`):**
   - Add `size_t token_len;`, `struct as_key tail[AS_MAX_KEYS];`, `size_t tail_len;`, `uint8_t tail_spaces;`, and `uint8_t reverted;` to `struct autoswitch_revert`.
   - Add `struct as_key last_word[AS_MAX_KEYS]; size_t last_word_len; uint32_t last_word_layout;` to `struct autoswitch_state` so `as_word_clearly_valid()` resets on Space still preserve the last non-flipped word (with trailing space) until the next non-space char arrives.
   - When `last_switch.valid`: `autoswitch_push_char()` and `autoswitch_on_boundary()` append subsequent keys to `tail` (expiring `last_switch` on `KEY_ENTER`, `tail_spaces >= 2`, or `tail_len >= AS_MAX_KEYS`). `autoswitch_pop_backspace()` pops from `tail` while `tail_len > 0`, and clears `last_switch` if backspacing past `tail_len == 0`.
3. **Symmetric `F11` Action (`autoswitch.h` + `dwl_autoswitch.h`):**
   - **When `last_switch.valid`:**
     - `F11` toggles `last_switch.reverted ^= 1`:
       - If now `reverted == 1`: backspace `last_switch.len + tail_len`, switch to `orig_layout`, replay `last_switch.keys` and `tail` in `orig_layout`, add `token_len` hash to `excl`.
       - If now `reverted == 0`: backspace `last_switch.len + tail_len`, switch to `orig_layout ^ 1`, replay `last_switch.keys` and `tail` in `orig_layout ^ 1`, remove `token_len` hash from `excl`.
   - **When `!last_switch.valid` (FN):**
     - Use `as.keys` if `as.len > 0`, otherwise `as.last_word` if `as.last_word_len > 0`.
     - Strip trailing space when computing `token_len` and scoring candidates; if `word_count >= 2` with `w2_len > 0`, compare `word2` vs `[word1, word2]` (guarding against `as_score_slice() == 0` so code/digit `word1` falls back to `word2`).
     - Backspace candidate length, switch to `layout ^ 1`, replay candidate in `layout ^ 1`, remove `token_len` hash from `excl` if present, and save `last_switch` (`valid = 1, orig_layout = layout, token_len, reverted = 0, tail_len = 0`) so a second `F11` undoes it.
4. **Binary Persistence & `dwl` Hooks (`dwl_autoswitch.h` + `dwl.c`):**
   - Load `uint32_t` hashes from `$XDG_DATA_HOME/dwl-autoswitch/exclusions.bin` (or `~/.local/share/dwl-autoswitch/exclusions.bin`) at startup (`autoswitch_init_excl`, capped at 1 MiB) and free on shutdown (`autoswitch_free`).
   - Create parent directory if missing and save `as->excl` atomically via `.tmp` in the same directory + `rename()` whenever `F11` modifies `excl`.
