#define _GNU_SOURCE

#include <linux/input-event-codes.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "autoswitch.h"

static uint32_t
char_to_keycode(char c, uint8_t *shifted)
{
	*shifted = 0;
	if (c >= 'A' && c <= 'Z') {
		*shifted = 1;
		c = (char)(c - 'A' + 'a');
	}
	switch (c) {
	case 'q': return KEY_Q;
	case 'w': return KEY_W;
	case 'e': return KEY_E;
	case 'r': return KEY_R;
	case 't': return KEY_T;
	case 'y': return KEY_Y;
	case 'u': return KEY_U;
	case 'i': return KEY_I;
	case 'o': return KEY_O;
	case 'p': return KEY_P;
	case '[': return KEY_LEFTBRACE;
	case ']': return KEY_RIGHTBRACE;
	case 'a': return KEY_A;
	case 's': return KEY_S;
	case 'd': return KEY_D;
	case 'f': return KEY_F;
	case 'g': return KEY_G;
	case 'h': return KEY_H;
	case 'j': return KEY_J;
	case 'k': return KEY_K;
	case 'l': return KEY_L;
	case ';': return KEY_SEMICOLON;
	case '\'': return KEY_APOSTROPHE;
	case '`': return KEY_GRAVE;
	case 'z': return KEY_Z;
	case 'x': return KEY_X;
	case 'c': return KEY_C;
	case 'v': return KEY_V;
	case 'b': return KEY_B;
	case 'n': return KEY_N;
	case 'm': return KEY_M;
	case ',': return KEY_COMMA;
	case '.': return KEY_DOT;
	case '/': return KEY_SLASH;
	case '-': return KEY_MINUS;
	case '=': return KEY_EQUAL;
	case '_':
		*shifted = 1;
		return KEY_MINUS;
	case '{':
		*shifted = 1;
		return KEY_LEFTBRACE;
	case '}':
		*shifted = 1;
		return KEY_RIGHTBRACE;
	case ':':
		*shifted = 1;
		return KEY_SEMICOLON;
	case '"':
		*shifted = 1;
		return KEY_APOSTROPHE;
	case '~':
		*shifted = 1;
		return KEY_GRAVE;
	case '<':
		*shifted = 1;
		return KEY_COMMA;
	case '>':
		*shifted = 1;
		return KEY_DOT;
	case '0': return KEY_0;
	case '1': return KEY_1;
	case '2': return KEY_2;
	case ' ': return KEY_SPACE;
	default: return 0;
	}
}

static size_t
build_keys(const char *s, struct as_key *out)
{
	size_t i;
	size_t n = 0;
	uint8_t shifted;
	uint32_t kc;

	for (i = 0; s[i]; i++) {
		kc = char_to_keycode(s[i], &shifted);
		out[n].keycode = kc;
		out[n].shifted = shifted;
		out[n].upper = shifted;
		out[n].is_space = (s[i] == ' ');
		n++;
	}
	return n;
}

static void
check_flip(const char *s, uint32_t layout, int expected)
{
	struct as_key keys[AS_MAX_KEYS];
	size_t len;
	int got;

	len = build_keys(s, keys);
	got = autoswitch_should_flip(keys, len, layout);
	if (got != expected) {
		fprintf(stderr, "FAIL: '%s' layout=%u expected=%d got=%d\n",
		    s, layout, expected, got);
		exit(1);
	}
}

static void
type_word(struct autoswitch_state *as, const char *s, uint32_t layout)
{
	size_t i;
	uint8_t shifted;
	uint32_t kc;

	for (i = 0; s[i]; i++) {
		kc = char_to_keycode(s[i], &shifted);
		autoswitch_push_char(as, kc, shifted, shifted, layout);
	}
}

static void
test_detector(void)
{
	static const char *const cli[] = {
		"ls", "cd", "rg", "cp", "mv", "rm", "vi", "ps", "df",
		"du", "ip", "id", "go", "sh", "su", "dd", "ln", "wc",
		"tr", "cc", "ld", "ar", "nm", "jq", "fd"
	};
	size_t i;

	check_flip("ghbdtn", AS_LAYOUT_US, 1);
	check_flip("z[jxe", AS_LAYOUT_US, 1);
	check_flip("cj;fktybt", AS_LAYOUT_US, 1);
	check_flip("rfr ltkf", AS_LAYOUT_US, 1);
	check_flip("z [jxe", AS_LAYOUT_US, 1);
	check_flip("b dct", AS_LAYOUT_US, 1);

	check_flip("list", AS_LAYOUT_RU, 1);
	check_flip("hello", AS_LAYOUT_RU, 1);
	check_flip("world", AS_LAYOUT_RU, 1);
	check_flip("sudo", AS_LAYOUT_RU, 1);
	check_flip("git status", AS_LAYOUT_RU, 1);

	check_flip("hello world", AS_LAYOUT_US, 0);
	check_flip("ls", AS_LAYOUT_US, 0);
	check_flip("cd", AS_LAYOUT_US, 0);
	check_flip("rg", AS_LAYOUT_US, 0);
	check_flip("git status", AS_LAYOUT_US, 0);
	check_flip("gcc -O2", AS_LAYOUT_US, 0);
	check_flip("lcd", AS_LAYOUT_US, 0);
	check_flip("jpg", AS_LAYOUT_US, 0);
	check_flip("hdtv", AS_LAYOUT_US, 0);
	check_flip("gmbh", AS_LAYOUT_US, 0);
	check_flip("phpbb", AS_LAYOUT_US, 0);
	check_flip("foo_bar", AS_LAYOUT_US, 0);
	check_flip("a=1", AS_LAYOUT_US, 0);
	check_flip("../src", AS_LAYOUT_US, 0);
	check_flip("ghbdtn vbh", AS_LAYOUT_RU, 0);
	check_flip("rfr ltkf", AS_LAYOUT_RU, 0);

	check_flip("brhf", AS_LAYOUT_US, 1);
	check_flip("vsnm", AS_LAYOUT_US, 1);
	check_flip("gbnm", AS_LAYOUT_US, 1);
	check_flip("t'c", AS_LAYOUT_RU, 0);
	check_flip("ru,", AS_LAYOUT_RU, 0);
	check_flip("don't", AS_LAYOUT_US, 0);
	check_flip("hello,", AS_LAYOUT_US, 0);
	check_flip("`krf", AS_LAYOUT_US, 1);
	check_flip("getItem", AS_LAYOUT_US, 0);
	check_flip("PDF", AS_LAYOUT_US, 0);
	check_flip("HTTP", AS_LAYOUT_RU, 0);
	check_flip("Hello World", AS_LAYOUT_US, 0);
	check_flip("GHBDTN", AS_LAYOUT_US, 1);

	check_flip("to", AS_LAYOUT_RU, 1);
	check_flip("on", AS_LAYOUT_RU, 1);
	check_flip("in", AS_LAYOUT_RU, 1);
	check_flip("we", AS_LAYOUT_RU, 1);
	check_flip("go", AS_LAYOUT_RU, 1);
	check_flip("by", AS_LAYOUT_RU, 1);
	check_flip("hi", AS_LAYOUT_RU, 1);
	check_flip("\"nj", AS_LAYOUT_US, 1);
	check_flip("{jhjij", AS_LAYOUT_US, 1);
	check_flip(":bpym", AS_LAYOUT_US, 1);
	check_flip("<skj", AS_LAYOUT_US, 1);
	check_flip("\"hello", AS_LAYOUT_US, 0);
	check_flip("{foo", AS_LAYOUT_US, 0);
	check_flip("<div", AS_LAYOUT_US, 0);
	check_flip("~user", AS_LAYOUT_US, 0);
	check_flip("}foo", AS_LAYOUT_US, 0);
	check_flip("ghbdtn/", AS_LAYOUT_US, 1);
	check_flip("hello.", AS_LAYOUT_RU, 1);
	check_flip("don't", AS_LAYOUT_RU, 1);
	check_flip("lookup", AS_LAYOUT_RU, 1);
	check_flip("toolbox", AS_LAYOUT_RU, 1);
	check_flip("njdfhbz", AS_LAYOUT_US, 1);
	for (i = 0; i < sizeof(cli) / sizeof(cli[0]); i++)
		check_flip(cli[i], AS_LAYOUT_US, 0);
}

static void
test_state_machine(void)
{
	static const uint32_t pat[6] = {
		KEY_G, KEY_H, KEY_B, KEY_D, KEY_T, KEY_N
	};
	struct as_key caps_keys[3] = {
		{ KEY_P, 0, 1, 0 },
		{ KEY_D, 0, 1, 0 },
		{ KEY_F, 0, 1, 0 }
	};
	struct autoswitch_state as;
	size_t j;

	memset(&as, 0, sizeof(as));

	type_word(&as, "ghbdx", AS_LAYOUT_US);
	autoswitch_pop_backspace(&as);
	type_word(&as, "tn", AS_LAYOUT_US);
	if (!autoswitch_on_boundary(&as, KEY_SPACE, 0, AS_LAYOUT_US)) {
		fprintf(stderr, "FAIL: backspace-edited word did not flip\n");
		exit(1);
	}
	if (!as.last_switch.valid || as.last_switch.len != 7) {
		fprintf(stderr, "FAIL: unexpected last_switch state\n");
		exit(1);
	}

	autoswitch_push_char(&as, KEY_A, 0, 0, AS_LAYOUT_RU);
	if (as.last_switch.valid) {
		fprintf(stderr, "FAIL: last_switch should clear on next key\n");
		exit(1);
	}
	type_word(&as, "meow", AS_LAYOUT_US);
	if (autoswitch_on_boundary(&as, KEY_SPACE, 0, AS_LAYOUT_US)) {
		fprintf(stderr, "FAIL: 'meow' should not flip\n");
		exit(1);
	}
	if (as.len) {
		fprintf(stderr, "FAIL: valid 'meow' should reset buffer\n");
		exit(1);
	}
	type_word(&as, "ghbdtn", AS_LAYOUT_US);
	if (!autoswitch_on_boundary(&as, KEY_SPACE, 0, AS_LAYOUT_US) ||
	    as.last_switch.len != 7) {
		fprintf(stderr, "FAIL: 'ghbdtn' after 'meow' should flip only 'ghbdtn'\n");
		exit(1);
	}

	type_word(&as, "hello", AS_LAYOUT_RU);
	if (!autoswitch_on_boundary(&as, KEY_SPACE, 0, AS_LAYOUT_RU) ||
	    as.last_switch.len != 6) {
		fprintf(stderr, "FAIL: 'hello' in RU should flip back to US\n");
		exit(1);
	}
	type_word(&as, "ghbdtn", AS_LAYOUT_US);
	if (!autoswitch_on_boundary(&as, KEY_SPACE, 0, AS_LAYOUT_US) ||
	    as.last_switch.len != 7) {
		fprintf(stderr, "FAIL: repeated US->RU flip failed\n");
		exit(1);
	}

	autoswitch_reset(&as);

	type_word(&as, "z", AS_LAYOUT_US);
	if (autoswitch_on_boundary(&as, KEY_SPACE, 0, AS_LAYOUT_US)) {
		fprintf(stderr, "FAIL: single 1-char word should not flip\n");
		exit(1);
	}
	if (as.word_count != 2) {
		fprintf(stderr, "FAIL: expected word_count == 2\n");
		exit(1);
	}
	type_word(&as, "[jxe", AS_LAYOUT_US);
	if (!autoswitch_on_boundary(&as, KEY_SPACE, 0, AS_LAYOUT_US)) {
		fprintf(stderr, "FAIL: 2-word 'z [jxe' should flip\n");
		exit(1);
	}

	autoswitch_reset(&as);
	type_word(&as, "no", AS_LAYOUT_US);
	if (autoswitch_on_boundary(&as, KEY_SPACE, 0, AS_LAYOUT_US) ||
	    as.word_count != 2) {
		fprintf(stderr, "FAIL: 'no' in US should stay buffered\n");
		exit(1);
	}
	type_word(&as, "gthtl", AS_LAYOUT_US);
	if (!autoswitch_on_boundary(&as, KEY_SPACE, 0, AS_LAYOUT_US) ||
	    as.last_switch.len != 6) {
		fprintf(stderr, "FAIL: 'no gthtl' should flip only 'gthtl '\n");
		exit(1);
	}

	autoswitch_reset(&as);
	type_word(&as, "gh", AS_LAYOUT_US);
	autoswitch_on_boundary(&as, KEY_SPACE, 0, AS_LAYOUT_US);
	type_word(&as, "world", AS_LAYOUT_US);
	if (autoswitch_on_boundary(&as, KEY_SPACE, 0, AS_LAYOUT_US)) {
		fprintf(stderr, "FAIL: 'gh world' should not flip valid 'world'\n");
		exit(1);
	}

	autoswitch_reset(&as);
	type_word(&as, "ghbdtn", AS_LAYOUT_US);
	if (!autoswitch_on_boundary(&as, KEY_SPACE, 0, AS_LAYOUT_US)) {
		fprintf(stderr, "FAIL: 'ghbdtn' should flip before revert test\n");
		exit(1);
	}
	autoswitch_record_revert(&as);
	type_word(&as, "ghbdtn", AS_LAYOUT_US);
	if (autoswitch_on_boundary(&as, KEY_ENTER, 0, AS_LAYOUT_US)) {
		fprintf(stderr, "FAIL: reverted token should not re-flip on Enter\n");
		exit(1);
	}

	autoswitch_reset(&as);
	for (j = 0; j < AS_MAX_KEYS; j++)
		autoswitch_push_char(&as, pat[j % 6], 0, 0, AS_LAYOUT_US);
	if (!autoswitch_on_boundary(&as, KEY_SPACE, 0, AS_LAYOUT_US) ||
	    as.last_switch.len != AS_MAX_KEYS + 1) {
		fprintf(stderr, "FAIL: 64-char boundary should record len 65\n");
		exit(1);
	}
	autoswitch_reset(&as);
	for (j = 0; j < AS_MAX_KEYS + 5; j++)
		autoswitch_push_char(&as, j < 60 ? KEY_Q : KEY_Z, 0, 0,
		    AS_LAYOUT_US);
	autoswitch_pop_backspace(&as);
	if (autoswitch_on_boundary(&as, KEY_SPACE, 0, AS_LAYOUT_US)) {
		fprintf(stderr, "FAIL: overflowed token should not partial-flip\n");
		exit(1);
	}
	if (autoswitch_should_flip(caps_keys, 3, AS_LAYOUT_US)) {
		fprintf(stderr, "FAIL: CapsLock 'pdf' should be skipped\n");
		exit(1);
	}

	autoswitch_reset(&as);
	autoswitch_clear_revert(&as);
	if (as.len || as.last_switch.valid) {
		fprintf(stderr, "FAIL: reset/clear_revert failed\n");
		exit(1);
	}
}

int
main(void)
{
	test_detector();
	test_state_machine();
	return 0;
}
