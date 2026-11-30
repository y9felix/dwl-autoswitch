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

static char en[1000][64];
static char ru[1000][64];

int
main(int argc, char **argv)
{
	const char *en_path = "tests/words/en_1000.txt";
	const char *ru_path = "tests/words/ru_1000.txt";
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
				autoswitch_push_char(&as, kbuf[i].keycode, 0, 0, layout);
			flipped = autoswitch_on_boundary(&as, KEY_SPACE, 0, layout);
			if (flipped) {
				switches++;
				layout ^= 1;
				if (as.last_switch.len > len + 1) {
					if (prev_wrong) {
						wrong_words--;
						if (prev_is_ru)
							ru_wrong--;
						else
							en_wrong--;
					} else {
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
