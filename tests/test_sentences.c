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

static char en[1000][64];
static char ru[1000][64];

int
main(int argc, char **argv)
{
	const char *en_path = "/tmp/en_1000.txt";
	const char *ru_path = "/tmp/ru_1000.txt";
	int nen;
	int nru;
	struct autoswitch_state as;
	struct as_key kbuf[AS_MAX_KEYS];
	int s;
	int w;
	int total_words = 0;
	int wrong_words = 0;
	int en_total = 0;
	int ru_total = 0;
	int en_wrong = 0;
	int ru_wrong = 0;
	int switches = 0;
	int shown = 0;
	uint32_t layout;
	int prev_wrong;
	int prev_is_ru;
	char prev_word[64];
	int is_ru;
	const char *word;
	size_t len;
	size_t i;
	int flipped;
	uint32_t out_layout;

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

	srand(42);
	for (s = 0; s < 50; s++) {
		layout = AS_LAYOUT_US;
		prev_wrong = 0;
		prev_is_ru = 0;
		prev_word[0] = '\0';
		memset(&as, 0, sizeof(as));
		for (w = 0; w < 25; w++) {
			is_ru = rand() % 2;
			word = is_ru ? ru[rand() % nru] : en[rand() % nen];
			len = encode_word(word, is_ru, kbuf);
			if (!len)
				continue;
			total_words++;
			if (is_ru)
				ru_total++;
			else
				en_total++;

			for (i = 0; i < len; i++)
				autoswitch_push_char(&as, kbuf[i].keycode, 0, layout);
			flipped = autoswitch_on_boundary(&as, KEY_SPACE, 0, layout);
			if (flipped) {
				switches++;
				layout ^= 1;
				if (prev_wrong && as.last_switch.len > len + 1) {
					wrong_words--;
					if (prev_is_ru)
						ru_wrong--;
					else
						en_wrong--;
					if (prev_is_ru != is_ru) {
						wrong_words++;
						if (prev_is_ru)
							ru_wrong++;
						else
							en_wrong++;
					}
				}
			}
			out_layout = layout;
			if ((is_ru && out_layout != AS_LAYOUT_RU) ||
			    (!is_ru && out_layout != AS_LAYOUT_US)) {
				wrong_words++;
				if (is_ru)
					ru_wrong++;
				else
					en_wrong++;
				prev_wrong = 1;
				if (shown < 15) {
					printf("  miss: '%s' (true=%s, out=%s, prev='%s')\n",
					    word, is_ru ? "RU" : "EN",
					    out_layout == AS_LAYOUT_RU ? "RU" : "EN",
					    prev_word);
					shown++;
				}
			} else {
				prev_wrong = 0;
			}
			prev_is_ru = is_ru;
			strcpy(prev_word, word);
		}
	}

	printf("\nScrambled 50x25 sentences (%d words): %d wrong (%.1f%%)\n",
	    total_words, wrong_words, 100.0 * wrong_words / total_words);
	printf("  EN wrong: %d/%d (%.1f%%)\n", en_wrong, en_total, 100.0 * en_wrong / en_total);
	printf("  RU wrong: %d/%d (%.1f%%)\n", ru_wrong, ru_total, 100.0 * ru_wrong / ru_total);
	printf("  Total auto-switches: %d\n", switches);
	return 0;
}
