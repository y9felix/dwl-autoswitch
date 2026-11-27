enum {
	AS_LAYOUT_US = 0,
	AS_LAYOUT_RU = 1,
	AS_MAX_KEYS = 64
};

struct as_key {
	uint32_t keycode;
	uint8_t shifted;
	uint8_t is_space;
};

struct autoswitch_revert {
	int valid;
	uint32_t orig_layout;
	size_t replayed_count;
	struct as_key keys[AS_MAX_KEYS];
	size_t len;
};

struct autoswitch_state {
	struct as_key keys[AS_MAX_KEYS];
	size_t len;
	uint8_t word_count;
	uint32_t layout;
	int replaying;
	struct autoswitch_revert last_switch;
};

struct as_keymap_entry {
	uint16_t keycode;
	int8_t en;
	int8_t ru;
	char us_char;
};

static const struct as_keymap_entry as_keymap[] = {
	{ KEY_Q, 16, 9, 'q' },
	{ KEY_W, 22, 22, 'w' },
	{ KEY_E, 4, 19, 'e' },
	{ KEY_R, 17, 10, 'r' },
	{ KEY_T, 19, 5, 't' },
	{ KEY_Y, 24, 13, 'y' },
	{ KEY_U, 20, 3, 'u' },
	{ KEY_I, 8, 24, 'i' },
	{ KEY_O, 14, 25, 'o' },
	{ KEY_P, 15, 7, 'p' },
	{ KEY_LEFTBRACE, -1, 21, '[' },
	{ KEY_RIGHTBRACE, -1, 26, ']' },
	{ KEY_A, 0, 20, 'a' },
	{ KEY_S, 18, 27, 's' },
	{ KEY_D, 3, 2, 'd' },
	{ KEY_F, 5, 0, 'f' },
	{ KEY_G, 6, 15, 'g' },
	{ KEY_H, 7, 16, 'h' },
	{ KEY_J, 9, 14, 'j' },
	{ KEY_K, 10, 11, 'k' },
	{ KEY_L, 11, 4, 'l' },
	{ KEY_SEMICOLON, -1, 6, ';' },
	{ KEY_APOSTROPHE, -1, 29, '\'' },
	{ KEY_GRAVE, -1, 32, '`' },
	{ KEY_Z, 25, 31, 'z' },
	{ KEY_X, 23, 23, 'x' },
	{ KEY_C, 2, 17, 'c' },
	{ KEY_V, 21, 12, 'v' },
	{ KEY_B, 1, 8, 'b' },
	{ KEY_N, 13, 18, 'n' },
	{ KEY_M, 12, 28, 'm' },
	{ KEY_COMMA, -1, 1, ',' },
	{ KEY_DOT, -1, 30, '.' },
};

static const int8_t as_en_bigram[26][26] = {
	{ -4, 1, 2, 2, -2, 0, 1, -1, 1, -3, 1, 3, 2, 4, -3, 2, -4, 3, 3, 4, 1, 1, 1, -1, 2, -1 },
	{ 1, 0, -3, -3, 3, -3, -4, -3, 1, -1, -4, 2, -2, -3, 2, -3, -4, 1, 0, 0, 2, -3, -3, -4, 1, -4 },
	{ 2, -3, 1, -3, 3, -3, -4, 3, 2, -4, 2, 2, -3, -3, 3, -3, -4, 2, -1, 2, 2, -4, -3, -4, 0, -4 },
	{ 1, -2, -2, 0, 3, -2, -1, -2, 3, -2, -3, 0, -1, -1, 2, -2, -4, 1, 1, -1, 1, -1, -1, -4, 1, -4 },
	{ 3, -1, 2, 3, 2, 1, 0, -1, 1, -3, -1, 2, 2, 4, 0, 1, -1, 4, 3, 2, -1, 1, 1, 1, 1, -2 },
	{ 2, -3, -3, -3, 2, 1, -3, -3, 2, -4, -4, 1, -3, -3, 2, -3, -4, 2, -1, 1, 1, -3, -3, -4, -1, -4 },
	{ 1, -3, -3, -2, 2, -2, 0, 2, 1, -3, -4, 1, -2, 0, 2, -3, -4, 2, 0, 0, 1, -4, -2, -4, 0, -4 },
	{ 3, -3, -3, -3, 4, -2, -4, -3, 3, -4, -3, -1, -2, -2, 3, -3, -4, 1, -1, 1, 1, -4, -2, -4, 0, -4 },
	{ 1, 0, 2, 2, 2, 1, 1, -3, -4, -3, 1, 2, 2, 4, 2, 0, -2, 2, 4, 4, -2, 1, -3, 0, -4, 0 },
	{ 0, -4, -4, -4, 0, -4, -4, -4, -1, -4, -4, -4, -4, -4, 1, -4, -4, -4, -4, -4, 1, -4, -4, -4, -4, -4 },
	{ 0, -3, -3, -3, 2, -2, -3, -2, 2, -4, -4, 0, -2, 1, 0, -3, -4, -2, 0, -2, -1, -4, -2, -4, 0, -4 },
	{ 2, -1, -2, 1, 3, 0, -2, -3, 3, -4, 0, 3, -1, -2, 2, -1, -4, -2, 1, 1, 1, 0, -1, -4, 2, -4 },
	{ 2, 0, -3, -3, 3, -2, -3, -3, 2, -4, -4, -2, 0, -2, 2, 1, -4, -2, 0, -2, 1, -3, -3, -4, 1, -4 },
	{ 1, -2, 2, 3, 3, 0, 3, -2, 2, -2, 1, -1, -1, 0, 2, -2, -3, -1, 2, 3, 0, -1, -1, -3, 1, -3 },
	{ 0, 0, 1, 1, 0, 3, 0, -1, 0, -2, 1, 2, 2, 4, 1, 2, -4, 4, 2, 2, 3, 1, 2, 0, 0, -2 },
	{ 2, -3, -3, -3, 2, -2, -4, 1, 1, -4, -3, 2, -2, -3, 2, 1, -4, 2, 0, 1, 1, -4, -3, -4, 0, -4 },
	{ -4, -4, -4, -4, -4, -4, -4, -4, -4, -4, -4, -4, -4, -4, -4, -4, -4, -4, -4, -4, 2, -4, -4, -4, -4, -4 },
	{ 2, -1, 0, 1, 4, 0, 0, -2, 3, -3, 1, 0, 1, 1, 3, 0, -4, 1, 2, 2, 1, 0, -1, -4, 1, -4 },
	{ 2, -2, 1, -2, 3, -1, -2, 2, 2, -4, 0, 0, 0, -1, 2, 1, -2, -2, 2, 4, 2, -3, 0, -4, 0, -4 },
	{ 2, -2, 0, -2, 3, -1, -2, 4, 3, -4, -3, 1, -1, -2, 3, -2, -4, 2, 2, 1, 1, -3, 0, -4, 1, -2 },
	{ 0, 0, 1, 1, 1, 0, 1, -3, 0, -4, -1, 2, 1, 2, -2, 1, -4, 3, 3, 2, -4, -2, -3, -2, -1, -3 },
	{ 1, -4, -4, -4, 3, -4, -4, -4, 2, -4, -4, -4, -4, -4, 1, -4, -4, -4, -3, -4, -2, -4, -4, -4, -2, -4 },
	{ 2, -3, -3, -2, 2, -2, -3, 2, 2, -4, -2, 0, -2, 1, 2, -3, -4, 0, 0, -1, -3, -4, -3, -4, -2, -4 },
	{ 0, -4, 1, -4, 0, -3, -4, -2, 1, -4, -4, -3, -3, -4, 0, 1, -4, -4, -3, 1, 0, -3, -3, -3, 0, -4 },
	{ 0, -2, -1, -1, 1, -2, -2, -3, 0, -4, -3, 0, -1, -1, 2, 0, -4, -1, 1, 0, -2, -3, -1, -4, -4, -3 },
	{ 0, -4, -4, -4, 2, -4, -4, -4, 0, -4, -4, -3, -4, -4, 0, -4, -4, -4, -4, -4, -2, -4, -4, -4, -2, 0 }
};

static const int8_t as_ru_bigram[33][33] = {
	{ -3, 1, 2, 1, 2, 0, 1, 2, 0, 1, 2, 3, 2, 3, -3, 1, 3, 3, 3, -2, 0, 1, 1, 1, 1, 0, -4, -4, -4, -4, 1, 1, -4 },
	{ 2, -3, -2, -3, -2, 2, -3, -3, 2, -3, 0, 1, -2, 1, 2, -3, 2, 0, -1, 2, -4, -3, -3, -3, 0, -3, 0, 2, 0, -4, 0, 1, -4 },
	{ 3, -2, -1, 0, 1, 3, -2, 0, 3, -3, 1, 1, 0, 2, 3, 0, 2, 2, 1, 1, -3, -2, -2, -2, 0, -2, 0, 2, 0, -4, 0, 1, -4 },
	{ 2, -3, 0, -3, 1, 1, -3, -3, 1, -3, 0, 1, -2, 1, 3, -3, 2, -1, -1, 1, -4, -3, -3, -3, -2, -3, -4, -4, -4, -4, -2, -3, -4 },
	{ 3, -2, 1, -2, 0, 3, -2, -2, 2, -3, 1, 1, -1, 2, 3, -2, 2, 1, 0, 2, -4, -2, -2, -2, -3, -3, 0, 1, 0, -4, 0, 1, -4 },
	{ -2, 1, 2, 2, 2, 0, 1, 1, 0, 1, 2, 3, 2, 3, -2, 1, 3, 3, 3, -2, 0, 1, 1, 1, 1, 0, -4, -4, -4, -4, 0, 0, -4 },
	{ 2, -2, -2, -2, 1, 3, -3, -3, 2, -4, 0, -1, -2, 1, 0, -3, 0, -1, -1, 1, -4, -3, -3, -3, -4, -4, -4, -4, -4, -4, -4, -4, -4 },
	{ 3, -1, 1, 0, 1, 2, -2, -2, 2, -3, 1, 1, 0, 2, 2, -2, 1, 0, 0, 1, -4, -3, -3, -2, -3, -3, 0, 1, 0, -4, -2, 1, -4 },
	{ -2, 1, 2, 1, 2, 2, 0, 1, 1, 1, 2, 2, 2, 3, 0, 1, 2, 3, 3, 0, 0, 1, 1, 1, 1, 0, -4, -4, -4, -4, 1, 2, -4 },
	{ -3, -1, 0, -1, 0, -2, -2, -2, -2, -4, 1, 0, 0, 1, -2, -1, 0, 1, 1, -3, -4, -2, -2, -1, -2, -3, -4, -4, -4, -4, -3, -3, -4 },
	{ 3, -2, 1, -2, 0, 1, -3, -2, 2, -3, -1, 1, -1, 1, 4, -2, 2, 1, 1, 2, -4, -2, -2, -2, -2, -3, -4, -4, -4, -4, -2, -2, -4 },
	{ 3, -2, 0, -1, 0, 2, -1, -2, 3, -3, 1, 0, -1, 1, 3, -2, -1, 0, 0, 2, -4, -2, -2, -1, -2, -3, -4, 1, 2, -4, 1, 2, -4 },
	{ 3, -2, 0, -2, 0, 2, -3, -2, 2, -3, 0, 0, 0, 2, 3, 0, 0, 0, 0, 2, -4, -3, -2, -2, -2, -3, -4, 1, 0, -4, -2, 1, -4 },
	{ 3, -2, 0, -1, 1, 3, -2, -1, 3, -3, 1, 0, -2, 2, 3, -2, 0, 1, 1, 2, -4, -2, 0, 0, -2, -2, -4, 2, 1, -4, 0, 1, -4 },
	{ -2, 2, 3, 2, 3, 1, 1, 1, 1, 1, 2, 3, 3, 3, -2, 2, 3, 3, 3, 0, 0, 1, 0, 1, 1, 1, -4, -4, -4, -4, 1, 0, -4 },
	{ 3, -3, -2, -3, -2, 2, -3, -3, 2, -3, 0, 1, -2, 0, 4, 0, 3, 0, 0, 2, -4, -3, -3, -3, -3, -3, -4, 1, 0, -4, -2, 0, -4 },
	{ 3, -1, 1, 0, 1, 3, -1, 0, 3, -3, 1, 0, 1, 2, 3, 0, -1, 1, 1, 2, -4, -1, -1, -1, -1, -2, -4, 1, 1, -4, 0, 1, -4 },
	{ 2, -2, 2, -2, 0, 2, -2, -2, 2, -3, 2, 2, 1, 2, 2, 2, 1, 1, 3, 2, -4, 0, -1, 0, -2, -3, 0, 1, 1, -4, 0, 2, -4 },
	{ 3, -2, 2, -2, 0, 3, -2, -2, 2, -3, 1, 0, -1, 1, 3, -1, 2, 1, 1, 2, -4, -2, -2, -1, -2, -3, 0, 2, 2, -4, 0, 1, -4 },
	{ -2, 1, 1, 1, 2, 0, 1, 1, 0, 0, 1, 2, 1, 1, -3, 1, 2, 2, 2, -3, -2, 0, 0, 1, 1, 0, -4, -4, -4, -4, 2, 0, -4 },
	{ 1, -4, -4, -4, -4, 1, -4, -4, 2, -4, -3, 0, -3, -2, 2, -4, 1, -2, -1, 0, -2, -4, -4, -4, -4, -4, -4, -4, -4, -4, -4, -4, -4 },
	{ 2, -3, -1, -3, -2, 0, -3, -3, 1, -4, -2, 0, -2, 0, 3, -3, 1, -1, 0, 1, -4, -4, -3, -3, -3, -4, -4, -4, -4, -4, -4, -4, -4 },
	{ 2, -3, -2, -3, -2, 2, -3, -3, 2, -4, -2, -2, -3, -1, 0, -3, -2, -2, -2, 0, -4, -3, -4, -4, -4, -4, -4, 0, -4, -4, -4, -4, -4 },
	{ 2, -3, -2, -3, -2, 2, -3, -3, 2, -4, 1, 0, -2, 1, 0, -3, -2, -2, 2, 1, -4, -3, -3, -4, -3, -4, -4, -4, 0, -4, -4, -4, -4 },
	{ 2, -3, -2, -3, -2, 2, -3, -3, 2, -4, 1, 0, -2, 0, 0, -3, -2, -2, 0, 1, -4, -3, -3, -3, -4, -4, -4, -4, 0, -4, -4, -4, -4 },
	{ 2, -3, -3, -3, -3, 2, -4, -4, 2, -4, -3, -3, -3, -1, -3, -4, -3, -3, -3, 1, -4, -4, -4, -4, -4, -4, -4, -4, -4, -4, -4, -4, -4 },
	{ -4, -4, -4, -4, -4, 2, -4, -4, -4, -4, -4, -4, -4, -4, -4, -4, -4, -4, -4, -4, -4, -4, -4, -4, -4, -4, -4, -4, -4, -4, -4, 1, 1 },
	{ -3, 1, 2, 1, 1, -2, 0, 0, -3, 1, 1, 2, 2, 1, -3, 1, 1, 2, 2, -3, -3, 2, 0, 1, 1, 0, -4, -4, -4, -4, -3, -3, -4 },
	{ -3, 0, 1, -1, 0, 1, 0, -1, -1, -3, 1, -1, 1, 2, -1, -1, -1, 2, 1, -1, -3, -2, -1, 0, -1, -2, -4, -4, -4, -4, 1, 2, -4 },
	{ -4, -4, -4, -4, -4, -4, -4, -4, 0, -4, 1, 1, 1, 1, -4, 0, 1, 1, 2, -4, -4, -4, -4, -4, -4, -4, -4, -4, -4, -4, -4, -4, -4 },
	{ -3, 0, 0, -1, 1, -2, -2, -2, -2, -3, -1, 0, 0, 0, -3, -1, 0, 1, 2, -3, -3, -1, -1, -1, -1, 1, -4, -4, -4, -4, -3, -3, -4 },
	{ -3, 0, 1, 0, 1, -1, 0, 1, -2, 0, 0, 1, 1, 2, -3, 0, 1, 2, 2, -3, -3, 0, 0, 0, 0, 0, -4, -4, -4, -4, -2, -2, -4 },
	{ -3, 1, 1, 1, 1, -2, 1, 1, -2, 0, 1, 1, 1, 1, -3, 1, 1, 1, 2, -3, -3, 0, 0, 0, 0, 0, -4, -4, -4, -4, -2, -2, -4 }
};

static const struct as_keymap_entry *
as_lookup_key(uint32_t keycode)
{
	size_t i;

	for (i = 0; i < sizeof(as_keymap) / sizeof(as_keymap[0]); i++) {
		if (as_keymap[i].keycode == keycode)
			return &as_keymap[i];
	}
	return NULL;
}

static int
as_is_code_or_symbol_key(uint32_t keycode, uint8_t shifted, uint32_t layout)
{
	if (keycode >= KEY_1 && keycode <= KEY_EQUAL)
		return 1;
	if (keycode == KEY_BACKSLASH)
		return 1;
	if (layout == AS_LAYOUT_US) {
		if (keycode == KEY_SLASH)
			return 1;
		if (shifted && (keycode == KEY_LEFTBRACE ||
		    keycode == KEY_RIGHTBRACE || keycode == KEY_SEMICOLON ||
		    keycode == KEY_APOSTROPHE || keycode == KEY_COMMA ||
		    keycode == KEY_DOT || keycode == KEY_GRAVE))
			return 1;
	}
	return 0;
}

static int
as_is_us_punct_only(uint32_t keycode)
{
	return keycode == KEY_COMMA || keycode == KEY_DOT ||
	    keycode == KEY_APOSTROPHE || keycode == KEY_SEMICOLON ||
	    keycode == KEY_LEFTBRACE || keycode == KEY_RIGHTBRACE ||
	    keycode == KEY_GRAVE;
}

static int
as_ru_impossible_pair(int prev_ru, int cur_ru)
{
	if (cur_ru == 26 || cur_ru == 27 || cur_ru == 28) {
		if (prev_ru == 0 || prev_ru == 5 || prev_ru == 8 ||
		    prev_ru == 14 || prev_ru == 19 || prev_ru == 27 ||
		    prev_ru == 29 || prev_ru == 30 || prev_ru == 31 ||
		    prev_ru == 32)
			return 1;
	}
	if ((prev_ru == 24 || prev_ru == 25 || prev_ru == 6 || prev_ru == 23) &&
	    (cur_ru == 27 || cur_ru == 31 || cur_ru == 30))
		return 1;
	return 0;
}

static int
as_is_en_vowel(int en)
{
	return en == 0 || en == 4 || en == 8 || en == 14 || en == 20 || en == 24;
}

static int
as_is_ru_vowel(int ru)
{
	return ru == 0 || ru == 5 || ru == 8 || ru == 14 || ru == 19 ||
	    ru == 27 || ru == 29 || ru == 30 || ru == 31 || ru == 32;
}

static int
as_score_slice(const struct as_key *buf, size_t len, uint32_t active_layout,
    size_t *out_words, size_t *out_letters, int *out_en, int *out_ru,
    int *out_hard_en, int *out_hard_ru, int *out_has_vowel)
{
	size_t i;
	size_t word_count = 1;
	size_t letter_count = 0;
	size_t cur_word_len = 0;
	int en_score = 0;
	int ru_score = 0;
	int hard_en = 0;
	int hard_ru = 0;
	int has_vowel = 0;
	int prev_en = -1;
	int prev_ru = -1;
	const struct as_keymap_entry *ent;

	for (i = 0; i < len; i++) {
		if (buf[i].is_space) {
			word_count++;
			prev_en = -1;
			prev_ru = -1;
			cur_word_len = 0;
			continue;
		}
		if (active_layout == AS_LAYOUT_RU &&
		    buf[i].keycode == KEY_SLASH &&
		    (i + 1 == len || buf[i + 1].is_space)) {
			continue;
		}
		if (as_is_code_or_symbol_key(buf[i].keycode, buf[i].shifted,
		    active_layout))
			return 0;

		ent = as_lookup_key(buf[i].keycode);
		if (!ent)
			return 0;

		letter_count++;
		cur_word_len++;

		if (active_layout == AS_LAYOUT_US) {
			if (as_is_en_vowel(ent->en))
				has_vowel = 1;
			if (ent->keycode == KEY_LEFTBRACE ||
			    ent->keycode == KEY_RIGHTBRACE ||
			    ent->keycode == KEY_SEMICOLON) {
				hard_ru = 1;
			}
			if ((ent->keycode == KEY_COMMA ||
			    ent->keycode == KEY_DOT) &&
			    (cur_word_len == 1 ||
			    (i + 1 < len && !buf[i + 1].is_space))) {
				hard_ru = 1;
			}
			if (ent->keycode == KEY_APOSTROPHE &&
			    cur_word_len == 1)
				hard_ru = 1;
		} else {
			if (as_is_ru_vowel(ent->ru))
				has_vowel = 1;
			if (cur_word_len == 1 &&
			    (ent->ru == 26 || ent->ru == 27 || ent->ru == 28))
				hard_en = 1;
			if (prev_ru >= 0 && as_ru_impossible_pair(prev_ru, ent->ru))
				hard_en = 1;
		}

		if (prev_en >= 0 && ent->en >= 0)
			en_score += as_en_bigram[prev_en][ent->en];
		else if (prev_en >= 0 && as_is_us_punct_only(buf[i].keycode))
			en_score -= 3;

		if (prev_ru >= 0 && ent->ru >= 0)
			ru_score += as_ru_bigram[prev_ru][ent->ru];

		prev_en = ent->en;
		prev_ru = ent->ru;
	}

	*out_words = word_count;
	*out_letters = letter_count;
	*out_en = en_score;
	*out_ru = ru_score;
	*out_hard_en = hard_en;
	*out_hard_ru = hard_ru;
	*out_has_vowel = has_vowel;
	return letter_count > 0;
}

static int
autoswitch_should_flip(const struct as_key *buf, size_t len, uint32_t active_layout)
{
	size_t word_count;
	size_t letter_count;
	int en_score;
	int ru_score;
	int hard_en;
	int hard_ru;
	int has_vowel;

	if (len == 0)
		return 0;

	if (!as_score_slice(buf, len, active_layout, &word_count,
	    &letter_count, &en_score, &ru_score, &hard_en, &hard_ru,
	    &has_vowel))
		return 0;

	if (active_layout == AS_LAYOUT_US) {
		if (hard_ru && letter_count >= 2)
			return 1;
		if (word_count == 1 && letter_count <= 2)
			return 0;
		if (word_count == 1 && letter_count <= 5 && !has_vowel &&
		    (letter_count <= 4 || ru_score < 6))
			return 0;
		return (ru_score - en_score) >= (word_count >= 2 ? 4 : 5);
	}

	if (hard_en && letter_count >= 2)
		return 1;
	if (word_count == 1 && letter_count <= 2)
		return 0;
	return (en_score - ru_score) >= (word_count >= 2 ? 4 : 5);
}

static int
as_word_clearly_valid(const struct as_key *buf, size_t len, uint32_t active_layout)
{
	size_t word_count;
	size_t letter_count;
	int en_score;
	int ru_score;
	int hard_en;
	int hard_ru;
	int has_vowel;

	if (!as_score_slice(buf, len, active_layout, &word_count,
	    &letter_count, &en_score, &ru_score, &hard_en, &hard_ru,
	    &has_vowel))
		return 1;
	if (letter_count < 3)
		return 0;
	if (active_layout == AS_LAYOUT_US)
		return !hard_ru && (en_score - ru_score) >= 2;
	return !hard_en && (ru_score - en_score) >= 2;
}

static void
autoswitch_reset(struct autoswitch_state *as)
{
	as->len = 0;
	as->word_count = 0;
}

static void
autoswitch_clear_revert(struct autoswitch_state *as)
{
	as->last_switch.valid = 0;
	as->last_switch.len = 0;
	as->last_switch.replayed_count = 0;
}

static void
autoswitch_pop_backspace(struct autoswitch_state *as)
{
	autoswitch_clear_revert(as);
	if (as->len == 0 || as->keys[as->len - 1].is_space) {
		autoswitch_reset(as);
		return;
	}
	as->len--;
}

static void
autoswitch_shift_first_word(struct autoswitch_state *as)
{
	size_t i = 0;
	size_t rem;

	while (i < as->len && !as->keys[i].is_space)
		i++;
	if (i >= as->len) {
		autoswitch_reset(as);
		return;
	}
	i++;
	rem = as->len - i;
	if (rem > 0)
		memmove(as->keys, as->keys + i, rem * sizeof(as->keys[0]));
	as->len = rem;
	as->word_count = 1;
}

static void
autoswitch_push_char(struct autoswitch_state *as, uint32_t keycode, uint8_t shifted, uint32_t layout)
{
	autoswitch_clear_revert(as);
	if (as->len > 0 && as->layout != layout)
		autoswitch_reset(as);
	if (as->len >= AS_MAX_KEYS) {
		if (as->word_count >= 2)
			autoswitch_shift_first_word(as);
		else
			autoswitch_reset(as);
	}
	if (as->len == 0) {
		as->layout = layout;
		as->word_count = 1;
	}
	as->keys[as->len].keycode = keycode;
	as->keys[as->len].shifted = shifted;
	as->keys[as->len].is_space = 0;
	as->len++;
}

static int
autoswitch_on_boundary(struct autoswitch_state *as, uint32_t boundary_keycode, uint8_t shifted, uint32_t layout)
{
	size_t i;

	if (as->len == 0 || as->layout != layout) {
		autoswitch_reset(as);
		return 0;
	}

	if (autoswitch_should_flip(as->keys, as->len, layout)) {
		as->last_switch.valid = 1;
		as->last_switch.orig_layout = layout;
		as->last_switch.replayed_count = as->len + 1;
		as->last_switch.len = as->len + 1;
		for (i = 0; i < as->len; i++)
			as->last_switch.keys[i] = as->keys[i];
		as->last_switch.keys[as->len].keycode = boundary_keycode;
		as->last_switch.keys[as->len].shifted = shifted;
		as->last_switch.keys[as->len].is_space =
		    (boundary_keycode == KEY_SPACE);
		autoswitch_reset(as);
		return 1;
	}

	if (boundary_keycode == KEY_SPACE && as->len + 1 < AS_MAX_KEYS &&
	    !(as->word_count == 1 &&
	    as_word_clearly_valid(as->keys, as->len, layout))) {
		if (as->word_count >= 2)
			autoswitch_shift_first_word(as);
		as->keys[as->len].keycode = KEY_SPACE;
		as->keys[as->len].shifted = shifted;
		as->keys[as->len].is_space = 1;
		as->len++;
		as->word_count = 2;
	} else {
		autoswitch_reset(as);
	}
	return 0;
}
