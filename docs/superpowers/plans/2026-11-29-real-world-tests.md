# Real-World Typing Test Suite Implementation Plan

> **For agentic workers:** REQUIRED SUB-SKILL: Use superpowers:subagent-driven-development (recommended) or superpowers:executing-plans to implement this plan task-by-task. Steps use checkbox (`- [ ]`) syntax for tracking.

**Goal:** Add ASan/UBSan support to `Makefile`, fix `tests/test_sentences.c` 2-word error accounting, and build a UTF-8 virtual screen replay simulator in `tests/test_autoswitch.c` covering cold-start paragraphs, bilingual dev chat, 0% FP terminal/code/chat inputs, and messy editing.

**Architecture:** All simulator helpers live in `tests/test_autoswitch.c` using `autoswitch.h` directly under strict C99 + `cstyle`. `Makefile` defaults `SANFLAGS ?= -fsanitize=address,undefined` on `make test`.

**Tech Stack:** C99, ASan/UBSan, GNU Make.

**Spec:** [2026-11-29-real-world-tests-design.md](file:///usr/local/src/dwl-autoswitch/docs/superpowers/specs/2026-11-29-real-world-tests-design.md)

## Global Constraints
- C99 strict flags, zero compiler warnings, zero comments in C code, `cstyle`-clean.
- Do not modify `autoswitch.h` unless a genuine bug is uncovered by the new tests.

## Review Focus
- `sim_screen` erases `last_switch.len - 1` UTF-8 codepoints (not bytes!) on a 2-byte Cyrillic flip and replays `last_switch.keys` under the toggled layout.
- XKB CapsLock uppercases only `a–z` in US, and all 33 Cyrillic letters in RU.
- `sim_f11()` calls `autoswitch_record_revert(&s->as)` and `autoswitch_clear_revert(&s->as)`.

---

### Task 1: `Makefile` `SANFLAGS` & `tests/test_sentences.c` Scoring Fix

**Files:**
- Modify: `Makefile`, `tests/test_sentences.c:81-94`

- [ ] **Step 1: Add `SANFLAGS ?= -fsanitize=address,undefined` to `Makefile` and pass `$(SANFLAGS)` in `test` target**
- [ ] **Step 2: Fix `tests/test_sentences.c` 2-word toggle accounting**

Replace the `if (prev_wrong && ...)` block with:
```c
if (as.last_switch.len > len + 1) {
	if (prev_wrong) {
		wrong_words--;
		if (prev_is_ru)
			ru_wrong--;
		else
			en_wrong--;
	} else {
		wrong_words++;
		if (prev_is_ru)
			ru_wrong++;
		else
			en_wrong++;
	}
}
```
- [ ] **Step 3: Run `cstyle`, `make test`, `make test SANFLAGS=`, `make bench` and commit**

---

### Task 2: Virtual Screen Replay Simulator (`tests/test_autoswitch.c`)

**Files:**
- Modify: `tests/test_autoswitch.c`

- [ ] **Step 1: Implement `struct sim_screen` and UTF-8 keycode renderer (`sim_append_key`, `sim_pop_utf8`, `sim_press`, `sim_backspace`, `sim_f11`, `sim_type_keys`)**

Supports US ASCII (shifted + CapsLock `a–z` only) and RU UTF-8 (all 33 lowercase/uppercase Cyrillic letters + RU shifted punctuation `/`, `?`, `,`, `.`).
- [ ] **Step 2: Add a smoke test in `main()` verifying `"ghbdtn "` in US renders `"привет "` and `F11` reverts to `"ghbdtn "` (`autoswitch_record_revert` + `autoswitch_clear_revert`)**
- [ ] **Step 3: Run `cstyle` and `make test` and commit**

---

### Task 3: Real-World Scenarios & Zero-FP Torture Suite (`tests/test_autoswitch.c`)

**Files:**
- Modify: `tests/test_autoswitch.c`

- [ ] **Step 1: Add `test_real_world()` with end-to-end UTF-8 assertions**
  - **Cold-start paragraphs:** RU in US (`Это тест. Хорошо, давай. Жизнь и Было дело?\n`) and EN in RU (`Hello world. I don't stop, really.\n`).
  - **Bilingual dev chat:** `пофиксил bug в основном`, `запушил fix на сервер`.
  - **Zero-FP torture suite (`switches == 0`):** Shell lines (`git commit -m "fix bug"`, `ssh user@host`, `grep -rn foo src/`, `sudo systemctl restart`, `curl https://example.com/api/v1`, `rm -rf tmp`), C/HTML (`const char *ptr`, `printf("hello\n");`, `{foo bar}`, `<div class="x">`, `uint32_t`, `malloc`, `sizeof`, `dwl`, `xkb`, `tmux`, `nvim`), chat (`ok`, `lol`, `idk`, `btw`, `imo`, `tbh`, `fyi`, `thx`, `plz`, `sry`, `np`, `gg`, `прив`, `спс`, `хз`, `норм`, `ща`).
  - **Messy editing:** Mid-word typo + backspaces, backspace across space, double spaces, CapsLock (`PDF`, `HTTP` vs `ПРИВЕТ`), 70-char URL overflow + backspace + next word, and `>32` revert-ring wraparound.
- [ ] **Step 2: Run `cstyle`, `make test`, `make bench`, commit & push**
