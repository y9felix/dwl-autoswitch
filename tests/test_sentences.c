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

struct scr_stats {
	int total_words;
	int wrong_words;
	int en_total;
	int ru_total;
	int en_wrong;
	int ru_wrong;
	int switches;
	int shown;
};

struct scr_sent {
	struct autoswitch_state as;
	uint32_t layout;
	int prev_wrong;
	int prev_is_ru;
	char prev_word[64];
};

static void
adjust_wrong(struct scr_stats *st, int is_ru, int delta)
{
	st->wrong_words += delta;
	if (is_ru)
		st->ru_wrong += delta;
	else
		st->en_wrong += delta;
}

static void
run_word(struct scr_stats *st, struct scr_sent *sn, const char *word, int is_ru)
{
	struct as_key kbuf[AS_MAX_KEYS];
	size_t len;
	size_t i;

	len = encode_word(word, is_ru, kbuf);
	if (!len)
		return;
	st->total_words++;
	if (is_ru)
		st->ru_total++;
	else
		st->en_total++;

	for (i = 0; i < len; i++)
		autoswitch_push_char(&sn->as, kbuf[i].keycode, 0, 0, sn->layout);
	if (autoswitch_on_boundary(&sn->as, KEY_SPACE, 0, sn->layout)) {
		st->switches++;
		sn->layout ^= 1;
		if (sn->as.last_switch.len > len + 1)
			adjust_wrong(st, sn->prev_is_ru, sn->prev_wrong ? -1 : 1);
	}
	if ((is_ru && sn->layout != AS_LAYOUT_RU) || (!is_ru && sn->layout != AS_LAYOUT_US)) {
		adjust_wrong(st, is_ru, 1);
		sn->prev_wrong = 1;
		if (st->shown < 15) {
			printf("  miss: '%s' (true=%s, out=%s, prev='%s')\n", word, is_ru ? "RU" : "EN", sn->layout == AS_LAYOUT_RU ? "RU" : "EN", sn->prev_word);
			st->shown++;
		}
	} else {
		sn->prev_wrong = 0;
	}
	sn->prev_is_ru = is_ru;
	strcpy(sn->prev_word, word);
}

static void
run_sentence(struct scr_stats *st, int nen, int nru)
{
	struct scr_sent sn;
	int w;
	int is_ru;
	const char *word;

	memset(&sn, 0, sizeof(sn));
	sn.layout = AS_LAYOUT_US;
	for (w = 0; w < 25; w++) {
		is_ru = rand() % 2;
		word = is_ru ? ru[rand() % nru] : en[rand() % nen];
		run_word(st, &sn, word, is_ru);
	}
}

int
main(int argc, char **argv)
{
	const char *en_path = "tests/words/en_1000.txt";
	const char *ru_path = "tests/words/ru_1000.txt";
	struct scr_stats st;
	int nen;
	int nru;
	int s;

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

	memset(&st, 0, sizeof(st));
	srand(42);
	for (s = 0; s < 50; s++)
		run_sentence(&st, nen, nru);

	printf("\nScrambled 50x25 sentences (%d words): %d wrong (%.1f%%)\n", st.total_words, st.wrong_words, 100.0 * st.wrong_words / st.total_words);
	printf("  EN wrong: %d/%d (%.1f%%)\n", st.en_wrong, st.en_total, 100.0 * st.en_wrong / st.en_total);
	printf("  RU wrong: %d/%d (%.1f%%)\n", st.ru_wrong, st.ru_total, 100.0 * st.ru_wrong / st.ru_total);
	printf("  Total auto-switches: %d\n", st.switches);
	return 0;
}
