#define _GNU_SOURCE

#include <linux/input-event-codes.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "autoswitch.h"

struct flip_case {
	const char *s;
	uint32_t layout;
	int expected;
};

struct sim_screen {
	char buf[1024];
	size_t len;
	uint32_t layout;
	uint8_t caps;
	struct autoswitch_state as;
	int switches;
};

struct char_kc_map {
	char ch;
	uint32_t kc;
	uint8_t shifted;
};

struct kc_cp_map {
	uint32_t kc;
	uint32_t en_lo;
	uint32_t en_hi;
	uint32_t ru_lo;
	uint32_t ru_hi;
	uint8_t caps_mask;
};

static const struct kc_cp_map sim_cp_map[] = {
	{ KEY_A, 'a', 'A', 0x0444, 0x0424, 3 },
	{ KEY_B, 'b', 'B', 0x0438, 0x0418, 3 },
	{ KEY_C, 'c', 'C', 0x0441, 0x0421, 3 },
	{ KEY_D, 'd', 'D', 0x0432, 0x0412, 3 },
	{ KEY_E, 'e', 'E', 0x0443, 0x0423, 3 },
	{ KEY_F, 'f', 'F', 0x0430, 0x0410, 3 },
	{ KEY_G, 'g', 'G', 0x043F, 0x041F, 3 },
	{ KEY_H, 'h', 'H', 0x0440, 0x0420, 3 },
	{ KEY_I, 'i', 'I', 0x0448, 0x0428, 3 },
	{ KEY_J, 'j', 'J', 0x043E, 0x041E, 3 },
	{ KEY_K, 'k', 'K', 0x043B, 0x041B, 3 },
	{ KEY_L, 'l', 'L', 0x0434, 0x0414, 3 },
	{ KEY_M, 'm', 'M', 0x044C, 0x042C, 3 },
	{ KEY_N, 'n', 'N', 0x0442, 0x0422, 3 },
	{ KEY_O, 'o', 'O', 0x0449, 0x0429, 3 },
	{ KEY_P, 'p', 'P', 0x0437, 0x0417, 3 },
	{ KEY_Q, 'q', 'Q', 0x0439, 0x0419, 3 },
	{ KEY_R, 'r', 'R', 0x043A, 0x041A, 3 },
	{ KEY_S, 's', 'S', 0x044B, 0x042B, 3 },
	{ KEY_T, 't', 'T', 0x0435, 0x0415, 3 },
	{ KEY_U, 'u', 'U', 0x0433, 0x0413, 3 },
	{ KEY_V, 'v', 'V', 0x043C, 0x041C, 3 },
	{ KEY_W, 'w', 'W', 0x0446, 0x0426, 3 },
	{ KEY_X, 'x', 'X', 0x0447, 0x0427, 3 },
	{ KEY_Y, 'y', 'Y', 0x043D, 0x041D, 3 },
	{ KEY_Z, 'z', 'Z', 0x044F, 0x042F, 3 },
	{ KEY_LEFTBRACE, '[', '{', 0x0445, 0x0425, 2 },
	{ KEY_RIGHTBRACE, ']', '}', 0x044A, 0x042A, 2 },
	{ KEY_SEMICOLON, ';', ':', 0x0436, 0x0416, 2 },
	{ KEY_APOSTROPHE, '\'', '"', 0x044D, 0x042D, 2 },
	{ KEY_GRAVE, '`', '~', 0x0451, 0x0401, 2 },
	{ KEY_COMMA, ',', '<', 0x0431, 0x0411, 2 },
	{ KEY_DOT, '.', '>', 0x044E, 0x042E, 2 },
	{ KEY_SLASH, '/', '?', '.', ',', 0 },
	{ KEY_MINUS, '-', '_', '-', '_', 0 },
	{ KEY_EQUAL, '=', '+', 0, 0, 0 },
	{ KEY_BACKSLASH, '\\', '|', 0, 0, 0 },
	{ KEY_0, '0', ')', '0', ')', 0 },
	{ KEY_1, '1', '!', '1', '!', 0 },
	{ KEY_2, '2', '@', '2', '"', 0 },
	{ KEY_3, '3', '#', '3', '#', 0 },
	{ KEY_4, '4', '$', '4', ';', 0 },
	{ KEY_5, '5', '%', '5', '%', 0 },
	{ KEY_6, '6', '^', '6', ':', 0 },
	{ KEY_7, '7', '&', '7', '?', 0 },
	{ KEY_8, '8', '*', '8', '*', 0 },
	{ KEY_9, '9', '(', '9', '(', 0 }
};

static uint32_t
char_to_keycode(char c, uint8_t *shifted)
{
	static const uint32_t alpha[26] = {
		KEY_A, KEY_B, KEY_C, KEY_D, KEY_E, KEY_F, KEY_G, KEY_H, KEY_I,
		KEY_J, KEY_K, KEY_L, KEY_M, KEY_N, KEY_O, KEY_P, KEY_Q, KEY_R,
		KEY_S, KEY_T, KEY_U, KEY_V, KEY_W, KEY_X, KEY_Y, KEY_Z
	};
	static const struct char_kc_map sym[] = {
		{ '[', KEY_LEFTBRACE, 0 }, { ']', KEY_RIGHTBRACE, 0 },
		{ ';', KEY_SEMICOLON, 0 }, { '\'', KEY_APOSTROPHE, 0 },
		{ '`', KEY_GRAVE, 0 }, { ',', KEY_COMMA, 0 },
		{ '.', KEY_DOT, 0 }, { '/', KEY_SLASH, 0 },
		{ '-', KEY_MINUS, 0 }, { '=', KEY_EQUAL, 0 },
		{ '_', KEY_MINUS, 1 }, { '{', KEY_LEFTBRACE, 1 },
		{ '}', KEY_RIGHTBRACE, 1 }, { ':', KEY_SEMICOLON, 1 },
		{ '"', KEY_APOSTROPHE, 1 }, { '~', KEY_GRAVE, 1 },
		{ '<', KEY_COMMA, 1 }, { '>', KEY_DOT, 1 },
		{ '?', KEY_SLASH, 1 }, { '+', KEY_EQUAL, 1 },
		{ '|', KEY_BACKSLASH, 1 }, { '\\', KEY_BACKSLASH, 0 },
		{ '*', KEY_8, 1 }, { '(', KEY_9, 1 }, { ')', KEY_0, 1 },
		{ '@', KEY_2, 1 }, { '!', KEY_1, 1 }, { '&', KEY_7, 1 },
		{ '0', KEY_0, 0 }, { '1', KEY_1, 0 }, { '2', KEY_2, 0 },
		{ '3', KEY_3, 0 }, { '4', KEY_4, 0 }, { '5', KEY_5, 0 },
		{ '6', KEY_6, 0 }, { '7', KEY_7, 0 },
		{ ' ', KEY_SPACE, 0 }, { '\n', KEY_ENTER, 0 }
	};
	size_t i;

	*shifted = 0;
	if (c >= 'A' && c <= 'Z') {
		*shifted = 1;
		c = (char)(c - 'A' + 'a');
	}
	if (c >= 'a' && c <= 'z')
		return alpha[c - 'a'];
	for (i = 0; i < sizeof(sym) / sizeof(sym[0]); i++) {
		if (sym[i].ch == c) {
			*shifted = sym[i].shifted;
			return sym[i].kc;
		}
	}
	return 0;
}

static size_t
build_keys(const char *s, struct as_key *out)
{
	size_t i;
	size_t n = 0;
	uint8_t shifted;

	for (i = 0; s[i]; i++) {
		out[n].keycode = char_to_keycode(s[i], &shifted);
		out[n].shifted = shifted;
		out[n].upper = shifted;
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
		fprintf(stderr, "FAIL: '%s' layout=%u expected=%d got=%d\n", s, layout, expected, got);
		exit(1);
	}
}

static void
check_cases(const struct flip_case *items, size_t n)
{
	size_t i;

	for (i = 0; i < n; i++)
		check_flip(items[i].s, items[i].layout, items[i].expected);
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
test_detector_core(void)
{
	static const struct flip_case items[] = {
		{ "ghbdtn", AS_LAYOUT_US, 1 }, { "z[jxe", AS_LAYOUT_US, 1 }, { "cj;fktybt", AS_LAYOUT_US, 1 },
		{ "rfr ltkf", AS_LAYOUT_US, 1 }, { "z [jxe", AS_LAYOUT_US, 1 }, { "b dct", AS_LAYOUT_US, 1 },
		{ "list", AS_LAYOUT_RU, 1 }, { "hello", AS_LAYOUT_RU, 1 }, { "world", AS_LAYOUT_RU, 1 },
		{ "sudo", AS_LAYOUT_RU, 1 }, { "git status", AS_LAYOUT_RU, 1 }, { "hello world", AS_LAYOUT_US, 0 },
		{ "git status", AS_LAYOUT_US, 0 }, { "gcc -O2", AS_LAYOUT_US, 0 }, { "lcd", AS_LAYOUT_US, 0 },
		{ "jpg", AS_LAYOUT_US, 0 }, { "foo_bar", AS_LAYOUT_US, 0 }, { "a=1", AS_LAYOUT_US, 0 },
		{ "../src", AS_LAYOUT_US, 0 }, { "ghbdtn vbh", AS_LAYOUT_RU, 0 }, { "rfr ltkf", AS_LAYOUT_RU, 0 },
		{ "brhf", AS_LAYOUT_US, 1 }, { "vsnm", AS_LAYOUT_US, 1 }, { "gbnm", AS_LAYOUT_US, 1 },
		{ "t'c", AS_LAYOUT_RU, 0 }, { "ru,", AS_LAYOUT_RU, 0 }, { "don't", AS_LAYOUT_US, 0 },
		{ "hello,", AS_LAYOUT_US, 0 }, { "`krf", AS_LAYOUT_US, 1 }, { "getItem", AS_LAYOUT_US, 0 },
		{ "PDF", AS_LAYOUT_US, 0 }, { "HTTP", AS_LAYOUT_RU, 0 }, { "Hello World", AS_LAYOUT_US, 0 },
		{ "GHBDTN", AS_LAYOUT_US, 1 }, { "ghbdtn", 2, 0 }, { "hello", 2, 0 }
	};

	check_cases(items, sizeof(items) / sizeof(items[0]));
}

static void
test_detector_punct_and_words(void)
{
	static const struct flip_case items[] = {
		{ "\"nj", AS_LAYOUT_US, 1 }, { "{jhjij", AS_LAYOUT_US, 1 }, { ":bpym", AS_LAYOUT_US, 1 },
		{ "<skj", AS_LAYOUT_US, 1 }, { "\"hello", AS_LAYOUT_US, 0 }, { "{foo", AS_LAYOUT_US, 0 },
		{ "<div", AS_LAYOUT_US, 0 }, { "~user", AS_LAYOUT_US, 0 }, { "}foo", AS_LAYOUT_US, 0 },
		{ "ghbdtn/", AS_LAYOUT_US, 1 }, { "hello.", AS_LAYOUT_RU, 1 }, { "don't", AS_LAYOUT_RU, 1 },
		{ "lookup", AS_LAYOUT_RU, 1 }, { "toolbox", AS_LAYOUT_RU, 1 }, { "njdfhbz", AS_LAYOUT_US, 1 },
		{ "vjz", AS_LAYOUT_US, 1 }, { "hfp", AS_LAYOUT_US, 1 }, { "dfc", AS_LAYOUT_US, 1 },
		{ "lkz", AS_LAYOUT_US, 1 }, { "rnj", AS_LAYOUT_US, 1 }, { "new", AS_LAYOUT_RU, 1 },
		{ "knew", AS_LAYOUT_RU, 1 }, { "him", AS_LAYOUT_RU, 1 }, { "rke,", AS_LAYOUT_RU, 0 },
		{ "plz", AS_LAYOUT_US, 0 }, { "ltd", AS_LAYOUT_US, 0 }, { "ghbdtn!", AS_LAYOUT_US, 1 },
		{ "ghbdtn&", AS_LAYOUT_US, 1 }, { "hello!", AS_LAYOUT_RU, 1 }, { "ghbdtn..", AS_LAYOUT_US, 1 },
		{ "{JHJIJ", AS_LAYOUT_US, 1 }, { "event", AS_LAYOUT_RU, 1 }, { "entire", AS_LAYOUT_RU, 1 },
		{ "recently", AS_LAYOUT_RU, 1 }, { "even", AS_LAYOUT_RU, 1 }, { "their", AS_LAYOUT_RU, 1 },
		{ "vjbv", AS_LAYOUT_US, 1 }, { "vbcc", AS_LAYOUT_US, 1 }, { "nbgf", AS_LAYOUT_US, 1 },
		{ "jnwf", AS_LAYOUT_US, 1 }, { "ptvkt", AS_LAYOUT_US, 1 }, { "xfc", AS_LAYOUT_US, 1 },
		{ "kexit", AS_LAYOUT_RU, 0 }, { "kexitt", AS_LAYOUT_RU, 0 }, { "blen", AS_LAYOUT_RU, 0 },
		{ "inere", AS_LAYOUT_RU, 0 }, { "xkb", AS_LAYOUT_US, 0 }, { "brb", AS_LAYOUT_US, 0 },
		{ "-O2", AS_LAYOUT_US, 0 }, { "-rf", AS_LAYOUT_US, 0 }, { "xnj-nj", AS_LAYOUT_US, 1 },
		{ "Djj,ot-nj?", AS_LAYOUT_US, 1 }, { "@Njv?", AS_LAYOUT_US, 1 },
		{ "return;", AS_LAYOUT_US, 0 }, { "continue;", AS_LAYOUT_US, 0 }, { "void;", AS_LAYOUT_US, 0 },
		{ "config.h", AS_LAYOUT_US, 0 }, { "dwl.c", AS_LAYOUT_US, 0 }, { ".gitignore", AS_LAYOUT_US, 0 },
		{ "google.com", AS_LAYOUT_US, 0 }, { "github.com", AS_LAYOUT_US, 0 }, { "foo,bar", AS_LAYOUT_US, 0 },
		{ "a[i]", AS_LAYOUT_US, 0 }, { "arr[i]", AS_LAYOUT_US, 0 }, { "[data]", AS_LAYOUT_US, 0 },
		{ "'hello'", AS_LAYOUT_US, 0 }, { "`code`", AS_LAYOUT_US, 0 }, { "e.g.", AS_LAYOUT_US, 0 },
		{ "don't!", AS_LAYOUT_US, 0 }, { "don't?", AS_LAYOUT_US, 0 }, { "don't.", AS_LAYOUT_US, 0 },
		{ "can't!", AS_LAYOUT_US, 0 }, { "won't?", AS_LAYOUT_US, 0 }, { "I'll.", AS_LAYOUT_US, 0 },
		{ "we're!", AS_LAYOUT_US, 0 }, { "you've.", AS_LAYOUT_US, 0 }, { "(word.)", AS_LAYOUT_US, 0 },
		{ "(good.)", AS_LAYOUT_US, 0 }, { "(text,)", AS_LAYOUT_US, 0 }, { "\"word,\"", AS_LAYOUT_US, 0 },
		{ "\"good.\"", AS_LAYOUT_US, 0 }, { "don't!", AS_LAYOUT_RU, 1 }, { "don't.", AS_LAYOUT_RU, 1 },
		{ "can't!", AS_LAYOUT_RU, 1 }, { "fine.", AS_LAYOUT_RU, 1 }, { "hey,", AS_LAYOUT_RU, 1 },
		{ "yes.", AS_LAYOUT_RU, 1 }, { "time.", AS_LAYOUT_RU, 1 }, { "c]tpl", AS_LAYOUT_US, 1 },
		{ "j,]trn", AS_LAYOUT_US, 1 }, { "e;", AS_LAYOUT_US, 1 }, { "'[", AS_LAYOUT_US, 1 },
		{ "b[", AS_LAYOUT_US, 1 }, { "t`", AS_LAYOUT_US, 1 }, { ",sk", AS_LAYOUT_US, 1 },
		{ "'rptvgkzh", AS_LAYOUT_US, 1 }
	};

	check_cases(items, sizeof(items) / sizeof(items[0]));
}

static void
test_detector_guards_and_two_letter(void)
{
	static const struct flip_case items[] = {
		{ "bnfr", AS_LAYOUT_US, 1 }, { "blnb", AS_LAYOUT_US, 1 }, { "nsczx", AS_LAYOUT_US, 1 },
		{ "lzlz", AS_LAYOUT_US, 1 }, { "cvsck", AS_LAYOUT_US, 1 }, { "vfrc", AS_LAYOUT_US, 1 },
		{ "ctrc", AS_LAYOUT_US, 1 }, { "rtqn", AS_LAYOUT_US, 1 }, { "hbnv", AS_LAYOUT_US, 1 },
		{ "rflh", AS_LAYOUT_US, 1 }, { "kscsq", AS_LAYOUT_US, 1 }, { "pfxtv", AS_LAYOUT_US, 1 },
		{ "ljxm", AS_LAYOUT_US, 1 }, { "hdtv", AS_LAYOUT_US, 0 }, { "gmbh", AS_LAYOUT_US, 0 },
		{ "phpbb", AS_LAYOUT_US, 0 }, { "https", AS_LAYOUT_US, 0 }, { "http", AS_LAYOUT_US, 0 },
		{ "to", AS_LAYOUT_RU, 1 }, { "on", AS_LAYOUT_RU, 1 }, { "in", AS_LAYOUT_RU, 1 },
		{ "we", AS_LAYOUT_RU, 1 }, { "go", AS_LAYOUT_RU, 1 }, { "by", AS_LAYOUT_RU, 1 },
		{ "hi", AS_LAYOUT_RU, 1 }, { "if", AS_LAYOUT_RU, 1 }, { "nj", AS_LAYOUT_US, 1 },
		{ "tt", AS_LAYOUT_US, 1 }, { "yt", AS_LAYOUT_US, 0 }, { "pf", AS_LAYOUT_US, 0 }
	};
	static const char *const cli[] = {
		"ls", "cd", "rg", "cp", "mv", "rm", "vi", "ps", "df",
		"du", "ip", "id", "go", "sh", "su", "dd", "ln", "wc",
		"tr", "cc", "ld", "ar", "nm", "jq", "fd"
	};
	size_t i;

	check_cases(items, sizeof(items) / sizeof(items[0]));
	for (i = 0; i < sizeof(cli) / sizeof(cli[0]); i++)
		check_flip(cli[i], AS_LAYOUT_US, 0);
}

static void
test_sm_basic(void)
{
	struct autoswitch_state as;

	memset(&as, 0, sizeof(as));
	type_word(&as, "ghbdx", AS_LAYOUT_US);
	autoswitch_pop_backspace(&as);
	type_word(&as, "tn", AS_LAYOUT_US);
	if (!autoswitch_on_boundary(&as, KEY_SPACE, 0, AS_LAYOUT_US) || !as.last_switch.valid || as.last_switch.len != 7) {
		fprintf(stderr, "FAIL: backspace-edited word did not flip\n");
		exit(1);
	}
	autoswitch_push_char(&as, KEY_A, 0, 0, AS_LAYOUT_RU);
	if (!as.last_switch.valid || as.last_switch.tail_len != 1) {
		fprintf(stderr, "FAIL: last_switch should buffer tail on next key\n");
		exit(1);
	}
	autoswitch_clear_revert(&as);
	type_word(&as, "meow", AS_LAYOUT_US);
	if (autoswitch_on_boundary(&as, KEY_SPACE, 0, AS_LAYOUT_US) || as.word_count) {
		fprintf(stderr, "FAIL: valid 'meow' should not flip and should clear active state\n");
		exit(1);
	}
	type_word(&as, "ghbdtn", AS_LAYOUT_US);
	if (!autoswitch_on_boundary(&as, KEY_SPACE, 0, AS_LAYOUT_US) || as.last_switch.len != 7) {
		fprintf(stderr, "FAIL: 'ghbdtn' after 'meow' should flip only 'ghbdtn'\n");
		exit(1);
	}
	type_word(&as, "hello", AS_LAYOUT_RU);
	if (!autoswitch_on_boundary(&as, KEY_SPACE, 0, AS_LAYOUT_RU) || as.last_switch.len != 6) {
		fprintf(stderr, "FAIL: 'hello' in RU should flip back to US\n");
		exit(1);
	}
	type_word(&as, "ghbdtn", AS_LAYOUT_US);
	if (!autoswitch_on_boundary(&as, KEY_SPACE, 0, AS_LAYOUT_US) || as.last_switch.len != 7) {
		fprintf(stderr, "FAIL: repeated US->RU flip failed\n");
		exit(1);
	}
	autoswitch_free(&as);
}

static void
test_sm_two_word(void)
{
	struct autoswitch_state as;

	memset(&as, 0, sizeof(as));
	type_word(&as, "z", AS_LAYOUT_US);
	if (autoswitch_on_boundary(&as, KEY_SPACE, 0, AS_LAYOUT_US) || as.word_count != 2) {
		fprintf(stderr, "FAIL: single 1-char word should buffer as word 1\n");
		exit(1);
	}
	type_word(&as, "[jxe", AS_LAYOUT_US);
	if (!autoswitch_on_boundary(&as, KEY_SPACE, 0, AS_LAYOUT_US)) {
		fprintf(stderr, "FAIL: 2-word 'z [jxe' should flip\n");
		exit(1);
	}
	autoswitch_reset(&as);
	type_word(&as, "no", AS_LAYOUT_US);
	if (autoswitch_on_boundary(&as, KEY_SPACE, 0, AS_LAYOUT_US) || as.word_count != 2) {
		fprintf(stderr, "FAIL: 'no' in US should stay buffered\n");
		exit(1);
	}
	type_word(&as, "gthtl", AS_LAYOUT_US);
	if (!autoswitch_on_boundary(&as, KEY_SPACE, 0, AS_LAYOUT_US) || as.last_switch.len != 6) {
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
	if (as.word_count || as.len != 6) {
		fprintf(stderr, "FAIL: valid second word 'world' should settle buffer with only 'world '\n");
		exit(1);
	}
	autoswitch_free(&as);
}

static void
test_sm_revert_and_overflow(void)
{
	static const uint32_t pat[6] = { KEY_G, KEY_H, KEY_B, KEY_D, KEY_T, KEY_N };
	static const struct as_key caps_keys[3] = { { KEY_P, 0, 1 }, { KEY_D, 0, 1 }, { KEY_F, 0, 1 } };
	struct autoswitch_state as;
	struct autoswitch_f11_op op;
	size_t j;

	memset(&as, 0, sizeof(as));
	type_word(&as, "ghbdtn", AS_LAYOUT_US);
	if (!autoswitch_on_boundary(&as, KEY_SPACE, 0, AS_LAYOUT_US)) {
		fprintf(stderr, "FAIL: 'ghbdtn' should flip before revert test\n");
		exit(1);
	}
	if (!autoswitch_f11(&as, AS_LAYOUT_RU, &op) || !op.excl_changed || op.target_layout != AS_LAYOUT_US) {
		fprintf(stderr, "FAIL: F11 revert failed\n");
		exit(1);
	}
	type_word(&as, "ghbdtn", AS_LAYOUT_US);
	if (autoswitch_on_boundary(&as, KEY_ENTER, 0, AS_LAYOUT_US)) {
		fprintf(stderr, "FAIL: reverted token should not re-flip on Enter\n");
		exit(1);
	}
	autoswitch_reset(&as);
	for (j = 0; j < AS_MAX_KEYS; j++)
		autoswitch_push_char(&as, pat[j % 6], 0, 0, AS_LAYOUT_US);
	if (!autoswitch_on_boundary(&as, KEY_SPACE, 0, AS_LAYOUT_US) || as.last_switch.len != AS_MAX_KEYS + 1) {
		fprintf(stderr, "FAIL: 64-char boundary should record len 65\n");
		exit(1);
	}
	autoswitch_reset(&as);
	for (j = 0; j < AS_MAX_KEYS + 5; j++)
		autoswitch_push_char(&as, j < 60 ? KEY_Q : KEY_Z, 0, 0, AS_LAYOUT_US);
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
	autoswitch_free(&as);
}

static void
sim_init(struct sim_screen *s, uint32_t layout)
{
	memset(s, 0, sizeof(*s));
	s->layout = layout;
}

static void
sim_append_cp(struct sim_screen *s, uint32_t cp)
{
	if (!cp)
		return;
	if (cp < 0x80) {
		if (s->len + 1 >= sizeof(s->buf))
			return;
		s->buf[s->len++] = (char)cp;
	} else {
		if (s->len + 2 >= sizeof(s->buf))
			return;
		s->buf[s->len++] = (char)(0xC0U | (cp >> 6));
		s->buf[s->len++] = (char)(0x80U | (cp & 0x3FU));
	}
	s->buf[s->len] = '\0';
}

static void
sim_pop_cp(struct sim_screen *s)
{
	if (!s->len)
		return;
	s->len--;
	while (s->len > 0 && ((unsigned char)s->buf[s->len] & 0xC0U) == 0x80U)
		s->len--;
	s->buf[s->len] = '\0';
}

static uint32_t
sim_kc_to_cp(uint32_t kc, uint8_t shifted, uint8_t caps, uint32_t layout)
{
	size_t i;
	uint8_t hi;

	if (kc == KEY_SPACE)
		return ' ';
	if (kc == KEY_ENTER)
		return '\n';
	for (i = 0; i < sizeof(sim_cp_map) / sizeof(sim_cp_map[0]); i++) {
		if (sim_cp_map[i].kc != kc)
			continue;
		if (layout == AS_LAYOUT_RU) {
			hi = (sim_cp_map[i].caps_mask & 2) ? (uint8_t)(shifted ^ caps) : shifted;
			return hi ? sim_cp_map[i].ru_hi : sim_cp_map[i].ru_lo;
		}
		hi = (sim_cp_map[i].caps_mask & 1) ? (uint8_t)(shifted ^ caps) : shifted;
		return hi ? sim_cp_map[i].en_hi : sim_cp_map[i].en_lo;
	}
	return 0;
}

static void
sim_press(struct sim_screen *s, uint32_t kc, uint8_t shifted)
{
	size_t i;
	uint8_t upper;

	if (kc == KEY_BACKSPACE) {
		sim_pop_cp(s);
		autoswitch_pop_backspace(&s->as);
		return;
	}
	if (kc == KEY_SPACE || kc == KEY_ENTER) {
		if (!autoswitch_on_boundary(&s->as, kc, shifted, s->layout)) {
			sim_append_cp(s, sim_kc_to_cp(kc, shifted, s->caps, s->layout));
			return;
		}
		for (i = 0; i + 1 < s->as.last_switch.len; i++)
			sim_pop_cp(s);
		s->layout ^= 1;
		s->switches++;
		for (i = 0; i < s->as.last_switch.len; i++)
			sim_append_cp(s, sim_kc_to_cp(s->as.last_switch.keys[i].keycode, s->as.last_switch.keys[i].shifted, s->caps, s->layout));
		return;
	}
	if (autoswitch_tracks_key(kc)) {
		upper = (uint8_t)(shifted ^ s->caps);
		autoswitch_push_char(&s->as, kc, shifted, upper, s->layout);
		sim_append_cp(s, sim_kc_to_cp(kc, shifted, s->caps, s->layout));
		return;
	}
	autoswitch_reset(&s->as);
	autoswitch_clear_revert(&s->as);
}

static void
sim_f11(struct sim_screen *s)
{
	struct autoswitch_f11_op op;
	size_t i;

	if (!autoswitch_f11(&s->as, s->layout, &op))
		return;
	for (i = 0; i < op.bs_count; i++)
		sim_pop_cp(s);
	s->layout = op.target_layout;
	for (i = 0; i < op.len; i++)
		sim_append_cp(s, sim_kc_to_cp(op.keys[i].keycode, op.keys[i].shifted, s->caps, s->layout));
	for (i = 0; i < op.tail_len; i++)
		sim_append_cp(s, sim_kc_to_cp(op.tail[i].keycode, op.tail[i].shifted, s->caps, s->layout));
}

static void
sim_type_keys(struct sim_screen *s, const char *seq)
{
	size_t i;
	uint8_t shifted;
	uint32_t kc;

	for (i = 0; seq[i]; i++) {
		if (seq[i] == '\b') {
			sim_press(s, KEY_BACKSPACE, 0);
			continue;
		}
		kc = char_to_keycode(seq[i], &shifted);
		if (!kc) {
			fprintf(stderr, "FAIL: unmapped sim char '%c'\n", seq[i]);
			exit(1);
		}
		sim_press(s, kc, shifted);
	}
}

static void
test_sim_smoke(void)
{
	struct sim_screen s;

	sim_init(&s, AS_LAYOUT_US);
	sim_type_keys(&s, "ghbdtn ");
	if (strcmp(s.buf, "привет ") || s.layout != AS_LAYOUT_RU) {
		fprintf(stderr, "FAIL: sim smoke got '%s'\n", s.buf);
		exit(1);
	}
	sim_f11(&s);
	if (strcmp(s.buf, "ghbdtn ") || s.layout != AS_LAYOUT_US) {
		fprintf(stderr, "FAIL: sim F11 revert got '%s'\n", s.buf);
		exit(1);
	}
	sim_f11(&s);
	if (strcmp(s.buf, "привет ") || s.layout != AS_LAYOUT_RU || s.as.excl_len) {
		fprintf(stderr, "FAIL: sim F11 undo got '%s' excl=%zu\n", s.buf, s.as.excl_len);
		exit(1);
	}
	autoswitch_free(&s.as);
}

static void
sim_expect(uint32_t init_layout, const char *seq, const char *expected, int max_switches)
{
	struct sim_screen s;

	sim_init(&s, init_layout);
	sim_type_keys(&s, seq);
	if (strcmp(s.buf, expected)) {
		fprintf(stderr, "FAIL: seq='%s'\n  expected='%s'\n  got     ='%s'\n", seq, expected, s.buf);
		exit(1);
	}
	if (max_switches >= 0 && s.switches > max_switches) {
		fprintf(stderr, "FAIL: seq='%s' switches=%d > max=%d\n", seq, s.switches, max_switches);
		exit(1);
	}
	autoswitch_free(&s.as);
}

static void
test_rw_sentences_and_cli(void)
{
	static const char *const no_fp_us[] = {
		"git commit -m \"fix bug\" ",
		"ssh user@host ",
		"grep -rn foo src/ ",
		"sudo systemctl restart ",
		"curl https://example.com/api/v1 ",
		"rm -rf tmp ",
		"const char *ptr ",
		"printf(\"hello\\n\"); ",
		"{foo bar} ",
		"<div class=\"x\"> ",
		"uint32_t malloc sizeof dwl xkb tmux nvim ",
		"ok lol idk btw imo tbh fyi thx plz sry np gg "
	};
	size_t i;

	sim_expect(AS_LAYOUT_US, "\"nj ntcn/ {jhjij? lfdfq/ :bpym b <skj ltkj&\n", "Это тест. Хорошо, давай. Жизнь и Было дело?\n", -1);
	sim_expect(AS_LAYOUT_RU, "Hello world. I don't stop, really.\n", "Hello world. I don't stop, really.\n", -1);
	sim_expect(AS_LAYOUT_RU, "gjabrcbk bug d jcyjdyjv ", "пофиксил bug в основном ", 2);
	sim_expect(AS_LAYOUT_RU, "pfgeibk fix yf cthdth ", "запушил fix на сервер ", 2);
	for (i = 0; i < sizeof(no_fp_us) / sizeof(no_fp_us[0]); i++)
		sim_expect(AS_LAYOUT_US, no_fp_us[i], no_fp_us[i], 0);
	sim_expect(AS_LAYOUT_RU, "ghbd cgc [p yjhv of ", "прив спс хз норм ща ", 0);
	sim_expect(AS_LAYOUT_US, "ghbdxx\b\btn ", "привет ", 1);
	sim_expect(AS_LAYOUT_US, "hello \bworld ", "helloworld ", 0);
	sim_expect(AS_LAYOUT_US, "no  ", "no  ", 0);
}

static void
test_rw_caps_and_overflow(void)
{
	struct sim_screen s;
	size_t i;

	sim_init(&s, AS_LAYOUT_US);
	s.caps = 1;
	sim_type_keys(&s, "pdf ");
	if (strcmp(s.buf, "PDF ") || s.switches) {
		fprintf(stderr, "FAIL: CapsLock 'pdf' got '%s' sw=%d\n", s.buf, s.switches);
		exit(1);
	}
	sim_init(&s, AS_LAYOUT_US);
	s.caps = 1;
	sim_type_keys(&s, "ghbdtn ");
	if (strcmp(s.buf, "ПРИВЕТ ") || s.layout != AS_LAYOUT_RU) {
		fprintf(stderr, "FAIL: CapsLock 'ghbdtn' got '%s'\n", s.buf);
		exit(1);
	}
	sim_init(&s, AS_LAYOUT_US);
	for (i = 0; i < 70; i++)
		sim_press(&s, KEY_A, 0);
	sim_type_keys(&s, "\b\b ghbdtn ");
	if (s.layout != AS_LAYOUT_RU || s.switches != 1 || s.len != 82 || strncmp(s.buf, "aaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaa привет ", 82)) {
		fprintf(stderr, "FAIL: 70-char overflow test got '%s' sw=%d\n", s.buf, s.switches);
		exit(1);
	}
	sim_init(&s, AS_LAYOUT_US);
	sim_type_keys(&s, "ghbdtn \b");
	sim_f11(&s);
	if (strcmp(s.buf, "привет") || s.layout != AS_LAYOUT_RU) {
		fprintf(stderr, "FAIL: backspace after flip broke F11 noop: '%s'\n", s.buf);
		exit(1);
	}
	sim_init(&s, AS_LAYOUT_US);
	sim_type_keys(&s, "z \b");
	if (s.as.len || s.as.word_count || strcmp(s.buf, "z")) {
		fprintf(stderr, "FAIL: backspace across space in wc=2: '%s'\n", s.buf);
		exit(1);
	}
}

static void
test_rw_excl_growth(void)
{
	static const char suf[7] = "fjbtdy";
	struct sim_screen s;
	size_t i;
	char tok[16];

	sim_init(&s, AS_LAYOUT_US);
	sim_type_keys(&s, "ghbdtn ");
	if (s.layout != AS_LAYOUT_RU) {
		fprintf(stderr, "FAIL: unbounded setup failed\n");
		exit(1);
	}
	sim_f11(&s);
	for (i = 0; i < 36; i++) {
		tok[0] = 'g';
		tok[1] = 'h';
		tok[2] = 'b';
		tok[3] = 'd';
		tok[4] = 't';
		tok[5] = 'n';
		tok[6] = suf[i % 6];
		tok[7] = suf[i / 6];
		tok[8] = ' ';
		tok[9] = '\0';
		s.layout = AS_LAYOUT_US;
		sim_type_keys(&s, tok);
		if (s.layout != AS_LAYOUT_RU) {
			fprintf(stderr, "FAIL: excl filler %zu did not flip\n", i);
			exit(1);
		}
		sim_f11(&s);
	}
	s.layout = AS_LAYOUT_US;
	sim_type_keys(&s, "ghbdtn ");
	if (s.layout != AS_LAYOUT_US) {
		fprintf(stderr, "FAIL: 37th excl entry should stay blocked\n");
		exit(1);
	}
	autoswitch_free(&s.as);
}

static void
test_rw_f11_flows(void)
{
	struct sim_screen s;

	sim_init(&s, AS_LAYOUT_US);
	sim_type_keys(&s, "pdf he ");
	if (strcmp(s.buf, "зва ру ") || s.layout != AS_LAYOUT_RU) {
		fprintf(stderr, "FAIL: delayed FP setup got '%s'\n", s.buf);
		exit(1);
	}
	sim_f11(&s);
	if (strcmp(s.buf, "pdf he ") || s.layout != AS_LAYOUT_US || !s.as.excl_len) {
		fprintf(stderr, "FAIL: delayed FP revert got '%s'\n", s.buf);
		exit(1);
	}
	sim_f11(&s);
	if (strcmp(s.buf, "зва ру ") || s.layout != AS_LAYOUT_RU || s.as.excl_len) {
		fprintf(stderr, "FAIL: delayed FP undo got '%s' excl=%zu\n", s.buf, s.as.excl_len);
		exit(1);
	}
	autoswitch_free(&s.as);

	sim_init(&s, AS_LAYOUT_RU);
	sim_type_keys(&s, "herb ");
	if (strcmp(s.buf, "руки ") || s.layout != AS_LAYOUT_RU) {
		fprintf(stderr, "FAIL: FN setup got '%s'\n", s.buf);
		exit(1);
	}
	sim_f11(&s);
	if (strcmp(s.buf, "herb ") || s.layout != AS_LAYOUT_US) {
		fprintf(stderr, "FAIL: FN F11 after reset got '%s'\n", s.buf);
		exit(1);
	}
	sim_f11(&s);
	if (strcmp(s.buf, "руки ") || s.layout != AS_LAYOUT_RU || !s.as.excl_len) {
		fprintf(stderr, "FAIL: FN F11 undo got '%s'\n", s.buf);
		exit(1);
	}
	autoswitch_free(&s.as);
}

static void
test_rw_f11_midword_and_expiry(void)
{
	struct sim_screen s;

	sim_init(&s, AS_LAYOUT_RU);
	sim_type_keys(&s, "herb");
	sim_f11(&s);
	if (strcmp(s.buf, "herb") || s.layout != AS_LAYOUT_US) {
		fprintf(stderr, "FAIL: mid-word FN F11 got '%s'\n", s.buf);
		exit(1);
	}
	autoswitch_free(&s.as);

	sim_init(&s, AS_LAYOUT_US);
	sim_type_keys(&s, "ghbdtn foo bar ");
	sim_f11(&s);
	if (strncmp(s.buf, "привет", 12)) {
		fprintf(stderr, "FAIL: tail should expire after 2 spaces: '%s'\n", s.buf);
		exit(1);
	}
	autoswitch_free(&s.as);
}

static void
test_punctuation_and_excl(void)
{
	struct sim_screen s;

	sim_expect(AS_LAYOUT_US, "D rfre. ", "В какую ", 1);
	sim_expect(AS_LAYOUT_US, "@Z nfr hfl@ ", "\"Я так рад\" ", 1);
	sim_expect(AS_LAYOUT_US, "@Njv? ghb,thbcm@ ", "\"Том, приберись\" ", 1);
	sim_expect(AS_LAYOUT_US, "Djj,ot-nj? ghj,ktvf ", "Вообще-то, проблема ", 1);
	sim_expect(AS_LAYOUT_US, "xnj-nj ", "что-то ", 1);
	sim_expect(AS_LAYOUT_US, "gcc -O2 -rf foo_bar a=1 ../src ", "gcc -O2 -rf foo_bar a=1 ../src ", 0);

	sim_init(&s, AS_LAYOUT_US);
	sim_type_keys(&s, "pdf. ");
	if (s.layout != AS_LAYOUT_RU) {
		fprintf(stderr, "FAIL: 'pdf.' setup did not flip: '%s'\n", s.buf);
		exit(1);
	}
	sim_f11(&s);
	if (strcmp(s.buf, "pdf. ") || s.layout != AS_LAYOUT_US) {
		fprintf(stderr, "FAIL: 'pdf.' F11 revert got '%s'\n", s.buf);
		exit(1);
	}
	sim_type_keys(&s, "pdf ");
	if (strcmp(s.buf, "pdf. pdf ") || s.layout != AS_LAYOUT_US) {
		fprintf(stderr, "FAIL: normalized excl did not block 'pdf': '%s'\n", s.buf);
		exit(1);
	}
	autoswitch_free(&s.as);
}

static void
check_excl_seq(struct sim_screen *s, const char *seq, const char *want, const char *msg)
{
	sim_type_keys(s, seq);
	if (strcmp(s->buf, want) || s->layout != AS_LAYOUT_US || s->switches != 1) {
		fprintf(stderr, "FAIL: %s: '%s' sw=%d\n", msg, s->buf, s->switches);
		exit(1);
	}
}

static void
test_excl_two_word_bypass(void)
{
	struct sim_screen s;

	sim_init(&s, AS_LAYOUT_US);
	sim_type_keys(&s, "pdf ");
	if (s.layout != AS_LAYOUT_RU) {
		fprintf(stderr, "FAIL: 'pdf' setup did not flip: '%s'\n", s.buf);
		exit(1);
	}
	sim_f11(&s);
	if (strcmp(s.buf, "pdf ") || s.layout != AS_LAYOUT_US) {
		fprintf(stderr, "FAIL: 'pdf' F11 revert got '%s'\n", s.buf);
		exit(1);
	}
	check_excl_seq(&s, "pdf z ", "pdf pdf z ", "excluded 'pdf' bypassed via 2-word pair");
	check_excl_seq(&s, "no pdf z ", "pdf pdf z no pdf z ", "excluded 'pdf' after 'no' bypassed");
	autoswitch_reset(&s.as);
	check_excl_seq(&s, "cd pdf ", "pdf pdf z no pdf z cd pdf ", "excluded 'pdf' after 'cd' bypassed");
	autoswitch_reset(&s.as);
	check_excl_seq(&s, "z pdf ", "pdf pdf z no pdf z cd pdf z pdf ", "excluded 'pdf' after 'z' bypassed");
	autoswitch_reset(&s.as);
	check_excl_seq(&s, "\"pdf\" ", "pdf pdf z no pdf z cd pdf z pdf \"pdf\" ", "excluded 'pdf' in double quotes bypassed");
	autoswitch_free(&s.as);

	sim_init(&s, AS_LAYOUT_US);
	sim_type_keys(&s, "\"nj ");
	if (strcmp(s.buf, "Это ") || s.layout != AS_LAYOUT_RU) {
		fprintf(stderr, "FAIL: '\"nj' setup failed: '%s'\n", s.buf);
		exit(1);
	}
	sim_f11(&s);
	sim_type_keys(&s, "nj ");
	if (strcmp(s.buf, "\"nj то ") || s.layout != AS_LAYOUT_RU) {
		fprintf(stderr, "FAIL: excluding '\"nj' should not exclude 'nj': '%s'\n", s.buf);
		exit(1);
	}
	autoswitch_free(&s.as);
}

static void
test_excl_pair_blocks_reflip(void)
{
	struct sim_screen s;

	sim_init(&s, AS_LAYOUT_US);
	sim_type_keys(&s, "pdf he ");
	if (strcmp(s.buf, "зва ру ") || s.layout != AS_LAYOUT_RU) {
		fprintf(stderr, "FAIL: 'pdf he' pair excl setup got '%s'\n", s.buf);
		exit(1);
	}
	sim_f11(&s);
	if (strcmp(s.buf, "pdf he ") || s.layout != AS_LAYOUT_US) {
		fprintf(stderr, "FAIL: 'pdf he' pair excl revert got '%s'\n", s.buf);
		exit(1);
	}
	sim_type_keys(&s, "pdf he ");
	if (strcmp(s.buf, "pdf he pdf he ") || s.layout != AS_LAYOUT_US) {
		fprintf(stderr, "FAIL: excluded 2-word pair 'pdf he' re-flipped: '%s'\n", s.buf);
		exit(1);
	}
	autoswitch_free(&s.as);
}

static void
test_runtime_safety(void)
{
	struct sim_screen s;
	struct autoswitch_f11_op op;

	sim_init(&s, 2);
	autoswitch_push_char(&s.as, KEY_G, 0, 0, 2);
	autoswitch_push_char(&s.as, KEY_H, 0, 0, 2);
	if (s.as.len || autoswitch_on_boundary(&s.as, KEY_SPACE, 0, 2) || autoswitch_f11(&s.as, 2, &op)) {
		fprintf(stderr, "FAIL: layout 2 should be a safe no-op\n");
		exit(1);
	}
	autoswitch_free(&s.as);

	sim_init(&s, AS_LAYOUT_US);
	sim_type_keys(&s, "ghbdtn ");
	if (strcmp(s.buf, "привет ") || s.layout != AS_LAYOUT_RU || !s.as.last_switch.valid) {
		fprintf(stderr, "FAIL: stale revert setup got '%s'\n", s.buf);
		exit(1);
	}
	s.layout = AS_LAYOUT_US;
	sim_f11(&s);
	if (strcmp(s.buf, "привет ") || s.layout != AS_LAYOUT_US || s.as.last_switch.valid) {
		fprintf(stderr, "FAIL: stale revert was not invalidated\n");
		exit(1);
	}
	autoswitch_free(&s.as);
}

int
main(void)
{
	test_detector_core();
	test_detector_punct_and_words();
	test_detector_guards_and_two_letter();
	test_sm_basic();
	test_sm_two_word();
	test_sm_revert_and_overflow();
	test_sim_smoke();
	test_rw_sentences_and_cli();
	test_rw_caps_and_overflow();
	test_rw_excl_growth();
	test_rw_f11_flows();
	test_rw_f11_midword_and_expiry();
	test_punctuation_and_excl();
	test_excl_two_word_bypass();
	test_excl_pair_blocks_reflip();
	test_runtime_safety();
	return 0;
}
