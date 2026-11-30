#define _GNU_SOURCE

#include <linux/input-event-codes.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "autoswitch.h"
#include "words_common.h"

static uint32_t
en_key_from_ascii(unsigned char c, uint8_t *shifted)
{
	*shifted = 0;
	if (c >= 'A' && c <= 'Z') {
		*shifted = 1;
		c = (unsigned char)(c - 'A' + 'a');
	}
	if (c >= 'a' && c <= 'z')
		return en_char_to_kc(c);
	switch (c) {
	case '0': return KEY_0;
	case '1': return KEY_1;
	case '2': return KEY_2;
	case '3': return KEY_3;
	case '4': return KEY_4;
	case '5': return KEY_5;
	case '6': return KEY_6;
	case '7': return KEY_7;
	case '8': return KEY_8;
	case '9': return KEY_9;
	case '-': return KEY_MINUS;
	case '_':
		*shifted = 1;
		return KEY_MINUS;
	case '=': return KEY_EQUAL;
	case '.': return KEY_DOT;
	case ',': return KEY_COMMA;
	case '?':
		*shifted = 1;
		return KEY_SLASH;
	case '!':
		*shifted = 1;
		return KEY_1;
	case '\'': return KEY_APOSTROPHE;
	case '"':
		*shifted = 1;
		return KEY_APOSTROPHE;
	case ':':
		*shifted = 1;
		return KEY_SEMICOLON;
	case ';': return KEY_SEMICOLON;
	case '(':
		*shifted = 1;
		return KEY_9;
	case ')':
		*shifted = 1;
		return KEY_0;
	case '/': return KEY_SLASH;
	case ' ': return KEY_SPACE;
	default: return 0;
	}
}

static uint32_t
ru_key_from_utf8(const unsigned char *p, size_t *adv, uint8_t *shifted)
{
	unsigned char lo[2];
	uint32_t cp;

	*shifted = 0;
	if (p[0] < 0x80) {
		*adv = 1;
		switch (p[0]) {
		case ' ': return KEY_SPACE;
		case '.': return KEY_SLASH;
		case ',':
			*shifted = 1;
			return KEY_SLASH;
		case '?':
			*shifted = 1;
			return KEY_7;
		case '!':
			*shifted = 1;
			return KEY_1;
		case '-': return KEY_MINUS;
		case '"':
			*shifted = 1;
			return KEY_2;
		case ':':
			*shifted = 1;
			return KEY_6;
		case ';':
			*shifted = 1;
			return KEY_4;
		case '(':
			*shifted = 1;
			return KEY_9;
		case ')':
			*shifted = 1;
			return KEY_0;
		default: return 0;
		}
	}
	if ((p[0] & 0xE0) == 0xC0 && p[1]) {
		cp = ((uint32_t)(p[0] & 0x1F) << 6) | (uint32_t)(p[1] & 0x3F);
		*adv = 2;
	} else {
		*adv = 1;
		return 0;
	}
	if (cp >= 0x0410 && cp <= 0x042F) {
		*shifted = 1;
		cp += 0x20;
		lo[0] = (unsigned char)(0xC0 | (cp >> 6));
		lo[1] = (unsigned char)(0x80 | (cp & 0x3F));
		return ru_utf8_to_kc(lo, adv);
	}
	if (cp == 0x0401) {
		*shifted = 1;
		return KEY_GRAVE;
	}
	return ru_utf8_to_kc(p, adv);
}

static size_t
encode_slang(const char *w, int is_ru, struct as_key *out)
{
	size_t i = 0;
	size_t n = 0;
	size_t adv;
	uint8_t sh;
	uint32_t kc;

	while (w[i] && n < AS_MAX_KEYS) {
		if (is_ru) {
			kc = ru_key_from_utf8((const unsigned char *)w + i, &adv, &sh);
			i += adv;
		} else {
			kc = en_key_from_ascii((unsigned char)w[i], &sh);
			i++;
		}
		if (!kc)
			return 0;
		out[n].keycode = kc;
		out[n].shifted = sh;
		out[n].upper = sh;
		out[n].is_space = 0;
		n++;
	}
	return n;
}

struct zipf_stats {
	double tot_w;
	double tot_w2;
	double tot_w3;
	double fp_w;
	double fn_w;
	double fn_w2;
	double fn_w3;
	int tot_n;
	int fp_n;
	int fn_n;
};

static void
zipf_eval_word(struct zipf_stats *st, const char *word, double wt, int is_ru)
{
	struct as_key keys[AS_MAX_KEYS];
	size_t len;
	uint32_t same_l;
	uint32_t opp_l;

	len = encode_word(word, is_ru, keys);
	if (!len)
		return;
	same_l = is_ru ? AS_LAYOUT_RU : AS_LAYOUT_US;
	opp_l = is_ru ? AS_LAYOUT_US : AS_LAYOUT_RU;
	st->tot_n++;
	st->tot_w += wt;
	if (len >= 2)
		st->tot_w2 += wt;
	if (len >= 3)
		st->tot_w3 += wt;
	if (autoswitch_should_flip(keys, len, same_l)) {
		st->fp_n++;
		st->fp_w += wt;
	}
	if (!autoswitch_should_flip(keys, len, opp_l)) {
		st->fn_n++;
		st->fn_w += wt;
		if (len >= 2)
			st->fn_w2 += wt;
		if (len >= 3)
			st->fn_w3 += wt;
	}
}

static void
bench_zipf(const char *path, int is_ru)
{
	FILE *fp;
	char buf[128];
	char word[64];
	double wt;
	struct zipf_stats st;

	fp = fopen(path, "r");
	if (!fp) {
		fprintf(stderr, "cannot open %s\n", path);
		return;
	}
	memset(&st, 0, sizeof(st));
	while (fgets(buf, sizeof(buf), fp)) {
		if (sscanf(buf, "%63s %lf", word, &wt) != 2)
			continue;
		zipf_eval_word(&st, word, wt, is_ru);
	}
	fclose(fp);
	printf("  %s (n=%d): FP=%.2f%% (%d/%d) [Zipf %.2f%%], FN=%.2f%% [Zipf all=%.2f%%, len>=2=%.2f%%, len>=3=%.2f%%]\n", is_ru ? "RU" : "EN", st.tot_n, 100.0 * st.fp_n / st.tot_n, st.fp_n, st.tot_n, 100.0 * st.fp_w / st.tot_w, 100.0 * st.fn_n / st.tot_n, 100.0 * st.fn_w / st.tot_w, 100.0 * st.fn_w2 / st.tot_w2, 100.0 * st.fn_w3 / st.tot_w3);
}

struct sent_stats {
	int total;
	int right_fp;
	int w1;
	int w2;
	int w3p;
	int unrec;
	int post_fp;
	int sent_words;
	int sent_ok;
};

struct sent_pass {
	struct autoswitch_state as;
	uint32_t cur_l;
	uint32_t true_l;
	size_t cur_wk;
	int word_idx;
	int rec_at;
	int pass;
	int prev_ok;
};

static void
sent_on_boundary(struct sent_stats *st, struct sent_pass *p, uint32_t kc, uint8_t sh)
{
	p->word_idx++;
	if (autoswitch_on_boundary(&p->as, kc, sh, p->cur_l)) {
		p->cur_l ^= 1;
		if (!p->pass)
			st->right_fp++;
		else if (!p->rec_at)
			p->rec_at = p->word_idx;
		else
			st->post_fp++;
		if (p->pass && p->as.last_switch.len > p->cur_wk + 1)
			st->sent_ok += p->prev_ok ? -1 : 1;
	}
	if (p->pass) {
		st->sent_words++;
		p->prev_ok = (p->cur_l == p->true_l);
		if (p->prev_ok)
			st->sent_ok++;
	}
	p->cur_wk = 0;
}

static void
sent_run_pass(struct sent_stats *st, const char *line, size_t llen, int is_ru, int pass)
{
	struct sent_pass p;
	size_t i = 0;
	size_t adv;
	uint32_t kc;
	uint8_t sh;

	memset(&p, 0, sizeof(p));
	p.true_l = is_ru ? AS_LAYOUT_RU : AS_LAYOUT_US;
	p.cur_l = !pass ? p.true_l : (p.true_l ^ 1);
	p.pass = pass;
	p.prev_ok = 1;
	while (i < llen) {
		if (is_ru) {
			kc = ru_key_from_utf8((const unsigned char *)line + i, &adv, &sh);
			i += adv;
		} else {
			kc = en_key_from_ascii((unsigned char)line[i], &sh);
			i++;
		}
		if (!kc)
			continue;
		if (kc == KEY_SPACE) {
			sent_on_boundary(st, &p, kc, sh);
		} else {
			autoswitch_push_char(&p.as, kc, sh, sh, p.cur_l);
			p.cur_wk++;
		}
	}
	if (p.cur_wk > 0)
		sent_on_boundary(st, &p, KEY_ENTER, 0);
	if (pass) {
		if (!p.rec_at)
			st->unrec++;
		else if (p.rec_at == 1)
			st->w1++;
		else if (p.rec_at == 2)
			st->w2++;
		else
			st->w3p++;
	}
}

static void
bench_sentences(const char *path, int is_ru)
{
	FILE *fp;
	char line[256];
	struct sent_stats st;
	size_t llen;
	int pass;

	fp = fopen(path, "r");
	if (!fp) {
		fprintf(stderr, "cannot open %s\n", path);
		return;
	}
	memset(&st, 0, sizeof(st));
	while (fgets(line, sizeof(line), fp)) {
		llen = strlen(line);
		while (llen > 0 && (line[llen - 1] == '\n' || line[llen - 1] == '\r'))
			line[--llen] = '\0';
		if (!llen)
			continue;
		st.total++;
		for (pass = 0; pass < 2; pass++)
			sent_run_pass(&st, line, llen, is_ru, pass);
	}
	fclose(fp);
	printf("  %s sentences (%d): right-layout FPs=%d; wrong-start: w1=%d%%, w2=%d%%, w3+=%d%%, unrec=%d%%; post-rec FPs=%d, words ok=%.1f%%\n", is_ru ? "RU" : "EN", st.total, st.right_fp, (int)(100.0 * st.w1 / st.total + 0.5), (int)(100.0 * st.w2 / st.total + 0.5), (int)(100.0 * st.w3p / st.total + 0.5), (int)(100.0 * st.unrec / st.total + 0.5), st.post_fp, 100.0 * st.sent_ok / st.sent_words);
}

static int
sim_line_flips(const char *phrase, int is_ru, uint32_t layout)
{
	struct autoswitch_state as;
	size_t i = 0;
	size_t adv;
	uint32_t kc;
	uint8_t sh;

	memset(&as, 0, sizeof(as));
	while (phrase[i]) {
		if (is_ru) {
			kc = ru_key_from_utf8((const unsigned char *)phrase + i, &adv, &sh);
			i += adv;
		} else {
			kc = en_key_from_ascii((unsigned char)phrase[i], &sh);
			i++;
		}
		if (!kc)
			return -1;
		if (kc == KEY_SPACE) {
			if (autoswitch_on_boundary(&as, kc, sh, layout))
				return 1;
		} else {
			autoswitch_push_char(&as, kc, sh, sh, layout);
		}
	}
	return autoswitch_on_boundary(&as, KEY_ENTER, 0, layout);
}

struct slang_stats {
	int tot;
	int fp_cnt;
	int fn_tot;
	int fn_cnt;
};

static void
slang_eval_line(struct slang_stats *st, const char *tok, int is_ru)
{
	struct as_key keys[AS_MAX_KEYS];
	size_t klen;
	int got;

	got = sim_line_flips(tok, is_ru, is_ru ? AS_LAYOUT_RU : AS_LAYOUT_US);
	if (got < 0)
		return;
	st->tot++;
	if (got) {
		st->fp_cnt++;
		printf("    slang FP: '%s' (%s)\n", tok, is_ru ? "RU" : "EN");
	}
	if (!strchr(tok, ' ') && strlen(tok) >= 3) {
		klen = encode_slang(tok, is_ru, keys);
		if (klen >= 3) {
			st->fn_tot++;
			if (!autoswitch_should_flip(keys, klen, is_ru ? AS_LAYOUT_US : AS_LAYOUT_RU))
				st->fn_cnt++;
		}
	}
}

static void
bench_slang(const char *path)
{
	FILE *fp;
	char line[128];
	struct slang_stats st;
	size_t llen;

	fp = fopen(path, "r");
	if (!fp) {
		fprintf(stderr, "cannot open %s\n", path);
		return;
	}
	memset(&st, 0, sizeof(st));
	while (fgets(line, sizeof(line), fp)) {
		llen = strlen(line);
		while (llen > 0 && (line[llen - 1] == '\n' || line[llen - 1] == '\r'))
			line[--llen] = '\0';
		if (llen < 3 || (line[0] != 'E' && line[0] != 'R') || line[1] != ' ')
			continue;
		slang_eval_line(&st, line + 2, line[0] == 'R');
	}
	fclose(fp);
	printf("  Slang & CLI (%d entries): FP=%d/%d (%.1f%%); len>=3 wrong-layout FN=%d/%d (%.1f%%)\n", st.tot, st.fp_cnt, st.tot, 100.0 * st.fp_cnt / st.tot, st.fn_cnt, st.fn_tot, 100.0 * st.fn_cnt / st.fn_tot);
}

int
main(void)
{
	printf("=== Zipf Top-2000 Frequency Benchmark ===\n");
	bench_zipf("tests/words/en_zipf_2000.txt", 0);
	bench_zipf("tests/words/ru_zipf_2000.txt", 1);
	printf("\n=== Tatoeba Real Sentences ===\n");
	bench_sentences("tests/words/en_sents_100.txt", 0);
	bench_sentences("tests/words/ru_sents_100.txt", 1);
	printf("\n=== Dev/Chat Slang & CLI ===\n");
	bench_slang("tests/words/slang_dev.txt");
	return 0;
}
