enum {
	AS_LAYOUT_US = 0,
	AS_LAYOUT_RU = 1,
	AS_MAX_KEYS = 64,
	AS_REVERT_RING = 32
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
	uint32_t revert_ring[AS_REVERT_RING];
	uint8_t revert_idx;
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

static const int8_t as_en_start[26] = {
	  3,   3,   4,   2,   0,   1,   0,   1,  -1,  -5,  -5,   0,   2,  -3,  -2,   3, -17,   1,   6,   3,  -6,  -7,   0, -25,  -5, -17
};
static const int8_t as_en_end[26] = {
	 -1, -14, -10,   5,   7,  -9,   3,  -2,  -7, -28,  -4,   0,  -4,   4,  -3,  -6, -30,   3,   8,   4,  -8, -20,  -9, -16,   4, -17
};
static const int8_t as_en_bigram[26][26] = {
	{ -17,  -2,   2,   1, -13,  -8,  -1,  -7,   1, -19,  -4,   6,   1,   8, -17,  -1, -26,   7,   3,   6,  -4,  -5,  -7, -15,  -2, -11 },
	{   8,  -2, -19, -18,   9, -27, -32, -16,   5, -13, -32,   8, -20, -18,   7, -23, -32,   6,  -2, -10,   5, -16, -20, -32,  -2, -32 },
	{   7, -26,  -4, -20,   7, -27, -23,   8,   2, -32,   5,   0, -25, -23,   9, -26, -19,   2,  -9,   4,   1, -32, -32, -32,  -7, -26 },
	{   5, -15, -14,  -2,  11, -13,  -6, -13,   9, -17, -26,  -3,  -8,  -7,   5, -25, -23,   3,   3, -16,   1,  -8, -11, -32,   1, -26 },
	{   4, -12,   0,   7,   0,  -8,  -7, -15,  -6, -21, -13,   3,  -1,   6,  -9,  -4, -16,   9,   7,   1, -12,  -3,  -8,  -5,  -7, -16 },
	{   7, -17, -21, -27,   8,   5, -30, -24,   9, -27, -24,   4, -18, -25,   7, -32, -32,   4,  -8,   0,   5, -32, -19, -32,  -7, -32 },
	{   6, -17, -29, -20,  10, -18,   0,   5,   5, -32, -27,   1, -11,  -2,   6, -18, -32,   5,   1, -10,   4, -32, -16, -32,  -7, -28 },
	{   9, -13, -19, -13,  11, -20, -32, -12,   9, -26, -32,  -9,  -9,  -9,   8, -20, -23,  -1,  -8,   1,   0, -32, -13, -32,  -2, -32 },
	{   0,  -7,   3,   0,   2,  -4,  -1, -25, -24, -22,  -7,   2,  -1,  12,   3,  -5, -18,   0,   5,   4, -14,  -1, -26, -15, -22,  -8 },
	{  10, -20, -21, -32,   9, -19, -32, -32,   2, -12, -22, -32, -32, -32,  10, -32, -32, -14, -23, -20,  12, -22, -32, -32, -20, -32 },
	{   4, -16, -28, -20,  13, -15, -17,  -6,  10, -20, -15,  -2, -10,   2,   0, -13, -32,  -5,   5, -14,  -3, -32, -11, -32,  -1, -32 },
	{   7, -14, -11,   0,  10,  -7, -15, -20,   8, -30,  -7,   7,  -8, -20,   6,  -9, -32, -15,  -1,  -3,  -1, -10, -21, -32,   4, -24 },
	{  10,   1, -10, -25,  11, -17, -26, -22,   8, -32, -32, -16,   1, -11,   6,   4, -32, -15,  -3, -18,   0, -26, -25, -32,  -5, -30 },
	{   3, -16,   2,   6,   6,  -7,  10, -15,   3, -14,  -3, -13, -15,  -2,   1, -19, -19, -17,   4,   7,  -7,  -8, -19, -28,  -5, -17 },
	{  -4,  -4,  -2,  -1,  -9,  -5,  -5,  -9,  -4, -19,  -5,   3,   3,   9,   2,  -1, -32,   7,   1,   2,   6,  -3,   0, -13,  -8, -17 },
	{   7, -22, -22, -19,  10, -21, -28,   1,   5, -32, -19,   4, -15, -20,   6,   4, -32,   7,   0,  -1,   1, -32, -23, -32,  -8, -32 },
	{ -13, -12, -32, -32, -32, -32, -32, -32,  -3, -32, -32, -32, -32, -32, -32, -32, -32, -32, -32, -32,  19, -32, -32, -32, -32, -32 },
	{   7,  -9,  -5,  -1,  10, -10,  -4, -14,   7, -21,  -6,  -6,  -3,  -3,   6,  -9, -26,  -1,   4,   2,  -1,  -9, -16, -32,  -1, -29 },
	{   3, -14,   1, -17,   8, -13, -17,   5,   5, -32,  -6,  -4,  -6,  -7,   2,   1, -12, -18,   5,  10,   2, -25,  -6, -32,  -7, -30 },
	{   6, -17,  -5, -24,  10, -17, -26,   6,   9, -30, -30,  -4, -11, -16,   5, -23, -32,   4,   2,   1,   0, -26, -11, -32,  -2, -16 },
	{  -1,  -2,   2,  -1,   0,  -7,   0, -17,  -1, -23, -11,   5,   2,   7, -14,   1, -24,   8,   8,   4, -29, -15, -29, -16,  -9, -12 },
	{   7, -32, -23, -19,  15, -29, -32, -28,  11, -32, -32, -18, -32, -30,   4, -25, -32, -16, -17, -32, -12, -18, -28, -32,  -8, -32 },
	{  11, -12, -17,  -8,  10, -14, -20,   5,   9, -26, -12,  -6, -16,   2,   6, -25, -32,   0,   0, -18, -20, -32, -18, -32,  -8, -32 },
	{   4, -18,   9, -32,   5, -11, -32,  -1,   8, -32, -32,  -9, -17, -32,  -4,  11, -12, -32, -21,   7,  -6, -13, -13,  -9,  -2, -32 },
	{   5,  -2,  -3,  -3,   9, -14, -10, -15,   5, -28, -16,   1,  -2,   0,  10,  -2, -32,  -4,   6,  -5,  -2, -12,  -7, -22, -24, -15 },
	{   8, -13, -32, -32,  13, -32, -13,  -6,   8, -32, -32,  -3, -10, -19,   5, -17, -32, -14, -18, -19,  -1, -15, -32, -32,   3,   5 },
};
static const int8_t as_ru_start[33] = {
	 -3,   2,   5,  -1,   3,  -8,  -6,   2,  -1, -22,   3,  -2,   3,   4,   4,  10,   2,   7,   1,   1,  -6,  -4, -13,  -4,  -7, -24, -32, -32, -32,  -7, -18, -12, -10
};
static const int8_t as_ru_end[33] = {
	  7, -16,  -4, -13,  -7,   7, -19, -10,   7,   4,  -3,   1,   3,  -1,   4, -16,  -5,  -5,   4,   2, -20,  -2, -15, -18, -18, -31, -32,   1,   7, -24,   0,   6,   5
};
static const int8_t as_ru_bigram[33][33] = {
	{ -23,  -1,   3,  -5,   2,   2,  -2,   3, -12,   1,   1,   8,   2,   7, -23,  -2,   4,   5,   7, -10, -11,  -3,  -8,  -4,  -4,  -9, -32, -32, -32, -24,   0,   0,   0 },
	{   6, -11, -12, -32, -17,  10, -32, -20,   7, -32,  -6,   5, -12,  -1,  10, -32,   7,  -3, -18,   5, -32, -12, -32, -26, -23,  -4,  -4,   5,  -7, -13, -18,  -2,   8 },
	{  11, -24, -15, -27,  -9,  10, -32,  -5,   8, -32,  -3,   1, -10,   0,  10, -10,  -2,   1,  -6,  -2, -32, -19, -20, -12, -12, -20, -29,   6, -10, -30, -29,  -5,   8 },
	{  10, -28, -15, -15,  -3,   3, -32, -32,   5, -32,  -7,   7, -20,  -1,  15, -32,   8, -14, -19,   3, -21, -28, -32, -14, -32, -32, -32, -32, -32, -15, -21, -32,   1 },
	{   9, -17,  -2, -17,  -8,  11,   1, -20,   9, -32,  -4,  -7, -14,   3,   9,  -9,   0,  -3, -11,   5, -32, -15, -11, -17, -14, -32, -20,  -2,  -4, -11, -13,  -5,   9 },
	{ -12,  -3,   0,  -3,   4,  -5,  -5,  -1, -15,   1,   0,   7,   4,   9, -11,  -5,   9,   6,   8, -15, -14,  -8, -10,  -2,   0,  -7, -32, -32, -31, -32, -16, -13,  -7 },
	{  10, -11, -25, -16,   6,  13, -18, -32,  11, -32,  -3, -17, -14,   7,   1, -32, -16, -16, -28,   4, -32, -32, -32,  -8, -32, -32, -32, -32,  -9, -19, -19, -32,  11 },
	{  14,  -2,   6,  -4,   4,  -1,  -6, -17,   1, -32,  -5,  -1,   0,   8,   4, -32,   0, -15, -13,   1, -32, -32, -21, -31, -32, -32, -24,   2,  -4, -32, -23,  -5,  -3 },
	{  -7,  -7,   2,  -3,   2,   3, -10,   2,  -3,  -1,   4,   7,   3,   7,  -6,  -9,   0,   5,   9, -21, -14,  -3,  -3,  -1,  -2, -10, -32, -32, -32, -21,  -6,   2,   1 },
	{  -6,  -9,  -5, -10,   9,  -7, -32,  -7, -23, -32,   4,   4,   4,   8,  -4, -14,  -7,  11,  11, -32,  -8, -18,   0, -10,  -2, -32, -32, -32, -32, -32, -12, -13,  -9 },
	{  12, -26,  -8, -22, -30,   2, -18, -16,   9, -32, -13,   3, -21,  -5,  12, -31,   6,  -2,   1,   7, -32, -23, -10, -29, -32, -32, -32, -32, -27, -12, -25, -32,   0 },
	{  11, -18, -20, -12, -15,   8,  -6, -21,  11, -32,  -5,  -3, -19,  -6,   8, -22, -32,   0, -14,   1, -24, -27, -32, -20, -17, -32, -32,  -3,   7, -16,   1,   2,   6 },
	{  11, -11, -21, -21, -32,  11, -32, -32,   9, -32,  -8, -10,  -5,   3,  10,  -4, -12,  -1, -19,   4, -21, -24, -17, -18, -32, -31, -32,   2,  -7,  -9, -15,  -6,   9 },
	{  10, -25, -18,  -8,  -3,   8, -22, -20,  10, -32,  -4, -23, -24,   2,  10, -32, -16,  -2,   0,   2, -14, -25,  -6,  -9, -23, -16, -28,   6,  -2, -24, -10,   0,   6 },
	{ -22,   4,   7,   2,   5,  -1,   0,  -1,  -5,   3,   1,   5,   4,   3, -12,  -1,   6,   6,   5, -11, -12,  -6, -13,  -1,  -3, -12, -32, -32, -32, -19, -14,  -8,  -3 },
	{   6, -32, -32, -32, -32,   6, -32, -32,   3, -32, -11,   1, -31, -10,  14, -11,  13, -10, -12,   1, -32, -32, -23, -25, -30, -32, -32,  -4, -11, -18, -26,  -8,   4 },
	{  12, -14,  -7,  -7,  -5,  10,  -6, -17,   9, -32,  -5, -10,  -6,  -1,  10, -13, -10,  -6,   0,   3, -21, -13, -21, -15,  -9, -26, -32,   0,  -7, -12, -10,  -2,   8 },
	{   1, -11,  -1, -23,  -7,   3, -22, -32,   3, -32,   4,   3,  -2,   0,   5,   3,  -8,   0,  12,  -1, -20, -12, -17,  -6, -16, -32, -15,  -7,   4, -20, -18,   8,   1 },
	{   8, -17,   4, -24, -11,   9, -32, -25,   6, -32,  -2,  -7, -14,  -1,   8, -11,   5,   2, -11,   0, -27, -23, -17, -13, -32, -32, -29,   0,  10, -20, -15,  -7,   7 },
	{  -6,   3,   1,   0,   6,  -1,   4,  -2,  -7,  -5,   0,   3,   4,   0, -14,   4,   2,   6,   6, -20, -16,  -3, -23,   4,   1,  -5, -32, -32, -32, -12,   3, -16,  -3 },
	{   8,  -8, -32, -18, -32,  10, -32, -32,  12, -32, -32,   3, -13, -32,   9, -32,   9, -10,  -4,   4,  -1, -32, -32,  -8, -18, -32, -32, -10, -19, -19, -19, -32,   8 },
	{   9, -32,   2, -15, -23,  -1, -32, -32,   5, -23, -32,  -4,  -6,   2,  16, -32,   4, -14,  -9,   2, -32, -23, -32, -32, -32, -32, -32, -32, -10,  -5, -32, -32,  -3 },
	{   9, -32,  -7, -19, -13,  13, -32, -22,  14, -32,  -5, -32, -32, -12,   2, -32, -32, -20, -22,   4, -32, -22,  -8, -32, -21, -32, -32,   3, -32, -32, -22, -32,  11 },
	{  10, -32, -20, -32, -28,  12, -13, -32,  11, -32,   3, -10, -27,   7,  -5, -26, -17, -32,   1,   4, -32, -17, -32, -28,  -6, -32, -32, -32,  -2, -24, -32, -32,  10 },
	{   8, -32, -10, -32, -32,  10, -32, -32,  10, -32,   5,   4, -14,   2,   0, -13, -11, -32,  -1,   1, -32, -32, -27, -32, -16, -32, -32, -32,  12, -20, -24, -32,   8 },
	{  12, -32, -32, -32, -32,  14, -32, -32,  13, -32, -32, -32, -32,   0, -15, -32, -19, -32, -32,   3, -32, -32, -32, -32, -32, -32, -32, -32,   0, -32, -32, -32,  12 },
	{ -28, -28, -28, -28, -28,  16, -28, -28, -28, -28, -28, -28, -28, -28, -28, -28, -28, -28, -28, -28, -28, -28, -28, -28, -28, -28, -28, -28, -28, -28, -28,  16,  14 },
	{ -32,   0,   8,  -3,  -5,   7,  -8,  -6, -15,  10,  -2,   3,   7,  -2, -32,   0,  -2,   4,   5, -20, -32,   6, -23,  -4,   2, -15, -32, -32, -32, -32, -32,  -9,   5 },
	{ -32,  -3, -10, -11,  -8,   5, -23,   0,  -9, -26,   3, -32,   4,  12, -14, -32, -32,  13,   2, -32,  -6, -32,  -3, -10,   1, -20, -32, -32, -32, -19,   5,   3,   3 },
	{ -32,  -5,   1,  -6,   4, -32, -32, -12, -32,   7,   6,   8,   4,   9, -32,  -4,   6,  -3,  11, -32,  -3,  -9, -32, -32,  -3, -32, -32, -32, -32, -13, -32, -18, -32 },
	{ -15,   6, -13,  -9,   7, -32,  -5,  -1, -16,  -8,  -2,  -5,  -6,  -1, -32, -11,   3,   9,  13, -32, -16, -10,  -9,   7,  -8,   5, -32, -32, -32, -16,  -7, -13, -32 },
	{ -32, -11,   2,  -4,   4,   5,  -1,   4, -12,  -3,  -2,   6,   4,   6, -24,  -7,  -4,   3,  12, -32, -32,  -1, -10,  -1, -12,   0, -32, -26, -32, -20,   1,  -9,   3 },
	{ -12,  -3,   0,  -3,   4,  -5,  -5,  -1, -15,   1,   0,   7,   4,   9, -11,  -5,   9,   6,   8, -15, -14,  -8, -10,  -2,   0,  -7, -32, -32, -31, -32, -16, -13, -32 },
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
		    prev_ru == 9 || prev_ru == 14 || prev_ru == 19 ||
		    prev_ru == 26 || prev_ru == 27 || prev_ru == 28 ||
		    prev_ru == 29 || prev_ru == 30 || prev_ru == 31 ||
		    prev_ru == 32)
			return 1;
	}
	if ((prev_ru == 24 || prev_ru == 25 || prev_ru == 6 || prev_ru == 23) &&
	    (cur_ru == 27 || cur_ru == 31))
		return 1;
	if ((prev_ru == 25 || prev_ru == 23) && cur_ru == 30)
		return 1;
	return 0;
}

static int
as_is_en_contraction(const struct as_key *buf, size_t len, size_t pos)
{
	size_t rem = 0;
	uint32_t c0;
	uint32_t c1;

	while (pos + 1 + rem < len && !buf[pos + 1 + rem].is_space)
		rem++;
	if (rem == 1) {
		c0 = buf[pos + 1].keycode;
		return c0 == KEY_T || c0 == KEY_S ||
		    c0 == KEY_M || c0 == KEY_D;
	}
	if (rem == 2) {
		c0 = buf[pos + 1].keycode;
		c1 = buf[pos + 2].keycode;
		return (c0 == KEY_R && c1 == KEY_E) ||
		    (c0 == KEY_V && c1 == KEY_E) ||
		    (c0 == KEY_L && c1 == KEY_L);
	}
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
	int has_en_vowel;
	int has_ru_vowel;
	int has_camel;
	int all_caps;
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
	int has_en_vowel = 0;
	int has_ru_vowel = 0;
	int has_camel = 0;
	int all_caps = 1;
	int w_has_lower = 0;
	int w_mid_upper = 0;
	int prev_en = -1;
	int prev_ru = -1;
	const struct as_keymap_entry *ent;

	for (i = 0; i < len; i++) {
		if (buf[i].is_space) {
			if (cur_word_len > 0) {
				if (w_has_lower && w_mid_upper)
					has_camel = 1;
				en_score += prev_en >= 0 ? as_en_end[prev_en] : -12;
				if (prev_ru >= 0)
					ru_score += as_ru_end[prev_ru];
			}
			word_count++;
			prev_en = -1;
			prev_ru = -1;
			cur_word_len = 0;
			w_has_lower = 0;
			w_mid_upper = 0;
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

		if (buf[i].shifted) {
			if (cur_word_len > 1)
				w_mid_upper = 1;
		} else {
			all_caps = 0;
			w_has_lower = 1;
		}

		if (as_is_en_vowel(ent->en))
			has_en_vowel = 1;
		if (as_is_ru_vowel(ent->ru))
			has_ru_vowel = 1;

		if (ent->keycode == KEY_LEFTBRACE ||
		    ent->keycode == KEY_RIGHTBRACE ||
		    ent->keycode == KEY_SEMICOLON ||
		    ent->keycode == KEY_GRAVE) {
			hard_ru = 1;
		}
		if ((ent->keycode == KEY_COMMA ||
		    ent->keycode == KEY_DOT) &&
		    (cur_word_len == 1 ||
		    (i + 1 < len && !buf[i + 1].is_space))) {
			hard_ru = 1;
		}
		if (ent->keycode == KEY_APOSTROPHE &&
		    (cur_word_len == 1 ||
		    !as_is_en_contraction(buf, len, i)))
			hard_ru = 1;

		if (cur_word_len == 1 &&
		    (ent->ru == 26 || ent->ru == 27 || ent->ru == 28))
			hard_en = 1;
		if (prev_ru >= 0 && as_ru_impossible_pair(prev_ru, ent->ru))
			hard_en = 1;

		if (cur_word_len == 1) {
			en_score += ent->en >= 0 ? as_en_start[ent->en] : -12;
			if (ent->ru >= 0)
				ru_score += as_ru_start[ent->ru];
		} else {
			if (prev_en >= 0 && ent->en >= 0)
				en_score += as_en_bigram[prev_en][ent->en];
			else
				en_score -= 12;

			if (prev_ru >= 0 && ent->ru >= 0)
				ru_score += as_ru_bigram[prev_ru][ent->ru];
		}

		prev_en = ent->en;
		prev_ru = ent->ru;
	}

	if (cur_word_len > 0) {
		if (w_has_lower && w_mid_upper)
			has_camel = 1;
		en_score += prev_en >= 0 ? as_en_end[prev_en] : -12;
		if (prev_ru >= 0)
			ru_score += as_ru_end[prev_ru];
	}

	out->words = word_count;
	out->letters = letter_count;
	out->en = en_score;
	out->ru = ru_score;
	out->hard_en = hard_en;
	out->hard_ru = hard_ru;
	out->has_en_vowel = has_en_vowel;
	out->has_ru_vowel = has_ru_vowel;
	out->has_camel = has_camel;
	out->all_caps = all_caps;
	return letter_count > 0;
}

static int
as_allow_two_letter(const struct as_key *buf, uint32_t active_layout)
{
	static const uint16_t en_pairs[] = {
		(KEY_T << 8) | KEY_O, (KEY_O << 8) | KEY_N,
		(KEY_I << 8) | KEY_N, (KEY_N << 8) | KEY_O,
		(KEY_D << 8) | KEY_O, (KEY_O << 8) | KEY_R,
		(KEY_W << 8) | KEY_E, (KEY_I << 8) | KEY_S,
		(KEY_I << 8) | KEY_T, (KEY_A << 8) | KEY_S,
		(KEY_M << 8) | KEY_Y, (KEY_S << 8) | KEY_O,
		(KEY_U << 8) | KEY_P, (KEY_U << 8) | KEY_S,
		(KEY_M << 8) | KEY_E, (KEY_B << 8) | KEY_E,
		(KEY_A << 8) | KEY_N, (KEY_O << 8) | KEY_H,
		(KEY_O << 8) | KEY_K, (KEY_A << 8) | KEY_M
	};
	static const uint16_t ru_pairs[] = {
		(KEY_Y << 8) | KEY_F, (KEY_Y << 8) | KEY_J,
		(KEY_J << 8) | KEY_N, (KEY_J << 8) | KEY_Y,
		(KEY_T << 8) | KEY_Q, (KEY_B << 8) | KEY_V
	};
	uint16_t pair;
	const uint16_t *tbl;
	size_t n;
	size_t i;

	pair = (uint16_t)((buf[0].keycode << 8) | buf[1].keycode);
	if (active_layout == AS_LAYOUT_RU) {
		tbl = en_pairs;
		n = sizeof(en_pairs) / sizeof(en_pairs[0]);
	} else {
		tbl = ru_pairs;
		n = sizeof(ru_pairs) / sizeof(ru_pairs[0]);
	}
	for (i = 0; i < n; i++) {
		if (tbl[i] == pair)
			return 1;
	}
	return 0;
}

static int
autoswitch_should_flip(const struct as_key *buf, size_t len, uint32_t active_layout)
{
	struct as_slice_score s;
	int margin;

	if (!len)
		return 0;

	if (!as_score_slice(buf, len, active_layout, &s))
		return 0;

	if (s.has_camel || (s.all_caps && s.letters <= 5))
		return 0;

	margin = s.words >= 2 ? 16 : 15 + (int)s.letters / 2;

	if (active_layout == AS_LAYOUT_US) {
		if (s.hard_en)
			return 0;
		if (s.hard_ru && s.letters >= 2)
			return 1;
		if (s.words == 1 && s.letters == 2 && len == 2)
			return as_allow_two_letter(buf, active_layout);
		if (s.words == 1 && s.letters <= 2)
			return 0;
		if (s.words == 1 && s.letters <= 5 && !s.has_en_vowel) {
			if (!s.has_ru_vowel || s.ru < 16)
				return 0;
			return (s.ru - s.en) >= (margin + 8);
		}
		if (s.words == 1 && s.ru < 0)
			return 0;
		return (s.ru - s.en) >= margin;
	}

	if (s.hard_ru)
		return 0;
	if (s.hard_en && s.letters >= 2)
		return 1;
	if (s.words == 1 && s.letters == 2 && len == 2)
		return as_allow_two_letter(buf, active_layout);
	if (s.words == 1 && s.letters <= 2)
		return 0;
	if (s.words == 1 && s.en < 0)
		return 0;
	return (s.en - s.ru) >= margin;
}

static int
as_word_favors_active(const struct as_key *buf, size_t len, uint32_t active_layout)
{
	struct as_slice_score s;

	if (!len)
		return 0;
	if (!as_score_slice(buf, len, active_layout, &s))
		return 1;
	if (active_layout == AS_LAYOUT_US)
		return s.hard_en || s.en > s.ru;
	return s.hard_ru || s.ru > s.en;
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
		return !s.hard_ru && (s.en - s.ru) >= 8;
	return !s.hard_en && (s.ru - s.en) >= 8;
}

static void
autoswitch_reset(struct autoswitch_state *as)
{
	as->len = 0;
	as->word_count = 0;
}

static uint32_t
as_hash_token(const struct as_key *buf, size_t len, uint32_t layout)
{
	uint32_t h = 2166136261U;
	size_t i;

	h = (h ^ (uint8_t)layout) * 16777619U;
	for (i = 0; i < len; i++) {
		h = (h ^ (buf[i].keycode & 0xffU)) * 16777619U;
		h = (h ^ ((buf[i].keycode >> 8) & 0xffU)) * 16777619U;
	}
	return h ? h : 1U;
}

static int
as_revert_has(const struct autoswitch_state *as, uint32_t h)
{
	size_t i;

	for (i = 0; i < AS_REVERT_RING; i++) {
		if (as->revert_ring[i] == h)
			return 1;
	}
	return 0;
}

static void
autoswitch_record_revert(struct autoswitch_state *as)
{
	uint32_t h;

	if (!as->last_switch.valid || as->last_switch.len <= 1)
		return;
	h = as_hash_token(as->last_switch.keys, as->last_switch.len - 1,
	    as->last_switch.orig_layout);
	as->revert_ring[as->revert_idx] = h;
	as->revert_idx = (uint8_t)((as->revert_idx + 1) % AS_REVERT_RING);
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
	size_t sp;
	size_t w2_len;
	const struct as_key *w2;
	int do_flip = 0;

	if (!as->len || as->layout != layout) {
		autoswitch_reset(as);
		return 0;
	}

	if (as->word_count >= 2) {
		sp = 0;
		while (sp < as->len && !as->keys[sp].is_space)
			sp++;
		if (sp < as->len) {
			w2 = as->keys + sp + 1;
			w2_len = as->len - (sp + 1);
			if (w2_len > 0 &&
			    !as_word_favors_active(as->keys, sp, layout) &&
			    !as_word_favors_active(w2, w2_len, layout) &&
			    autoswitch_should_flip(as->keys, as->len, layout)) {
				do_flip = 1;
			} else if (w2_len > 0 &&
			    autoswitch_should_flip(w2, w2_len, layout)) {
				autoswitch_shift_first_word(as);
				do_flip = 1;
			}
		}
	} else {
		do_flip = autoswitch_should_flip(as->keys, as->len, layout);
	}

	if (do_flip && as_revert_has(as, as_hash_token(as->keys, as->len, layout)))
		do_flip = 0;

	if (do_flip) {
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
