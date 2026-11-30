#define _GNU_SOURCE

#include <linux/input-event-codes.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "autoswitch.h"
#include "words_common.h"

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
		keys[l1].upper = 0;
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
	const char *en_path = "tests/words/en_1000.txt";
	const char *ru_path = "tests/words/ru_1000.txt";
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
