uint32_t en_char_to_kc(unsigned char c);
uint32_t ru_utf8_to_kc(const unsigned char *p, size_t *adv);
size_t encode_word(const char *w, int is_ru, struct as_key *out);
int load_words(const char *path, char words[1000][64]);
