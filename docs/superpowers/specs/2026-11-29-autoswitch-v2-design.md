# dwl-autoswitch v0.2.0 Design

## Intent & Why
Cut false positives and false negatives in `autoswitch.h` without adding runtime dependencies or heavy tables to `dwl`.

## Goals, Non-Goals, Anti-Goals
- **Goals:** Fix vowelless RU-in-US blocks, asymmetric `hard_ru`/`hard_en` checks, `ё` `-4` penalty, EN/RU bigram scale bias, 2-word cross-contamination, casing/acronym FPs, unambiguous 2-letter words, and repeated flips after `F11` revert.
- **Non-Goals:** Adding a 4–8 KB trigram hash table, external runtime libraries, or per-word dictionary files.
- **Anti-Goals:** Training on `tests/words/` (must use independent corpora), introducing Unix CLI or valid-word false positives via the 2-letter allowlist, or leaking `wlroots` types into `autoswitch.h`.

## Constraints
- C99 (`-std=c99 -Wpedantic -Wall -Wextra -Wdeclaration-after-statement -Werror=strict-prototypes`), zero comments in code, `cstyle`-clean.
- Zero heap allocations in `autoswitch.h`; keep total static data compact (~2 KB).

## Approaches Considered
1. **Corpus-trained bigrams + boundaries in `autoswitch.h`, revert ring in `autoswitch_state` (Chosen):** Preserves separate `en`/`ru` scores needed by `as_word_clearly_valid()` and vowelless/acronym guards while staying ~2 KB and testable without `wlroots`.
2. **Unified LLR / logistic regression table:** Rejected because collapsing scores into one delta breaks independent `ru`/`en` threshold guards.
3. **Bigrams + 4–8 KB trigram hash table:** Rejected as premature bloat for `dwl`; revisit only if Approach 1 falls short.

## Design
1. **Scoring, Bug Fixes & Edge Cases (`autoswitch.h`):**
   - Track `has_en_vowel` and `has_ru_vowel` separately in `as_slice_score`; in US layout, block vowelless single words only when `!has_ru_vowel`, `ru < threshold` (scaled to new units), or all-caps.
   - Compute both `hard_en` and `hard_ru` regardless of active layout; never flip RU->US if `hard_ru` is set, or US->RU if `hard_en` is set.
   - Penalize `ent->en == -1` on **both** incoming and outgoing transitions as well as word boundaries (scaled to the new `int8_t` units), and allow mid-word `'` in EN only before valid contraction suffixes (`t`, `s`, `m`, `d`, `re`, `ve`, `ll`) so `еэс` (`t'c`) and `кгб` (`ru,`) are caught without breaking `don't` or `hello,`.
   - In `as_ru_impossible_pair()`, add `ъ`/`ь`/`й` (`26`, `28`, `9`) to `prev_ru` checks for `ъ`/`ы`/`ь`, and demote `жю`/`шю` from `hard_en` to trained bigram penalties so loanwords (`жюри`, `брошюра`) do not block or mis-trigger.
   - Fold `ё` (`32`) to `е` (`5`) or populate corpus-trained `ё` weights in `as_ru_bigram` and boundary tables.
   - Replace hand-tuned `[-4..+4]` bigrams with corpus-trained `int8_t` `log2` conditional probabilities normalized for alphabet size (`26` vs `33`) and mean-centered on balanced held-out EN/RU text; rescale all legacy literals (`-3`, `2`, `4`, `5`, `6`) to the new `int8_t` units.
   - Add `as_en_start[26]`, `as_en_end[26]`, `as_ru_start[33]`, `as_ru_end[33]` (`int8_t`, 118 bytes total) for word-boundary scoring.
   - Track `shifted` **per-word** (`cur_word_len > 1`), not per-slice (`i > 0`), so Title Case 2-word buffers (`Hello World`) still work; skip `camelCase` (lowercase + mid-word uppercase) and all-caps acronyms (`len <= 5`), while allowing longer all-caps words (`GHBDTN`).
   - Apply a length-aware margin (`base + k * letters`).
2. **2-Word Buffer & 2-Letter Allowlist (`autoswitch.h`):**
   - In `autoswitch_on_boundary()`, when `word_count == 2`, never flip `[word1, word2]` if `word2` favors the active layout or triggers its hard signal; if `[word1, word2]` does not flip, test `word2` alone and shift out `word1` if `word2` flips.
   - Add a directional 2-letter allowlist (~40 entries, ~100 B), audited against Unix CLI commands (`ls`, `cd`, `rg`, `cp`, `mv`, `rm`, `vi`, `ps`, `df`, `du`, `ip`, `id`, `go`, `sh`, `su`, `dd`, `ln`, `wc`, `tr`, `cc`, `ld`, `ar`, `nm`, `jq`, `fd`) and valid 2-letter words in the active layout.
3. **Revert Hash Ring (`autoswitch.h` + `dwl_autoswitch.h`):**
   - Store a 32-entry `uint32_t` FNV-1a token hash ring (`128 B`) inside `struct autoswitch_state`.
   - Hash `orig_layout` + token keycodes **excluding** the trailing boundary key (`last_switch.len - 1` in `autoswitch_record_revert()`, matching `as->len` in `autoswitch_on_boundary()`), and map a `0` hash to `1` so it never collides with empty slots.
   - Call `autoswitch_record_revert()` from `revertautoswitch()` in `dwl_autoswitch.h`, and skip flipping tokens present in the ring.

## Left to the Builder
- Select clean held-out EN/RU frequency corpora for the offline Python trainer, verify zero mean score bias on held-out text, tune margin constants, and benchmark before/after on `make test` and `make bench`.
