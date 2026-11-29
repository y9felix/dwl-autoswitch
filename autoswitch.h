enum {
	AS_LAYOUT_US = 0,
	AS_LAYOUT_RU = 1,
	AS_MAX_KEYS = 64
};

struct as_key {
	uint32_t keycode;
	uint8_t shifted;
	uint8_t upper;
	uint8_t is_space;
};

struct autoswitch_revert {
	int valid;
	uint32_t orig_layout;
	struct as_key keys[AS_MAX_KEYS + 1];
	size_t len;
	size_t token_len;
	struct as_key tail[AS_MAX_KEYS];
	size_t tail_len;
	uint8_t tail_spaces;
	uint8_t reverted;
};

struct autoswitch_f11_op {
	size_t bs_count;
	uint32_t target_layout;
	const struct as_key *keys;
	size_t len;
	const struct as_key *tail;
	size_t tail_len;
	int excl_changed;
};

struct autoswitch_state {
	struct as_key keys[AS_MAX_KEYS];
	size_t len;
	uint8_t word_count;
	uint8_t overflowed;
	uint32_t layout;
	int replaying;
	struct as_key last_word[AS_MAX_KEYS];
	size_t last_word_len;
	uint32_t last_word_layout;
	struct autoswitch_revert last_switch;
	uint32_t *excl;
	size_t excl_len;
	size_t excl_cap;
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
	  4,   4,   6,   3,   1,   2,   1,   2,   0,  -4,  -3,   1,   3,  -2,  -1,   4, -16,   2,   7,   4,  -5,  -5,   2, -24,  -4, -16
};
static const int8_t as_en_end[26] = {
	 -6, -11, -11,   4,   0,  -4,   4,  -2, -12, -15,   1,  -3,  -4,   0,  -7,  -6, -11,  -1,   3,  -1,  -8, -14,  -3,  -1,   7,  -3
};
static const int8_t as_en_bigram[26][26] = {
	{ -16,  -2,   3,   2, -12,  -8,   0,  -6,   1, -18,  -3,   7,   2,   9, -17,   0, -25,   8,   4,   7,  -3,  -4,  -6, -15,  -1, -10 },
	{   9,  -1, -18, -17,  10, -26, -32, -15,   6, -12, -32,   9, -19, -17,   8, -22, -31,   7,  -1,  -9,   6, -15, -19, -32,  -1, -32 },
	{   8, -25,  -3, -19,   8, -26, -22,   9,   3, -32,   6,   1, -24, -22,  10, -25, -18,   3,  -8,   5,   2, -32, -32, -32,  -6, -25 },
	{   4, -17, -15,  -3,  10, -15,  -7, -14,   8, -18, -28,  -4, -10,  -8,   4, -27, -25,   1,   1, -18,  -1, -10, -12, -32,  -1, -28 },
	{   4, -12,   0,   7,   0,  -8,  -7, -15,  -6, -21, -13,   3,  -1,   6,  -9,  -4, -16,   9,   7,   1, -12,  -3,  -8,  -5,  -7, -16 },
	{   7, -17, -20, -26,   9,   6, -30, -23,  10, -26, -23,   5, -18, -25,   8, -31, -32,   5,  -7,   0,   5, -32, -19, -31,  -6, -32 },
	{   4, -18, -31, -21,   9, -19,  -1,   4,   4, -32, -29,   0, -13,  -4,   5, -19, -32,   4,   0, -11,   2, -32, -18, -32,  -8, -30 },
	{  10, -12, -19, -12,  11, -20, -32, -12,   9, -25, -32,  -9,  -8,  -8,   9, -20, -23,  -1,  -8,   1,   1, -32, -13, -32,  -2, -32 },
	{   1,  -6,   5,   1,   4,  -3,   0, -24, -23, -21,  -6,   3,   0,  13,   4,  -4, -17,   1,   6,   5, -13,   0, -25, -14, -21,  -7 },
	{  11, -19, -20, -32,  10, -17, -32, -32,   3, -11, -21, -32, -32, -32,  11, -32, -32, -13, -22, -19,  13, -21, -32, -32, -19, -32 },
	{   4, -16, -28, -20,  12, -16, -17,  -7,  10, -21, -15,  -2, -11,   2,   0, -14, -32,  -6,   5, -15,  -3, -32, -11, -32,  -1, -32 },
	{   7, -14, -11,   0,  10,  -7, -15, -20,   9, -30,  -7,   8,  -8, -20,   6,  -9, -32, -15,   0,  -2,  -1,  -9, -21, -32,   4, -24 },
	{  11,   1,  -9, -24,  11, -17, -25, -21,   8, -32, -32, -16,   2, -11,   7,   5, -32, -15,  -2, -17,   1, -25, -25, -32,  -4, -29 },
	{   3, -16,   2,   6,   6,  -7,  10, -15,   3, -14,  -3, -13, -15,  -2,   1, -19, -19, -17,   4,   7,  -7,  -8, -19, -28,  -5, -17 },
	{  -4,  -3,  -2,   0,  -8,  -4,  -4,  -8,  -3, -18,  -4,   3,   4,  10,   3,   0, -32,   8,   2,   3,   7,  -3,   1, -12,  -8, -16 },
	{   8, -21, -21, -18,  10, -20, -27,   2,   5, -32, -18,   5, -14, -19,   7,   4, -32,   8,   1,   0,   2, -32, -22, -32,  -7, -32 },
	{ -12, -11, -32, -32, -32, -32, -32, -32,  -2, -32, -32, -32, -32, -32, -32, -32, -32, -32, -32, -32,  20, -32, -32, -32, -32, -32 },
	{   7,  -9,  -5,  -1,  10, -10,  -4, -13,   7, -21,  -5,  -6,  -3,  -2,   6,  -8, -26,  -1,   4,   2,  -1,  -9, -16, -32,   0, -28 },
	{   1, -15,  -1, -19,   6, -14, -18,   4,   4, -32,  -8,  -5,  -7,  -8,   1,  -1, -13, -19,   3,   9,   0, -26,  -8, -32,  -8, -31 },
	{   6, -17,  -5, -24,  10, -17, -26,   6,   9, -30, -30,  -3, -11, -16,   5, -22, -32,   4,   2,   1,   0, -26, -11, -32,  -2, -16 },
	{   0,  -1,   3,   0,   1,  -6,   1, -16,   0, -22, -10,   6,   3,   8, -13,   1, -24,   9,   9,   5, -28, -14, -28, -15,  -8, -11 },
	{   8, -32, -22, -18,  16, -28, -32, -26,  12, -32, -32, -17, -32, -29,   5, -24, -32, -15, -16, -32, -11, -17, -27, -32,  -7, -32 },
	{  11, -11, -17,  -7,  10, -13, -19,   6,   9, -25, -12,  -6, -15,   2,   6, -24, -32,   0,   1, -17, -19, -32, -17, -32,  -8, -32 },
	{   5, -18,   9, -32,   5, -11, -32,  -1,   8, -32, -32,  -9, -17, -32,  -4,  11, -11, -32, -21,   7,  -6, -13, -13,  -9,  -2, -32 },
	{   1,  -7,  -8,  -8,   4, -19, -15, -19,   0, -32, -20,  -4,  -7,  -5,   6,  -7, -32,  -8,   1, -10,  -7, -16, -11, -26, -28, -20 },
	{   8, -12, -32, -32,  13, -32, -12,  -5,   8, -32, -32,  -2, -10, -19,   6, -17, -32, -13, -17, -18,   0, -15, -32, -32,   3,   5 },
};
static const int8_t as_ru_start[33] = {
	 -4,   2,   5,  -1,   3,  -8,  -6,   2,  -1, -22,   3,  -2,   3,   4,   4,   9,   2,   7,   1,   1,  -6,  -4, -13,  -4,  -7, -25, -32, -32, -32,  -7, -18, -12, -10
};
static const int8_t as_ru_end[33] = {
	 -1, -15,  -7, -10,  -9,  -1, -15,  -9,   0,   7,  -5,  -3,   2,  -7,  -4, -19, -10, -11,  -3,   1,  -9,   3,  -6, -15, -13, -20, -12,   2,   7, -12,   6,   6,  -3
};
static const int8_t as_ru_bigram[33][33] = {
	{ -24,  -2,   2,  -6,   1,   1,  -4,   1, -13,  -1,   0,   7,   1,   6, -24,  -3,   3,   3,   6, -11, -12,  -4,  -9,  -5,  -5, -10, -32, -32, -32, -25,  -2,  -1,  -1 },
	{   6, -11, -12, -32, -17,  10, -32, -20,   7, -32,  -6,   5, -12,  -2,  10, -32,   7,  -3, -18,   5, -32, -12, -32, -26, -23,  -4,  -5,   5,  -8, -13, -18,  -2,   8 },
	{  11, -24, -16, -28,  -9,   9, -32,  -5,   7, -32,  -4,   1, -11,  -1,  10, -10,  -2,   0,  -6,  -2, -32, -19, -20, -12, -12, -21, -30,   6, -11, -31, -29,  -5,   7 },
	{   9, -28, -16, -15,  -3,   2, -32, -32,   5, -32,  -7,   6, -21,  -1,  14, -32,   8, -15, -20,   2, -21, -29, -32, -14, -32, -32, -32, -32, -32, -16, -21, -32,   0 },
	{   9, -17,  -2, -17,  -8,  11,   1, -20,   8, -32,  -5,  -7, -14,   3,   9,  -9,   0,  -4, -11,   5, -32, -15, -12, -18, -14, -32, -21,  -2,  -5, -11, -13,  -5,   9 },
	{ -13,  -4,  -1,  -4,   3,  -6,  -6,  -2, -16,   0,  -1,   6,   2,   8, -13,  -6,   7,   4,   6, -16, -16,  -9, -11,  -3,  -1,  -9, -32, -32, -32, -32, -18, -15,  -8 },
	{  10, -12, -26, -16,   6,  12, -18, -32,  11, -32,  -3, -18, -14,   6,   0, -32, -16, -17, -28,   4, -32, -32, -32,  -8, -32, -32, -32, -32,  -9, -20, -19, -32,  10 },
	{  14,  -3,   6,  -5,   4,  -1,  -6, -18,   1, -32,  -5,  -2,   0,   7,   4, -32,   0, -16, -13,   0, -32, -32, -22, -31, -32, -32, -24,   1,  -5, -32, -23,  -6,  -3 },
	{  -9,  -9,   1,  -4,   0,   2, -11,   0,  -4,  -2,   2,   6,   2,   5,  -8, -10,  -1,   4,   8, -22, -16,  -4,  -4,  -2,  -3, -11, -32, -32, -32, -22,  -7,   1,   0 },
	{ -13, -16, -12, -17,   2, -13, -32, -13, -29, -32,  -2,  -3,  -2,   2, -10, -21, -13,   4,   5, -32, -14, -24,  -7, -16,  -8, -32, -32, -32, -32, -32, -18, -19, -15 },
	{  11, -27,  -8, -23, -30,   1, -19, -16,   8, -32, -13,   2, -22,  -6,  12, -32,   5,  -2,   0,   6, -32, -24, -11, -30, -32, -32, -32, -32, -28, -12, -26, -32,  -1 },
	{  10, -19, -21, -13, -16,   8,  -7, -22,  10, -32,  -6,  -4, -20,  -6,   7, -23, -32,  -1, -15,   1, -24, -28, -32, -21, -18, -32, -32,  -4,   7, -17,   0,   1,   6 },
	{   9, -13, -23, -23, -32,   9, -32, -32,   8, -32, -10, -12,  -6,   2,   8,  -5, -14,  -3, -21,   2, -23, -26, -19, -20, -32, -32, -32,   0,  -9, -11, -17,  -8,   7 },
	{  10, -26, -19,  -9,  -3,   7, -23, -21,  10, -32,  -5, -24, -25,   2,  10, -32, -16,  -3,  -1,   2, -14, -25,  -7,  -9, -24, -16, -28,   5,  -3, -24, -11,  -1,   5 },
	{ -23,   3,   6,   2,   4,  -2,  -1,  -2,  -6,   2,   0,   5,   4,   3, -13,  -2,   5,   5,   5, -12, -13,  -7, -14,  -2,  -4, -13, -32, -32, -32, -20, -15,  -9,  -4 },
	{   6, -32, -32, -32, -32,   6, -32, -32,   3, -32, -11,   1, -31, -10,  14, -11,  13, -10, -12,   0, -32, -32, -23, -26, -30, -32, -32,  -4, -11, -18, -26,  -8,   4 },
	{  11, -15,  -7,  -7,  -6,   9,  -6, -18,   8, -32,  -5, -11,  -7,  -1,  10, -14, -11,  -7,  -1,   3, -21, -14, -21, -16, -10, -26, -32,   0,  -8, -13, -10,  -2,   7 },
	{   1, -12,  -2, -23,  -7,   2, -23, -32,   2, -32,   4,   3,  -3,  -1,   5,   3,  -8,   0,  12,  -2, -21, -12, -17,  -7, -16, -32, -15,  -7,   4, -21, -18,   7,   0 },
	{   7, -18,   3, -25, -12,   8, -32, -26,   5, -32,  -3,  -7, -15,  -2,   7, -12,   4,   1, -12,  -1, -28, -24, -18, -14, -32, -32, -29,  -1,   9, -21, -16,  -8,   6 },
	{  -7,   1,  -1,  -2,   5,  -3,   3,  -3,  -8,  -7,  -1,   2,   3,  -2, -16,   2,   0,   5,   4, -22, -18,  -5, -25,   3,   0,  -6, -32, -32, -32, -13,   2, -17,  -5 },
	{   8,  -8, -32, -18, -32,   9, -32, -32,  12, -32, -32,   2, -13, -32,   9, -32,   8, -10,  -4,   3,  -2, -32, -32,  -8, -19, -32, -32, -11, -19, -19, -20, -32,   7 },
	{   7, -32,   0, -17, -26,  -3, -32, -32,   3, -26, -32,  -6,  -8,   0,  13, -32,   1, -17, -12,   0, -32, -25, -32, -32, -32, -32, -32, -32, -13,  -8, -32, -32,  -5 },
	{   9, -32,  -8, -20, -13,  12, -32, -22,  14, -32,  -5, -32, -32, -12,   1, -32, -32, -20, -23,   4, -32, -22,  -8, -32, -22, -32, -32,   3, -32, -32, -23, -32,  10 },
	{  10, -32, -21, -32, -28,  12, -13, -32,  11, -32,   3, -11, -27,   7,  -5, -26, -17, -32,   1,   4, -32, -17, -32, -29,  -6, -32, -32, -32,  -2, -24, -32, -32,  10 },
	{   8, -32, -10, -32, -32,  10, -32, -32,   9, -32,   4,   4, -14,   1,   0, -13, -12, -32,  -2,   1, -32, -32, -27, -32, -16, -32, -32, -32,  12, -20, -25, -32,   8 },
	{  12, -32, -32, -32, -32,  14, -32, -32,  13, -32, -32, -32, -32,  -1, -16, -32, -19, -32, -32,   3, -32, -32, -32, -32, -32, -32, -32, -32,   0, -32, -32, -32,  12 },
	{ -28, -28, -28, -28, -28,  16, -28, -28, -28, -28, -28, -28, -28, -28, -28, -28, -28, -28, -28, -28, -28, -28, -28, -28, -28, -28, -28, -28, -28, -28, -28,  16,  14 },
	{ -32,  -2,   5,  -5,  -7,   5, -10,  -8, -17,   8,  -4,   0,   5,  -4, -32,  -2,  -4,   2,   3, -22, -32,   4, -25,  -7,   0, -17, -32, -32, -32, -32, -32, -11,   3 },
	{ -32, -10, -16, -17, -14,  -2, -30,  -6, -15, -32,  -3, -32,  -2,   5, -20, -32, -32,   6,  -5, -32, -12, -32,  -9, -16,  -5, -26, -32, -32, -32, -25,  -1,  -3,  -4 },
	{ -32,  -5,   1,  -6,   4, -32, -32, -13, -32,   6,   6,   8,   4,   8, -32,  -5,   5,  -3,  11, -32,  -3,  -9, -32, -32,  -3, -32, -32, -32, -32, -13, -32, -18, -32 },
	{ -19,   2, -17, -13,   2, -32,  -9,  -5, -21, -13,  -6, -10, -10,  -6, -32, -16,  -1,   4,   8, -32, -21, -15, -14,   3, -12,   1, -32, -32, -32, -21, -11, -17, -32 },
	{ -32, -16,  -3,  -9,  -1,   0,  -7,  -1, -17,  -8,  -7,   1,  -1,   1, -29, -12,  -9,  -2,   7, -32, -32,  -6, -15,  -6, -17,  -5, -32, -31, -32, -25,  -4, -15,  -2 },
	{ -13,  -4,  -1,  -4,   3,  -6,  -6,  -2, -16,   0,  -1,   6,   2,   8, -13,  -6,   7,   4,   6, -16, -16,  -9, -11,  -3,  -1,  -9, -32, -32, -32, -32, -18, -15, -32 },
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

static inline int
as_is_trail_punct_key(const struct as_key *k, int has_dot_pair)
{
	if (k->keycode == KEY_SLASH)
		return 1;
	if (k->shifted && (k->keycode == KEY_1 || k->keycode == KEY_7))
		return 1;
	if (!k->shifted && k->keycode == KEY_DOT && has_dot_pair)
		return 1;
	return 0;
}

static inline int
as_is_trail_punct(const struct as_key *buf, size_t len, size_t pos,
    size_t cur_word_len)
{
	size_t j;
	int has_dot_pair = 0;

	if (!cur_word_len)
		return 0;
	if ((pos + 1 < len && buf[pos + 1].keycode == KEY_DOT &&
	    !buf[pos + 1].is_space) ||
	    (pos > 0 && buf[pos - 1].keycode == KEY_DOT &&
	    !buf[pos - 1].is_space))
		has_dot_pair = 1;
	if (!as_is_trail_punct_key(&buf[pos], has_dot_pair))
		return 0;
	for (j = pos + 1; j < len && !buf[j].is_space; j++) {
		if (!as_is_trail_punct_key(&buf[j], has_dot_pair ||
		    buf[j - 1].keycode == KEY_DOT))
			return 0;
	}
	return 1;
}
static inline int
as_is_ru_cap_key(uint32_t keycode)
{
	return keycode == KEY_LEFTBRACE || keycode == KEY_SEMICOLON ||
	    keycode == KEY_APOSTROPHE || keycode == KEY_COMMA ||
	    keycode == KEY_DOT || keycode == KEY_GRAVE;
}

static inline int
as_is_code_or_symbol_key(uint32_t keycode, uint8_t shifted, uint32_t layout,
    int allow_ru_cap)
{
	if (keycode >= KEY_1 && keycode <= KEY_EQUAL)
		return 1;
	if (keycode == KEY_BACKSLASH)
		return 1;
	if (layout == AS_LAYOUT_US) {
		if (keycode == KEY_SLASH)
			return 1;
		if (shifted) {
			if (keycode == KEY_RIGHTBRACE)
				return 1;
			if (as_is_ru_cap_key(keycode))
				return !allow_ru_cap;
		}
	}
	return 0;
}

static inline int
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

static inline int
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

static inline int
as_is_en_vowel(int en)
{
	return en == 0 || en == 4 || en == 8 || en == 14 || en == 20 || en == 24;
}

static inline int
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

static inline int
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
	int en_need_start = 1;
	int allow_ru_cap;
	int us_open_punct;
	int skip_en;
	const struct as_keymap_entry *ent;

	for (i = 0; i < len; i++) {
		if (buf[i].is_space) {
			if (cur_word_len > 0) {
				if (w_has_lower && w_mid_upper)
					has_camel = 1;
				if (!en_need_start)
					en_score += prev_en >= 0 ?
					    as_en_end[prev_en] : -12;
				if (prev_ru >= 0)
					ru_score += as_ru_end[prev_ru];
			}
			word_count++;
			prev_en = -1;
			prev_ru = -1;
			en_need_start = 1;
			cur_word_len = 0;
			w_has_lower = 0;
			w_mid_upper = 0;
			continue;
		}
		if (as_is_trail_punct(buf, len, i, cur_word_len))
			continue;
		allow_ru_cap = (cur_word_len == 0 && i + 1 < len &&
		    !buf[i + 1].is_space);
		if (as_is_code_or_symbol_key(buf[i].keycode, buf[i].shifted,
		    active_layout, allow_ru_cap))
			return 0;

		ent = as_lookup_key(buf[i].keycode);
		if (!ent)
			return 0;

		letter_count++;
		cur_word_len++;

		if (buf[i].upper) {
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

		us_open_punct = (active_layout == AS_LAYOUT_US &&
		    buf[i].shifted && cur_word_len == 1 &&
		    as_is_ru_cap_key(ent->keycode));

		if (!us_open_punct) {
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
		}

		if (cur_word_len == 1 &&
		    (ent->ru == 26 || ent->ru == 27 || ent->ru == 28))
			hard_en = 1;
		if (prev_ru >= 0 && as_ru_impossible_pair(prev_ru, ent->ru))
			hard_en = 1;

		skip_en = us_open_punct ||
		    (!buf[i].shifted &&
		    (((active_layout == AS_LAYOUT_US || cur_word_len > 5) &&
		    cur_word_len > 3 &&
		    (ent->keycode == KEY_COMMA ||
		    ent->keycode == KEY_DOT) &&
		    (i + 1 == len || buf[i + 1].is_space)) ||
		    (cur_word_len > 1 && ent->keycode == KEY_APOSTROPHE &&
		    as_is_en_contraction(buf, len, i))));

		if (!skip_en) {
			if (en_need_start) {
				en_score += ent->en >= 0 ?
				    as_en_start[ent->en] : -12;
				en_need_start = 0;
			} else if (prev_en >= 0 && ent->en >= 0) {
				en_score += as_en_bigram[prev_en][ent->en];
			} else {
				en_score -= 12;
			}
			prev_en = ent->en;
		}

		if (cur_word_len == 1) {
			if (ent->ru >= 0)
				ru_score += as_ru_start[ent->ru];
		} else if (prev_ru >= 0 && ent->ru >= 0) {
			ru_score += as_ru_bigram[prev_ru][ent->ru];
		}

		prev_ru = ent->ru;
	}

	if (cur_word_len > 0) {
		if (w_has_lower && w_mid_upper)
			has_camel = 1;
		if (!en_need_start)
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

static inline int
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
		(KEY_O << 8) | KEY_K, (KEY_A << 8) | KEY_M,
		(KEY_G << 8) | KEY_O, (KEY_B << 8) | KEY_Y,
		(KEY_H << 8) | KEY_I
	};
	static const uint16_t ru_pairs[] = {
		(KEY_Y << 8) | KEY_F, (KEY_Y << 8) | KEY_J,
		(KEY_J << 8) | KEY_N, (KEY_J << 8) | KEY_Y,
		(KEY_T << 8) | KEY_Q, (KEY_B << 8) | KEY_V,
		(KEY_N << 8) | KEY_F, (KEY_N << 8) | KEY_T,
		(KEY_Y << 8) | KEY_B, (KEY_N << 8) | KEY_S,
		(KEY_L << 8) | KEY_J, (KEY_G << 8) | KEY_J,
		(KEY_C << 8) | KEY_J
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

static inline int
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
		if (s.words == 1 && s.letters <= 5 && !s.has_en_vowel &&
		    !(buf[0].shifted && as_is_ru_cap_key(buf[0].keycode))) {
			if (!s.has_ru_vowel || s.ru < (s.letters == 4 ? 10 : 0))
				return 0;
			return (s.ru - s.en) >=
			    (s.letters == 3 ? margin + 14 : margin + 8);
		}
		if (s.words == 1 && s.ru < 0 &&
		    (s.ru - s.en) < (s.ru < -10 ? 48 : margin - s.ru))
			return 0;
		return (s.ru - s.en) >= margin;
	}

	if (s.hard_ru)
		return 0;
	if (s.hard_en && s.letters >= 2)
		return 1;
	if (s.words == 1 && s.letters >= 3 && !s.has_ru_vowel &&
	    s.has_en_vowel && s.en >= 6)
		return 1;
	if (s.words == 1 && s.letters == 2 && len == 2)
		return as_allow_two_letter(buf, active_layout);
	if (s.words == 1 && s.letters <= 2)
		return 0;
	if (s.words == 1 && s.en < 0 &&
	    (s.en - s.ru) < (s.en < -10 ? 48 : margin - s.en))
		return 0;
	return (s.en - s.ru) >= margin;
}

static inline int
as_word_favors_active(const struct as_key *buf, size_t len, uint32_t active_layout)
{
	struct as_slice_score s;

	if (!len)
		return 0;
	if (!as_score_slice(buf, len, active_layout, &s))
		return 1;
	if (active_layout == AS_LAYOUT_US)
		return s.hard_en || (s.letters >= 2 && s.en > s.ru);
	return s.hard_ru || (s.letters >= 2 && s.ru > s.en);
}

static inline int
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

static inline void
autoswitch_reset(struct autoswitch_state *as)
{
	as->len = 0;
	as->word_count = 0;
	as->overflowed = 0;
}

static inline uint32_t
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

static inline int
autoswitch_excl_has(const struct autoswitch_state *as, uint32_t h)
{
	size_t i;

	for (i = 0; i < as->excl_len; i++) {
		if (as->excl[i] == h)
			return 1;
	}
	return 0;
}

static inline int
autoswitch_excl_add(struct autoswitch_state *as, uint32_t h)
{
	uint32_t *next;
	size_t cap;

	if (!h || autoswitch_excl_has(as, h))
		return 0;
	if (as->excl_len >= as->excl_cap) {
		cap = as->excl_cap ? as->excl_cap * 2 : 64;
		next = realloc(as->excl, cap * sizeof(*next));
		if (!next)
			return 0;
		as->excl = next;
		as->excl_cap = cap;
	}
	as->excl[as->excl_len++] = h;
	return 1;
}

static inline int
autoswitch_excl_remove(struct autoswitch_state *as, uint32_t h)
{
	size_t i;

	for (i = 0; i < as->excl_len; i++) {
		if (as->excl[i] == h) {
			as->excl[i] = as->excl[--as->excl_len];
			return 1;
		}
	}
	return 0;
}

static inline void
autoswitch_free(struct autoswitch_state *as)
{
	free(as->excl);
	as->excl = NULL;
	as->excl_len = 0;
	as->excl_cap = 0;
}

static inline void
autoswitch_record_revert(struct autoswitch_state *as)
{
	uint32_t h;

	if (!as->last_switch.valid || !as->last_switch.token_len)
		return;
	h = as_hash_token(as->last_switch.keys, as->last_switch.token_len,
	    as->last_switch.orig_layout);
	autoswitch_excl_add(as, h);
}

static inline void
autoswitch_clear_revert(struct autoswitch_state *as)
{
	as->last_switch.valid = 0;
	as->last_switch.len = 0;
	as->last_switch.token_len = 0;
	as->last_switch.tail_len = 0;
	as->last_switch.tail_spaces = 0;
	as->last_switch.reverted = 0;
}

static inline void
autoswitch_pop_backspace(struct autoswitch_state *as)
{
	as->last_word_len = 0;
	if (as->last_switch.valid) {
		if (as->last_switch.tail_len > 0) {
			as->last_switch.tail_len--;
			if (as->last_switch.tail[as->last_switch.tail_len].is_space &&
			    as->last_switch.tail_spaces > 0)
				as->last_switch.tail_spaces--;
		} else {
			autoswitch_clear_revert(as);
		}
	}
	if (as->overflowed)
		return;
	if (!as->len || as->keys[as->len - 1].is_space) {
		autoswitch_reset(as);
		return;
	}
	as->len--;
}

static inline void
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

static inline void
autoswitch_push_char(struct autoswitch_state *as, uint32_t keycode,
    uint8_t shifted, uint8_t upper, uint32_t layout)
{
	as->last_word_len = 0;
	if (as->last_switch.valid) {
		if (as->last_switch.tail_len < AS_MAX_KEYS) {
			as->last_switch.tail[as->last_switch.tail_len].keycode =
			    keycode;
			as->last_switch.tail[as->last_switch.tail_len].shifted =
			    shifted;
			as->last_switch.tail[as->last_switch.tail_len].upper =
			    upper;
			as->last_switch.tail[as->last_switch.tail_len].is_space = 0;
			as->last_switch.tail_len++;
		} else {
			autoswitch_clear_revert(as);
		}
	}
	if (as->len > 0 && as->layout != layout)
		autoswitch_reset(as);
	if (as->overflowed)
		return;
	if (as->len >= AS_MAX_KEYS) {
		if (as->word_count >= 2)
			autoswitch_shift_first_word(as);
		if (as->len >= AS_MAX_KEYS) {
			autoswitch_reset(as);
			as->overflowed = 1;
			return;
		}
	}
	if (!as->len) {
		as->layout = layout;
		as->word_count = 1;
	}
	as->keys[as->len].keycode = keycode;
	as->keys[as->len].shifted = shifted;
	as->keys[as->len].upper = upper;
	as->keys[as->len].is_space = 0;
	as->len++;
}

static inline int
autoswitch_on_boundary(struct autoswitch_state *as, uint32_t boundary_keycode, uint8_t shifted, uint32_t layout)
{
	size_t i;
	size_t sp;
	size_t w2_len;
	const struct as_key *w2;
	int do_flip = 0;

	if (as->overflowed || !as->len || as->layout != layout) {
		autoswitch_clear_revert(as);
		as->last_word_len = 0;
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

	if (do_flip &&
	    autoswitch_excl_has(as, as_hash_token(as->keys, as->len, layout)))
		do_flip = 0;

	if (do_flip) {
		as->last_switch.valid = 1;
		as->last_switch.orig_layout = layout;
		as->last_switch.len = as->len + 1;
		as->last_switch.token_len = as->len;
		as->last_switch.tail_len = 0;
		as->last_switch.tail_spaces = 0;
		as->last_switch.reverted = 0;
		for (i = 0; i < as->len; i++)
			as->last_switch.keys[i] = as->keys[i];
		as->last_switch.keys[as->len].keycode = boundary_keycode;
		as->last_switch.keys[as->len].shifted = shifted;
		as->last_switch.keys[as->len].upper = 0;
		as->last_switch.keys[as->len].is_space =
		    (boundary_keycode == KEY_SPACE);
		as->last_word_len = 0;
		autoswitch_reset(as);
		return 1;
	}

	if (as->last_switch.valid) {
		if (boundary_keycode == KEY_ENTER ||
		    as->last_switch.tail_spaces >= 1 ||
		    as->last_switch.tail_len >= AS_MAX_KEYS) {
			autoswitch_clear_revert(as);
		} else {
			as->last_switch.tail[as->last_switch.tail_len].keycode =
			    boundary_keycode;
			as->last_switch.tail[as->last_switch.tail_len].shifted =
			    shifted;
			as->last_switch.tail[as->last_switch.tail_len].upper = 0;
			as->last_switch.tail[as->last_switch.tail_len].is_space = 1;
			as->last_switch.tail_len++;
			as->last_switch.tail_spaces++;
		}
	}

	if (boundary_keycode == KEY_SPACE && as->len + 1 < AS_MAX_KEYS &&
	    !(as->word_count == 1 &&
	    as_word_clearly_valid(as->keys, as->len, layout))) {
		if (as->word_count >= 2)
			autoswitch_shift_first_word(as);
		as->keys[as->len].keycode = KEY_SPACE;
		as->keys[as->len].shifted = shifted;
		as->keys[as->len].upper = 0;
		as->keys[as->len].is_space = 1;
		as->len++;
		as->word_count = 2;
		as->last_word_len = 0;
	} else {
		if (boundary_keycode == KEY_SPACE && as->len + 1 <= AS_MAX_KEYS) {
			for (i = 0; i < as->len; i++)
				as->last_word[i] = as->keys[i];
			as->last_word[as->len].keycode = KEY_SPACE;
			as->last_word[as->len].shifted = shifted;
			as->last_word[as->len].upper = 0;
			as->last_word[as->len].is_space = 1;
			as->last_word_len = as->len + 1;
			as->last_word_layout = layout;
		} else {
			as->last_word_len = 0;
		}
		autoswitch_reset(as);
	}
	return 0;
}

static inline int
autoswitch_f11(struct autoswitch_state *as, uint32_t cur_layout,
    struct autoswitch_f11_op *op)
{
	const struct as_key *src;
	const struct as_key *cand;
	const struct as_key *w2;
	struct as_slice_score s12;
	struct as_slice_score s2;
	size_t src_len;
	size_t tok_len;
	size_t sp;
	size_t w2_len;
	size_t cand_len;
	size_t cand_tok;
	size_t i;
	uint8_t wc;
	uint32_t h;
	int ok12;
	int ok2;
	int d12;
	int d2;

	if (as->last_switch.valid) {
		as->last_switch.reverted ^= 1;
		op->bs_count = as->last_switch.len + as->last_switch.tail_len;
		op->target_layout = as->last_switch.reverted ?
		    as->last_switch.orig_layout :
		    (as->last_switch.orig_layout ^ 1);
		op->keys = as->last_switch.keys;
		op->len = as->last_switch.len;
		op->tail = as->last_switch.tail;
		op->tail_len = as->last_switch.tail_len;
		h = as_hash_token(as->last_switch.keys,
		    as->last_switch.token_len, as->last_switch.orig_layout);
		op->excl_changed = as->last_switch.reverted ?
		    autoswitch_excl_add(as, h) :
		    autoswitch_excl_remove(as, h);
		as->last_word_len = 0;
		autoswitch_reset(as);
		return 1;
	}

	if (as->len > 0 && as->layout == cur_layout) {
		src = as->keys;
		src_len = as->len;
		wc = as->word_count;
	} else if (as->last_word_len > 0 && as->last_word_layout == cur_layout) {
		src = as->last_word;
		src_len = as->last_word_len;
		wc = 1;
	} else {
		return 0;
	}

	tok_len = src_len;
	if (tok_len > 0 && src[tok_len - 1].is_space)
		tok_len--;
	if (!tok_len)
		return 0;

	cand = src;
	cand_len = src_len;
	cand_tok = tok_len;

	if (wc >= 2) {
		sp = 0;
		while (sp < tok_len && !src[sp].is_space)
			sp++;
		if (sp < tok_len) {
			w2 = src + sp + 1;
			w2_len = tok_len - (sp + 1);
			if (w2_len > 0) {
				ok12 = as_score_slice(src, tok_len, cur_layout,
				    &s12);
				ok2 = as_score_slice(w2, w2_len, cur_layout,
				    &s2);
				d12 = cur_layout == AS_LAYOUT_US ?
				    (s12.ru - s12.en) : (s12.en - s12.ru);
				d2 = cur_layout == AS_LAYOUT_US ?
				    (s2.ru - s2.en) : (s2.en - s2.ru);
				if (!ok12 || (ok2 && d2 >= d12)) {
					cand = w2;
					cand_len = src_len - (sp + 1);
					cand_tok = w2_len;
				}
			}
		}
	}

	for (i = 0; i < cand_len; i++)
		as->last_switch.keys[i] = cand[i];
	as->last_switch.valid = 1;
	as->last_switch.reverted = 0;
	as->last_switch.orig_layout = cur_layout;
	as->last_switch.len = cand_len;
	as->last_switch.token_len = cand_tok;
	as->last_switch.tail_len = 0;
	as->last_switch.tail_spaces = 0;

	h = as_hash_token(as->last_switch.keys, cand_tok, cur_layout);
	op->excl_changed = autoswitch_excl_remove(as, h);
	op->bs_count = cand_len;
	op->target_layout = cur_layout ^ 1;
	op->keys = as->last_switch.keys;
	op->len = cand_len;
	op->tail = as->last_switch.tail;
	op->tail_len = 0;
	as->last_word_len = 0;
	autoswitch_reset(as);
	return 1;
}
