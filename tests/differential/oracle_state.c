/* Só este arquivo vê os cabeçalhos do original e os do núcleo ao mesmo tempo. */
#include <stdarg.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "advent.h"
#include "advdec.h"
#include "oracle.h"
#include "oracle_state.h"

extern const char *adventtxt1[], *adventtxt2[], *adventtxt3[], *adventtxt4[];

void oracle_state_clean(void)
{
	memset(travel, 0, sizeof(struct trav) * 256);
	object1 = verb = object = motion = 0;
	word1[0] = word2[0] = '\0';
}

void oracle_state_set(const struct adv_game *g)
{
	int i;

#define X(f) f = g->f;
	ADV_SCALARS(X)
#undef X
#define X(f, n) for (i = 0; i < (n); ++i) f[i] = g->f[i];
	ADV_ARRAYS(X)
#undef X
	for (i = 0; i < ADV_MAXTRAV; ++i) {
		travel[i].tdest = g->travel[i].dest;
		travel[i].tverb = g->travel[i].verb;
		travel[i].tcond = g->travel[i].cond;
	}
	memcpy(word1, g->word1, ADV_WORDSIZE);
	memcpy(word2, g->word2, ADV_WORDSIZE);
	*oracle_rng() = g->rng;
}

struct report {
	char  *msg;
	size_t size, len;
	int    count;
};

static void differ(struct report *r, const char *fmt, ...)
{
	va_list ap;

	++r->count;
	if (r->len + 1 >= r->size)
		return;
	va_start(ap, fmt);
	r->len += (size_t)vsnprintf(r->msg + r->len, r->size - r->len, fmt, ap);
	va_end(ap);
	if (r->len >= r->size)
		r->len = r->size - 1;
}

int oracle_state_equal(const struct adv_game *g, char *msg, size_t size)
{
	struct report r;
	int i;

	r.msg = msg;
	r.size = size;
	r.len = 0;
	r.count = 0;
#define X(f) \
	if (f != g->f) \
		differ(&r, "  %s: original %d, núcleo %d\n", #f, f, (int)g->f);
	ADV_SCALARS(X)
#undef X
#define X(f, n) \
	for (i = 0; i < (n); ++i) \
		if (f[i] != g->f[i]) \
			differ(&r, "  %s[%d]: original %d, núcleo %d\n", #f, i, \
			       f[i], (int)g->f[i]);
	ADV_ARRAYS(X)
#undef X
	for (i = 0; i < 256; ++i) {
		struct adv_trav t = { 0, 0, 0 };

		if (i < ADV_MAXTRAV)
			t = g->travel[i];
		if (travel[i].tdest != t.dest || travel[i].tverb != t.verb ||
		    travel[i].tcond != t.cond)
			differ(&r, "  travel[%d]: original %d %d %d, núcleo %d %d %d\n",
			       i, travel[i].tdest, travel[i].tverb, travel[i].tcond,
			       (int)t.dest, (int)t.verb, (int)t.cond);
	}
	if (strcmp(word1, g->word1) != 0 || strcmp(word2, g->word2) != 0)
		differ(&r, "  palavras: original [%s] [%s], núcleo [%s] [%s]\n",
		       word1, word2, g->word1, g->word2);
	if (memcmp(oracle_rng(), &g->rng, sizeof(g->rng)) != 0)
		differ(&r, "  sorteio: original %u, núcleo %u\n",
		       (unsigned)oracle_rng()->draws, (unsigned)g->rng.draws);
	return r.count == 0;
}

/* ---- tabelas ------------------------------------------------------------- */

/* As constantes de world.h colidem com as macros de advent.h */
extern const struct adv_trav *const adv_map[];
extern const int adv_cond[], adv_actmsg[], adv_object_states[], adv_vocab_size;
extern int adv_vocab_code(const char *word, int min);
extern const struct adv_word { const char *text; int code; } adv_vocab[];

static int bad;

static void check(int ok, const char *what, int i, int j)
{
	if (!ok) {
		printf("difere: %s %d.%d\n", what, i, j);
		++bad;
	}
}

static int same(const char *a, const char *b)
{
	return a && b && strcmp(a, b) == 0;
}

int oracle_tables_diff(const struct adv_text *text)
{
	int i, j;

	bad = 0;
	initplay();

	for (i = 1; i <= ADV_MAXLOC; ++i) {
		const char *s = cave[i - 1];

		for (j = 0; *s; ++j) {
			long v = strtol(s, (char **)&s, 10);

			++s;
			check(adv_map[i][j].dest == v / 1000000 &&
			      adv_map[i][j].verb == v / 1000 % 1000 &&
			      adv_map[i][j].cond == v % 1000, "mapa", i, j);
		}
		check(adv_map[i][j].dest == -1 && j < ADV_MAXTRAV, "mapa", i, j);
		/* uma passagem forçada nunca deixa o jogador parado nela */
		if (adv_cond[i] == 2)
			check(adv_map[i][j - 1].verb == 1 &&
			      adv_map[i][j - 1].cond == 0, "passagem", i, j);
		check(adv_cond[i] == cond[i], "cond", i, 0);
		check(same(text->place_long[i], adventtxt1[i - 1]), "loc longa", i, 0);
		check(same(text->place_short[i], adventtxt2[i - 1]), "loc curta", i, 0);
	}

	check(adv_vocab_size == MAXWC, "vocabulário", adv_vocab_size, MAXWC);
	for (i = 0; i < MAXWC; ++i)
		check(same(adv_vocab[i].text, wc[i].aword) &&
		      adv_vocab[i].code == wc[i].acode, "palavra", i, 0);
	for (i = 0; i < MAXWC; ++i)
		for (j = 0; j < 4; ++j)
			check(adv_vocab_code(wc[i].aword, 1000 * j) ==
			      vocab(wc[i].aword, 1000 * j), "código", i, j);
	for (i = 0; i < 32; ++i)
		check(adv_actmsg[i] == actmsg[i], "actmsg", i, 0);
	for (i = 1; i <= ADV_MAXMSG; ++i)
		check(same(text->message[i], adventtxt4[i - 1]), "mensagem", i, 0);

	/* remonta o texto do objeto com os separadores do original */
	for (i = 1; i <= ADV_NAMED; ++i) {
		char whole[1024];
		int n;

		if (!adventtxt3[i - 1]) {
			check(adv_object_states[i] == -1, "objeto", i, 0);
			continue;
		}
		n = snprintf(whole, sizeof(whole), "/%s", text->object_name[i]);
		for (j = 0; j < adv_object_states[i]; ++j)
			n += snprintf(whole + n, sizeof(whole) - (size_t)n, "/%s",
				      text->object[i][j]);
		snprintf(whole + n, sizeof(whole) - (size_t)n, "/\n");
		check(same(whole, adventtxt3[i - 1]), "objeto", i, 0);
	}
	return bad;
}
