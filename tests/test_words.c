#define _GNU_SOURCE

#include <linux/input-event-codes.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "autoswitch.h"

static uint32_t
en_char_to_kc(unsigned char c)
{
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
	case 'a': return KEY_A;
	case 's': return KEY_S;
	case 'd': return KEY_D;
	case 'f': return KEY_F;
	case 'g': return KEY_G;
	case 'h': return KEY_H;
	case 'j': return KEY_J;
	case 'k': return KEY_K;
	case 'l': return KEY_L;
	case 'z': return KEY_Z;
	case 'x': return KEY_X;
	case 'c': return KEY_C;
	case 'v': return KEY_V;
	case 'b': return KEY_B;
	case 'n': return KEY_N;
	case 'm': return KEY_M;
	default: return 0;
	}
}

static uint32_t
ru_utf8_to_kc(const unsigned char *p, size_t *adv)
{
	uint32_t cp;

	if (p[0] < 0x80) {
		*adv = 1;
		return 0;
	}
	if ((p[0] & 0xE0) == 0xC0 && p[1]) {
		cp = ((uint32_t)(p[0] & 0x1F) << 6) | (uint32_t)(p[1] & 0x3F);
		*adv = 2;
	} else {
		*adv = 1;
		return 0;
	}
	switch (cp) {
	case 0x0430: return KEY_F;
	case 0x0431: return KEY_COMMA;
	case 0x0432: return KEY_D;
	case 0x0433: return KEY_U;
	case 0x0434: return KEY_L;
	case 0x0435: return KEY_T;
	case 0x0451: return KEY_GRAVE;
	case 0x0436: return KEY_SEMICOLON;
	case 0x0437: return KEY_P;
	case 0x0438: return KEY_B;
	case 0x0439: return KEY_Q;
	case 0x043A: return KEY_R;
	case 0x043B: return KEY_K;
	case 0x043C: return KEY_V;
	case 0x043D: return KEY_Y;
	case 0x043E: return KEY_J;
	case 0x043F: return KEY_G;
	case 0x0440: return KEY_H;
	case 0x0441: return KEY_C;
	case 0x0442: return KEY_N;
	case 0x0443: return KEY_E;
	case 0x0444: return KEY_A;
	case 0x0445: return KEY_LEFTBRACE;
	case 0x0446: return KEY_W;
	case 0x0447: return KEY_X;
	case 0x0448: return KEY_I;
	case 0x0449: return KEY_O;
	case 0x044A: return KEY_RIGHTBRACE;
	case 0x044B: return KEY_S;
	case 0x044C: return KEY_M;
	case 0x044D: return KEY_APOSTROPHE;
	case 0x044E: return KEY_DOT;
	case 0x044F: return KEY_Z;
	default: return 0;
	}
}

static size_t
encode_word(const char *w, int is_ru, struct as_key *out)
{
	size_t i = 0;
	size_t n = 0;
	size_t adv;
	uint32_t kc;

	while (w[i] && n < AS_MAX_KEYS) {
		if (is_ru) {
			kc = ru_utf8_to_kc((const unsigned char *)w + i, &adv);
			i += adv;
		} else {
			kc = en_char_to_kc((unsigned char)w[i]);
			i++;
		}
		if (!kc)
			return 0;
		out[n].keycode = kc;
		out[n].shifted = 0;
		out[n].is_space = 0;
		n++;
	}
	return n;
}

static int
load_words(const char *path, char words[1000][64])
{
	FILE *fp;
	char buf[128];
	int n = 0;
	size_t len;

	fp = fopen(path, "r");
	if (!fp)
		return 0;
	while (n < 1000 && fgets(buf, sizeof(buf), fp)) {
		len = strlen(buf);
		while (len > 0 && (buf[len - 1] == '\n' || buf[len - 1] == '\r'))
			buf[--len] = '\0';
		if (len > 0 && len < 63) {
			strcpy(words[n], buf);
			n++;
		}
	}
	fclose(fp);
	return n;
}

static void
run_single(const char *label, char words[1000][64], int n, int is_ru,
    uint32_t layout, int expected)
{
	struct as_key keys[AS_MAX_KEYS];
	int i;
	int total = 0;
	int fails = 0;
	int fails_ge3 = 0;
	int total_ge3 = 0;
	int shown = 0;
	size_t len;
	int got;

	printf("=== %s ===\n", label);
	for (i = 0; i < n; i++) {
		len = encode_word(words[i], is_ru, keys);
		if (!len)
			continue;
		total++;
		if (len >= 3)
			total_ge3++;
		got = autoswitch_should_flip(keys, len, layout);
		if (got != expected) {
			fails++;
			if (len >= 3)
				fails_ge3++;
			if (shown < 10) {
				printf("  fail: %s (len=%zu)\n", words[i], len);
				shown++;
			}
		}
	}
	printf("Total: %d/%d failed (%.1f%%); len>=3: %d/%d failed (%.1f%%)\n\n",
	    fails, total, total ? 100.0 * fails / total : 0.0,
	    fails_ge3, total_ge3, total_ge3 ? 100.0 * fails_ge3 / total_ge3 : 0.0);
}

static void
run_pairs(const char *label, char words[1000][64], int n, int is_ru,
    uint32_t layout, int expected)
{
	struct as_key keys[AS_MAX_KEYS];
	int i;
	int total = 0;
	int fails = 0;
	int shown = 0;
	size_t l1;
	size_t l2;
	int got;

	printf("=== %s (2-word pairs) ===\n", label);
	for (i = 0; i + 1 < n; i += 2) {
		l1 = encode_word(words[i], is_ru, keys);
		if (!l1 || l1 + 2 >= AS_MAX_KEYS)
			continue;
		keys[l1].keycode = KEY_SPACE;
		keys[l1].shifted = 0;
		keys[l1].is_space = 1;
		l2 = encode_word(words[i + 1], is_ru, keys + l1 + 1);
		if (!l2)
			continue;
		total++;
		got = autoswitch_should_flip(keys, l1 + 1 + l2, layout);
		if (got != expected) {
			fails++;
			if (shown < 10) {
				printf("  fail: %s %s\n", words[i], words[i + 1]);
				shown++;
			}
		}
	}
	printf("Total: %d/%d failed (%.1f%%)\n\n",
	    fails, total, total ? 100.0 * fails / total : 0.0);
}

static char en[1000][64];
static char ru[1000][64];

int
main(int argc, char **argv)
{
	const char *en_path = "/tmp/en_1000.txt";
	const char *ru_path = "/tmp/ru_1000.txt";
	int nen;
	int nru;

	if (argc >= 3) {
		en_path = argv[1];
		ru_path = argv[2];
	}
	nen = load_words(en_path, en);
	nru = load_words(ru_path, ru);
	if (!nen || !nru) {
		fprintf(stderr, "usage: %s <en_words.txt> <ru_words.txt>\n", argv[0]);
		return 1;
	}

	run_single("EN in US (FP)", en, nen, 0, AS_LAYOUT_US, 0);
	run_single("RU in RU (FP)", ru, nru, 1, AS_LAYOUT_RU, 0);
	run_single("RU in US (FN)", ru, nru, 1, AS_LAYOUT_US, 1);
	run_single("EN in RU (FN)", en, nen, 0, AS_LAYOUT_RU, 1);

	run_pairs("EN in US (FP)", en, nen, 0, AS_LAYOUT_US, 0);
	run_pairs("RU in RU (FP)", ru, nru, 1, AS_LAYOUT_RU, 0);
	run_pairs("RU in US (FN)", ru, nru, 1, AS_LAYOUT_US, 1);
	run_pairs("EN in RU (FN)", en, nen, 0, AS_LAYOUT_RU, 1);
	return 0;
}
