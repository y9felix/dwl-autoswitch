#define _GNU_SOURCE

#include <linux/input-event-codes.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "autoswitch.h"
#include "words_common.h"

uint32_t
en_char_to_kc(unsigned char c)
{
	static const uint32_t map[26] = {
		KEY_A, KEY_B, KEY_C, KEY_D, KEY_E, KEY_F, KEY_G, KEY_H, KEY_I,
		KEY_J, KEY_K, KEY_L, KEY_M, KEY_N, KEY_O, KEY_P, KEY_Q, KEY_R,
		KEY_S, KEY_T, KEY_U, KEY_V, KEY_W, KEY_X, KEY_Y, KEY_Z
	};

	if (c < 'a' || c > 'z')
		return 0;
	return map[c - 'a'];
}

uint32_t
ru_utf8_to_kc(const unsigned char *p, size_t *adv)
{
	static const uint32_t map[32] = {
		KEY_F, KEY_COMMA, KEY_D, KEY_U, KEY_L, KEY_T, KEY_SEMICOLON,
		KEY_P, KEY_B, KEY_Q, KEY_R, KEY_K, KEY_V, KEY_Y, KEY_J,
		KEY_G, KEY_H, KEY_C, KEY_N, KEY_E, KEY_A, KEY_LEFTBRACE,
		KEY_W, KEY_X, KEY_I, KEY_O, KEY_RIGHTBRACE, KEY_S, KEY_M,
		KEY_APOSTROPHE, KEY_DOT, KEY_Z
	};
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
	if (cp == 0x0451)
		return KEY_GRAVE;
	if (cp >= 0x0430 && cp <= 0x044F)
		return map[cp - 0x0430];
	return 0;
}

size_t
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
		out[n].upper = 0;
		n++;
	}
	return n;
}

int
load_words(const char *path, char words[1000][64])
{
	FILE *fp;
	char buf[128];
	int n = 0;
	size_t len;

	if (!(fp = fopen(path, "r")))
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
