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
};

static const struct as_keymap_entry as_keymap[] = {
	{ KEY_Q, 16, 9 },
	{ KEY_W, 22, 22 },
	{ KEY_E, 4, 19 },
	{ KEY_R, 17, 10 },
	{ KEY_T, 19, 5 },
	{ KEY_Y, 24, 13 },
	{ KEY_U, 20, 3 },
	{ KEY_I, 8, 24 },
	{ KEY_O, 14, 25 },
	{ KEY_P, 15, 7 },
	{ KEY_LEFTBRACE, -1, 21 },
	{ KEY_RIGHTBRACE, -1, 26 },
	{ KEY_A, 0, 20 },
	{ KEY_S, 18, 27 },
	{ KEY_D, 3, 2 },
	{ KEY_F, 5, 0 },
	{ KEY_G, 6, 15 },
	{ KEY_H, 7, 16 },
	{ KEY_J, 9, 14 },
	{ KEY_K, 10, 11 },
	{ KEY_L, 11, 4 },
	{ KEY_SEMICOLON, -1, 6 },
	{ KEY_APOSTROPHE, -1, 29 },
	{ KEY_GRAVE, -1, 32 },
	{ KEY_Z, 25, 31 },
	{ KEY_X, 23, 23 },
	{ KEY_C, 2, 17 },
	{ KEY_V, 21, 12 },
	{ KEY_B, 1, 8 },
	{ KEY_N, 13, 18 },
	{ KEY_M, 12, 28 },
	{ KEY_COMMA, -1, 1 },
	{ KEY_DOT, -1, 30 },
};

static const int8_t as_en_bigram[26][26] = {
	{ -4, 1, 3, 2, -4, -1, 1, -3, 2, -5, -1, 4, 2, 4, -4, 1, -4, 4, 3, 4, 0, 0, -2, -3, 1, -3 },
	{ 1, -3, -4, -5, 1, -6, -6, -5, 1, -4, -6, 1, -4, -5, 1, -5, -6, 1, -1, -4, 0, -5, -5, -6, -3, -6 },
	{ 3, -5, -1, -4, 3, -5, -5, 3, 2, -6, 1, 1, -5, -5, 4, -5, -5, 1, -1, 3, 1, -5, -6, -6, -2, -5 },
	{ 1, -4, -4, -2, 4, -5, -2, -5, 3, -4, -6, -2, -3, -4, 1, -5, -6, 0, 1, -4, 0, -2, -4, -6, -2, -6 },
	{ 3, -1, 3, 4, 2, 0, 0, -3, -1, -5, -3, 3, 2, 5, -1, 1, -2, 5, 5, 2, -2, 1, 0, 1, -1, -5 },
	{ 0, -6, -5, -5, 1, 0, -5, -6, 2, -6, -6, -1, -6, -6, 1, -6, -6, 0, -4, -2, -1, -6, -5, -6, -4, -6 },
	{ 1, -5, -5, -5, 2, -5, -2, 0, 0, -6, -6, -2, -4, -1, -1, -5, -6, 1, -1, -3, 0, -6, -6, -6, -2, -6 },
	{ 2, -5, -5, -4, 3, -6, -6, -6, 2, -6, -6, -3, -4, -3, 2, -5, -5, -1, -3, 0, -1, -6, -5, -6, -2, -5 },
	{ 2, 0, 3, 1, 2, 0, 1, -6, -4, -4, -2, 2, 1, 6, 4, 1, -4, 1, 3, 3, -3, 2, -6, -2, -6, -1 },
	{ -2, -6, -5, -6, -1, -6, -6, -6, -4, -6, -6, -6, -6, -6, -1, -5, -6, -6, -6, -6, -1, -6, -6, -6, -6, -6 },
	{ -2, -4, -6, -5, 1, -5, -5, -5, 0, -5, -6, -4, -5, -3, -3, -5, -6, -5, 0, -5, -4, -6, -6, -6, -4, -6 },
	{ 3, -3, -3, 0, 4, -3, -4, -6, 3, -6, -3, 3, -3, -4, 2, -3, -6, -5, 0, 0, 0, -2, -5, -6, 2, -6 },
	{ 3, 0, -4, -5, 3, -5, -5, -5, 2, -6, -6, -4, 0, -4, 2, 2, -6, -5, -1, -5, -1, -6, -5, -6, -2, -6 },
	{ 2, -4, 2, 3, 3, -1, 4, -4, 2, -4, -1, -2, -3, 0, 1, -5, -5, -4, 3, 4, -1, -1, -4, -6, -1, -5 },
	{ -1, -1, 1, 1, -3, -1, 0, -4, -1, -4, -1, 2, 2, 5, 1, 1, -6, 4, 1, 2, 2, 0, 1, -3, -2, -4 },
	{ 2, -5, -4, -4, 3, -5, -4, 0, 1, -6, -5, 1, -3, -5, 2, 0, -6, 3, -1, 0, 0, -6, -6, -6, -3, -6 },
	{ -6, -6, -6, -6, -6, -6, -6, -6, -6, -6, -6, -5, -6, -6, -6, -6, -6, -6, -6, -5, 0, -6, -6, -6, -6, -6 },
	{ 4, -2, 0, 1, 5, -2, 0, -4, 4, -6, -1, -1, 1, 0, 3, -2, -6, 1, 3, 2, 0, -1, -3, -6, 1, -6 },
	{ 1, -3, 1, -4, 3, -3, -4, 2, 3, -6, -2, -1, -2, -3, 2, 1, -5, -4, 2, 4, 2, -5, -2, -6, -2, -6 },
	{ 3, -4, -2, -4, 5, -4, -5, 2, 5, -6, -5, 0, -2, -3, 3, -4, -6, 3, 2, 1, 1, -5, -3, -6, 1, -6 },
	{ 0, 0, 0, -1, 0, -3, 0, -6, 0, -5, -4, 1, 1, 2, -4, 0, -5, 3, 2, 2, -6, -5, -5, -5, -4, -4 },
	{ 1, -5, -5, -5, 3, -6, -5, -6, 2, -6, -6, -6, -6, -6, -1, -5, -6, -6, -5, -6, -5, -6, -6, -6, -5, -6 },
	{ 1, -5, -5, -5, 1, -5, -6, -2, 1, -6, -6, -4, -5, -2, 0, -5, -6, -3, -2, -4, -6, -6, -5, -6, -5, -6 },
	{ -3, -6, -2, -6, -2, -6, -6, -4, -2, -6, -6, -6, -5, -6, -6, -1, -6, -6, -6, -2, -4, -6, -6, -6, -5, -6 },
	{ -3, -4, -3, -4, -1, -6, -5, -6, -2, -6, -6, -3, -2, -3, -2, -3, -6, -4, -1, -4, -5, -6, -4, -6, -6, -5 },
	{ -2, -6, -6, -5, -1, -6, -6, -6, -3, -6, -6, -5, -6, -6, -3, -6, -6, -6, -6, -6, -5, -6, -6, -6, -5, -4 }
};

static const int8_t as_ru_bigram[33][33] = {
	{ -6, 1, 3, 1, 3, -3, 1, 3, -1, 0, 2, 4, 2, 4, -4, 1, 3, 3, 6, -2, -1, -1, 1, 1, 0, -1, -6, -6, -6, -5, -4, -1, -5 },
	{ 1, -6, -4, -6, -5, 2, -6, -5, 1, -6, -3, 1, -4, -1, 2, -6, 2, -2, -6, 0, -6, -4, -6, -6, -5, -2, -2, 0, -5, -6, -4, -3, -5 },
	{ 5, -6, -3, -4, -2, 4, -6, -1, 3, -6, 0, 2, -3, 2, 5, -2, 0, 1, -1, -2, -6, -4, -5, -5, -4, -5, -5, 3, -3, -6, -6, -1, -6 },
	{ 2, -6, -5, -6, -3, 0, -6, -6, 1, -6, -3, 0, -5, -1, 3, -6, 2, -5, -6, -1, -6, -6, -6, -5, -6, -6, -6, -6, -6, -6, -6, -6, -6 },
	{ 3, -4, 0, -4, -3, 3, -2, -5, 3, -6, -1, -1, -3, 2, 3, -2, 1, 0, -3, 1, -6, -4, -3, -3, -4, -6, -4, -1, -1, -5, -5, -3, -5 },
	{ -2, 0, 2, 1, 3, -1, 1, 1, -3, 1, 2, 4, 2, 5, -1, 1, 5, 4, 4, -3, -3, -1, 0, 1, 0, -1, -6, -6, -6, -6, -6, -2, -5 },
	{ 2, -5, -6, -6, 1, 2, -6, -6, 2, -6, -2, -5, -6, 1, -3, -6, -5, -5, -6, -2, -6, -6, -6, -5, -6, -6, -6, -6, -4, -6, -6, -6, -6 },
	{ 4, -1, 1, -2, 1, -1, -4, -5, 1, -6, -2, -1, 0, 1, 1, -6, 0, -5, -3, -1, -6, -6, -6, -5, -6, -6, -5, -1, -4, -6, -6, -3, -6 },
	{ 0, -1, 3, 0, 1, 4, -1, 3, -5, 4, 3, 1, 2, 4, 1, -1, 2, 3, 6, -4, -2, -1, 1, 2, -2, -2, -6, -6, -6, -6, -5, 3, -6 },
	{ -6, -6, -6, -6, -4, -6, -6, -6, -6, -6, -2, -4, -5, -1, -4, -5, -6, 0, -1, -6, -5, -6, -5, -4, -3, -6, -6, -6, -6, -6, -6, -6, -6 },
	{ 5, -6, -2, -6, -6, -3, -5, -4, 4, -6, -4, 1, -6, -1, 4, -5, 2, 0, 1, 1, -6, -6, -2, -6, -6, -6, -6, -6, -6, -6, -6, -6, -6 },
	{ 3, -5, -6, -2, -4, 4, -2, -5, 4, -6, 0, -1, -5, -1, 3, -5, -6, -5, -3, 1, -5, -6, -6, -3, -5, -6, -6, 0, 4, -6, 0, 2, -6 },
	{ 3, -4, -4, -4, -6, 3, -6, -6, 2, -6, -3, -2, -2, 0, 3, -1, -5, -3, -6, 0, -5, -6, -6, -5, -6, -6, -6, 0, -3, -5, -6, -2, -6 },
	{ 5, -6, -3, -2, 0, 4, -5, -4, 5, -6, 0, -5, -6, 3, 5, -6, -4, 1, 2, 2, -3, -6, -1, -2, -6, -5, -6, 5, 0, -6, -4, 1, -5 },
	{ -4, 4, 5, 2, 4, 0, 2, 2, 0, 2, 3, 4, 3, 4, -1, 2, 4, 5, 4, -4, -1, 0, -1, 2, -1, -2, -6, -6, -6, -4, -4, 0, -5 },
	{ 2, -6, -6, -6, -6, 3, -6, -6, 2, -6, -2, 1, -6, -2, 5, -3, 5, -3, -3, 1, -6, -6, -5, -6, -6, -6, -6, -2, -3, -6, -6, -3, -6 },
	{ 6, -3, -1, -1, -1, 5, 0, -4, 4, -6, 0, -3, 0, 1, 5, -2, -3, 0, 1, 2, -4, -2, -4, -4, -2, -5, -6, 1, 0, -5, -3, 1, -5 },
	{ 1, -2, 1, -6, -3, 2, -4, -6, 2, -6, 4, 2, 0, 1, 3, 3, -1, 1, 6, 1, -4, -2, -4, -1, -3, -6, -4, -1, -1, -5, -4, 5, -5 },
	{ 4, -3, 3, -6, -2, 4, -6, -5, 4, -6, 1, -2, -3, 2, 4, -3, 4, 0, -4, 1, -5, -5, -6, -2, -6, -5, -5, 0, 6, -6, -4, -1, -6 },
	{ -2, 0, -1, 0, 2, -4, 1, -1, -5, -4, 0, 0, 1, 0, -6, 1, 1, 2, 2, -5, -5, -1, -5, 1, 0, -1, -6, -6, -6, -6, -2, -5, -6 },
	{ -2, -6, -6, -6, -6, -1, -6, -6, 0, -6, -6, -4, -6, -6, 0, -6, -2, -5, -4, -2, -4, -6, -6, -6, -6, -6, -6, -6, -6, -6, -6, -6, -6 },
	{ 0, -6, -2, -5, -6, -5, -6, -6, -1, -6, -6, -4, -4, -2, 2, -6, -1, -5, -5, -3, -6, -6, -6, -6, -6, -6, -6, -6, -6, -6, -6, -6, -6 },
	{ 0, -6, -3, -6, -6, 0, -6, -6, 2, -6, -4, -6, -6, -6, -4, -6, -6, -5, -6, -5, -6, -6, -6, -6, -6, -6, -6, -5, -6, -6, -6, -6, -6 },
	{ 2, -6, -6, -6, -6, 3, -6, -6, 2, -6, -1, -5, -6, 1, -3, -6, -4, -6, -2, -1, -6, -6, -6, -6, -4, -6, -6, -6, -1, -6, -6, -6, -4 },
	{ 1, -6, -4, -6, -6, 1, -6, -6, 1, -6, 0, -3, -6, -1, -2, -5, -5, -6, -2, -3, -6, -6, -6, -6, -6, -6, -6, -6, -4, -6, -5, -6, -5 },
	{ 0, -6, -6, -6, -6, 1, -6, -6, 0, -6, -6, -6, -6, -3, -6, -6, -5, -6, -6, -4, -6, -6, -6, -6, -6, -6, -6, -6, -5, -6, -6, -6, -5 },
	{ -6, -6, -6, -6, -6, -2, -6, -6, -6, -6, -6, -6, -6, -6, -6, -6, -6, -6, -6, -6, -6, -6, -6, -6, -6, -6, -6, -6, -6, -6, -6, -3, -6 },
	{ -6, -2, 2, -3, -2, -4, -4, -4, -5, 6, -2, -1, -4, -2, -6, -2, -1, 0, 1, -6, -6, -3, -6, -2, -1, -6, -6, -6, -6, -6, -6, -4, -6 },
	{ -6, -3, -5, -4, -5, -1, -6, -3, -5, -6, -1, -6, -3, 3, -5, -6, -6, 5, -3, -6, -5, -6, -5, -4, -2, -5, -6, -6, -6, -6, -4, -2, -6 },
	{ -6, -6, -5, -6, -5, -6, -6, -6, -6, -5, -1, -3, -4, -3, -6, -5, -3, -4, -2, -6, -4, -5, -6, -6, -6, -6, -6, -6, -6, -6, -6, -6, -6 },
	{ -6, -2, -6, -5, -2, -6, -4, -4, -6, -6, -4, -4, -4, -4, -6, -6, -3, -4, -3, -6, -6, -6, -4, -2, -5, -2, -6, -6, -6, -6, -6, -6, -6 },
	{ -6, -4, -1, -3, -1, -5, -3, -1, -5, -4, -2, -5, -4, 0, -6, -4, -2, -1, 3, -6, -6, -6, -4, -3, -6, -3, -6, -6, -6, -6, -5, -6, -6 },
	{ -6, -6, -6, -6, -6, -6, -6, -6, -6, -6, -6, -5, -4, -5, -6, -6, -6, -6, -4, -6, -6, -6, -6, -6, -6, -6, -6, -6, -6, -6, -6, -6, -6 }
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
as_ru_impossible_pair(int prev_ru, int cur_ru)
{
	if (cur_ru == 26 || cur_ru == 27 || cur_ru == 28) {
		if (!prev_ru || prev_ru == 5 || prev_ru == 8 ||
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

struct as_slice_score {
	size_t words;
	size_t letters;
	int en;
	int ru;
	int hard_en;
	int hard_ru;
	int has_vowel;
};

static int
as_score_slice(const struct as_key *buf, size_t len, uint32_t active_layout,
    struct as_slice_score *out)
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
		else if (prev_en >= 0)
			en_score -= 3;

		if (prev_ru >= 0 && ent->ru >= 0)
			ru_score += as_ru_bigram[prev_ru][ent->ru];

		prev_en = ent->en;
		prev_ru = ent->ru;
	}

	out->words = word_count;
	out->letters = letter_count;
	out->en = en_score;
	out->ru = ru_score;
	out->hard_en = hard_en;
	out->hard_ru = hard_ru;
	out->has_vowel = has_vowel;
	return letter_count > 0;
}

static int
autoswitch_should_flip(const struct as_key *buf, size_t len, uint32_t active_layout)
{
	struct as_slice_score s;

	if (!len)
		return 0;

	if (!as_score_slice(buf, len, active_layout, &s))
		return 0;

	if (active_layout == AS_LAYOUT_US) {
		if (s.hard_ru && s.letters >= 2)
			return 1;
		if (s.words == 1 && s.letters <= 2)
			return 0;
		if (s.words == 1 && s.letters <= 5 && !s.has_vowel &&
		    (s.letters <= 4 || s.ru < 6))
			return 0;
		return (s.ru - s.en) >= (s.words >= 2 ? 4 : 6);
	}

	if (s.hard_en && s.letters >= 2)
		return 1;
	if (s.words == 1 && s.letters <= 2)
		return 0;
	return (s.en - s.ru) >= (s.words >= 2 ? 4 : 6);
}

static int
as_word_clearly_valid(const struct as_key *buf, size_t len, uint32_t active_layout)
{
	struct as_slice_score s;

	if (!as_score_slice(buf, len, active_layout, &s))
		return 1;
	if (s.letters < 3)
		return 0;
	if (active_layout == AS_LAYOUT_US)
		return !s.hard_ru && (s.en - s.ru) >= 2;
	return !s.hard_en && (s.ru - s.en) >= 2;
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
}

static void
autoswitch_pop_backspace(struct autoswitch_state *as)
{
	autoswitch_clear_revert(as);
	if (!as->len || as->keys[as->len - 1].is_space) {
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
	if (!as->len) {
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

	if (!as->len || as->layout != layout) {
		autoswitch_reset(as);
		return 0;
	}

	if (autoswitch_should_flip(as->keys, as->len, layout)) {
		as->last_switch.valid = 1;
		as->last_switch.orig_layout = layout;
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
