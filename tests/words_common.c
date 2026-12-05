#define _GNU_SOURCE

#include <linux/input-event-codes.h>
#include <stddef.h>
#include <stdint.h>
#include <stdlib.h>
#include <string.h>

#include "autoswitch.h"
#include "words_common.h"

uint32_t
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
	default:
		return 0;
	}
}

uint32_t
ru_utf8_to_kc(const unsigned char *p, size_t *adv)
{
	static const uint32_t map[32] = {
		KEY_F, KEY_COMMA, KEY_D, KEY_U, KEY_L, KEY_T, KEY_SEMICOLON, KEY_P,
		KEY_B, KEY_Q, KEY_R, KEY_K, KEY_V, KEY_Y, KEY_J, KEY_G,
		KEY_H, KEY_C, KEY_N, KEY_E, KEY_A, KEY_LEFTBRACE, KEY_W, KEY_X,
		KEY_I, KEY_O, KEY_RIGHTBRACE, KEY_S, KEY_M, KEY_APOSTROPHE, KEY_DOT, KEY_Z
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
	if (cp >= 0x0430 && cp <= 0x044F)
		return map[cp - 0x0430];
	if (cp == 0x0451)
		return KEY_GRAVE;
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
		out[n].is_space = 0;
		n++;
	}
	return n;
}
