#define _GNU_SOURCE

#include <linux/input-event-codes.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "autoswitch.h"
#include "words_common.h"

static uint32_t
en_key_from_ascii(unsigned char c, uint8_t *shifted)
{
	*shifted = 0;
	if (c >= 'A' && c <= 'Z') {
		*shifted = 1;
		c = (unsigned char)(c - 'A' + 'a');
	}
	if (c >= 'a' && c <= 'z')
		return en_char_to_kc(c);
	switch (c) {
	case '0': return KEY_0;
	case '1': return KEY_1;
	case '2': return KEY_2;
	case '3': return KEY_3;
	case '4': return KEY_4;
	case '5': return KEY_5;
	case '6': return KEY_6;
	case '7': return KEY_7;
	case '8': return KEY_8;
	case '9': return KEY_9;
	case '-': return KEY_MINUS;
	case '_':
		*shifted = 1;
		return KEY_MINUS;
	case '=': return KEY_EQUAL;
	case '.': return KEY_DOT;
	case ',': return KEY_COMMA;
	case '?':
		*shifted = 1;
		return KEY_SLASH;
	case '!':
		*shifted = 1;
		return KEY_1;
	case '\'': return KEY_APOSTROPHE;
	case '"':
		*shifted = 1;
		return KEY_APOSTROPHE;
	case ':':
		*shifted = 1;
		return KEY_SEMICOLON;
	case ';': return KEY_SEMICOLON;
	case '(':
		*shifted = 1;
		return KEY_9;
	case ')':
		*shifted = 1;
		return KEY_0;
	case '/': return KEY_SLASH;
	case ' ': return KEY_SPACE;
	default: return 0;
	}
}

static uint32_t
ru_key_from_utf8(const unsigned char *p, size_t *adv, uint8_t *shifted)
{
	unsigned char lo[2];
	uint32_t cp;

	*shifted = 0;
	if (p[0] < 0x80) {
		*adv = 1;
		switch (p[0]) {
		case ' ': return KEY_SPACE;
		case '.': return KEY_SLASH;
		case ',':
			*shifted = 1;
			return KEY_SLASH;
		case '?':
			*shifted = 1;
			return KEY_7;
		case '!':
			*shifted = 1;
			return KEY_1;
		case '-': return KEY_MINUS;
		case '"':
			*shifted = 1;
			return KEY_2;
		case ':':
			*shifted = 1;
			return KEY_6;
		case ';':
			*shifted = 1;
			return KEY_4;
		case '(':
			*shifted = 1;
			return KEY_9;
		case ')':
			*shifted = 1;
			return KEY_0;
		default: return 0;
		}
	}
	if ((p[0] & 0xE0) == 0xC0 && p[1]) {
		cp = ((uint32_t)(p[0] & 0x1F) << 6) | (uint32_t)(p[1] & 0x3F);
		*adv = 2;
	} else {
		*adv = 1;
		return 0;
	}
	if (cp >= 0x0410 && cp <= 0x042F) {
		*shifted = 1;
		cp += 0x20;
		lo[0] = (unsigned char)(0xC0 | (cp >> 6));
		lo[1] = (unsigned char)(0x80 | (cp & 0x3F));
		return ru_utf8_to_kc(lo, adv);
	}
	if (cp == 0x0401) {
		*shifted = 1;
		return KEY_GRAVE;
	}
	return ru_utf8_to_kc(p, adv);
}

static size_t
encode_slang(const char *w, int is_ru, struct as_key *out)
{
	size_t i = 0;
	size_t n = 0;
	size_t adv;
	uint8_t sh;
	uint32_t kc;

	while (w[i] && n < AS_MAX_KEYS) {
		if (is_ru) {
			kc = ru_key_from_utf8((const unsigned char *)w + i, &adv,
			    &sh);
			i += adv;
		} else {
			kc = en_key_from_ascii((unsigned char)w[i], &sh);
			i++;
		}
		if (!kc)
			return 0;
		out[n].keycode = kc;
		out[n].shifted = sh;
		out[n].upper = sh;
		out[n].is_space = 0;
		n++;
	}
	return n;
}

static void
bench_zipf(const char *path, int is_ru)
{
	FILE *fp;
	char buf[128];
	char word[64];
	double wt;
	double tot_w = 0.0;
	double fp_w = 0.0;
	double fn_w = 0.0;
	int tot_n = 0;
	int fp_n = 0;
	int fn_n = 0;
	struct as_key keys[AS_MAX_KEYS];
	size_t len;
	uint32_t same_l = is_ru ? AS_LAYOUT_RU : AS_LAYOUT_US;
	uint32_t opp_l = is_ru ? AS_LAYOUT_US : AS_LAYOUT_RU;

	fp = fopen(path, "r");
	if (!fp) {
		fprintf(stderr, "cannot open %s\n", path);
		return;
	}
	while (fgets(buf, sizeof(buf), fp)) {
		if (sscanf(buf, "%63s %lf", word, &wt) != 2)
			continue;
		len = encode_word(word, is_ru, keys);
		if (!len)
			continue;
		tot_n++;
		tot_w += wt;
		if (autoswitch_should_flip(keys, len, same_l)) {
			fp_n++;
			fp_w += wt;
		}
		if (!autoswitch_should_flip(keys, len, opp_l)) {
			fn_n++;
			fn_w += wt;
		}
	}
	fclose(fp);
	printf("  %s (n=%d): FP=%.2f%% (%d/%d) [Zipf %.2f%%], "
	    "FN=%.2f%% (%d/%d) [Zipf %.2f%%]\n",
	    is_ru ? "RU" : "EN", tot_n,
	    100.0 * fp_n / tot_n, fp_n, tot_n, 100.0 * fp_w / tot_w,
	    100.0 * fn_n / tot_n, fn_n, tot_n, 100.0 * fn_w / tot_w);
}

static void
bench_sentences(const char *path, int is_ru)
{
	FILE *fp;
	char line[256];
	int total = 0;
	int right_fp = 0;
	int w1 = 0;
	int w2 = 0;
	int w3p = 0;
	int unrec = 0;
	size_t i;
	size_t adv;
	uint32_t kc;
	uint8_t sh;
	uint32_t true_l = is_ru ? AS_LAYOUT_RU : AS_LAYOUT_US;
	uint32_t wrong_l = is_ru ? AS_LAYOUT_US : AS_LAYOUT_RU;
	struct autoswitch_state as;
	size_t llen;
	int word_idx;
	int flipped;
	int pass;
	uint32_t cur_l;

	fp = fopen(path, "r");
	if (!fp) {
		fprintf(stderr, "cannot open %s\n", path);
		return;
	}
	while (fgets(line, sizeof(line), fp)) {
		llen = strlen(line);
		while (llen > 0 && (line[llen - 1] == '\n' ||
		    line[llen - 1] == '\r'))
			line[--llen] = '\0';
		if (!llen)
			continue;
		total++;
		for (pass = 0; pass < 2; pass++) {
			memset(&as, 0, sizeof(as));
			cur_l = !pass ? true_l : wrong_l;
			word_idx = 0;
			flipped = 0;
			i = 0;
			while (i < llen) {
				if (is_ru) {
					kc = ru_key_from_utf8(
					    (const unsigned char *)line + i,
					    &adv, &sh);
					i += adv;
				} else {
					kc = en_key_from_ascii(
					    (unsigned char)line[i], &sh);
					i++;
				}
				if (!kc)
					continue;
				if (kc == KEY_SPACE) {
					word_idx++;
					if (autoswitch_on_boundary(&as, kc,
					    sh, cur_l)) {
						cur_l ^= 1;
						flipped = 1;
						break;
					}
				} else {
					autoswitch_push_char(&as, kc, sh, sh,
					    cur_l);
				}
			}
			if (!flipped) {
				word_idx++;
				if (autoswitch_on_boundary(&as, KEY_ENTER, 0,
				    cur_l)) {
					cur_l ^= 1;
					flipped = 1;
				}
			}
			if (!pass) {
				if (flipped)
					right_fp++;
			} else {
				if (!flipped)
					unrec++;
				else if (word_idx == 1)
					w1++;
				else if (word_idx == 2)
					w2++;
				else
					w3p++;
			}
		}
	}
	fclose(fp);
	printf("  %s sentences (%d): right-layout FP=%d/%d (%.1f%%); "
	    "wrong-start recovery: w1=%d%%, w2=%d%%, w3+=%d%%, unrec=%d%%\n",
	    is_ru ? "RU" : "EN", total, right_fp, total,
	    100.0 * right_fp / total,
	    (int)(100.0 * w1 / total + 0.5),
	    (int)(100.0 * w2 / total + 0.5),
	    (int)(100.0 * w3p / total + 0.5),
	    (int)(100.0 * unrec / total + 0.5));
}

static void
bench_slang(const char *path)
{
	FILE *fp;
	char line[128];
	char tag[4];
	char tok[64];
	struct as_key keys[AS_MAX_KEYS];
	size_t len;
	int is_ru;
	int tot = 0;
	int fp_cnt = 0;

	fp = fopen(path, "r");
	if (!fp) {
		fprintf(stderr, "cannot open %s\n", path);
		return;
	}
	while (fgets(line, sizeof(line), fp)) {
		if (sscanf(line, "%3s %63s", tag, tok) != 2)
			continue;
		is_ru = (tag[0] == 'R');
		len = encode_slang(tok, is_ru, keys);
		if (!len)
			continue;
		tot++;
		if (autoswitch_should_flip(keys, len,
		    is_ru ? AS_LAYOUT_RU : AS_LAYOUT_US)) {
			fp_cnt++;
			printf("    slang FP: '%s' (%s)\n", tok,
			    is_ru ? "RU" : "EN");
		}
	}
	fclose(fp);
	printf("  Slang & CLI (%d tokens): FP=%d/%d (%.1f%%)\n",
	    tot, fp_cnt, tot, 100.0 * fp_cnt / tot);
}

int
main(void)
{
	printf("=== Zipf Top-2000 Frequency Benchmark ===\n");
	bench_zipf("tests/words/en_zipf_2000.txt", 0);
	bench_zipf("tests/words/ru_zipf_2000.txt", 1);
	printf("\n=== Tatoeba Real Sentences ===\n");
	bench_sentences("tests/words/en_sents_100.txt", 0);
	bench_sentences("tests/words/ru_sents_100.txt", 1);
	printf("\n=== Dev/Chat Slang & CLI ===\n");
	bench_slang("tests/words/slang_dev.txt");
	return 0;
}
