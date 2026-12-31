/*
 * Partida salva no formato do original: 629 inteiros de 32 bits, na ordem de
 * legacy/advent.c. Não guarda o sorteio nem as visitas ao local 140.
 */
#include "advent/game.h"
#include "advent/world.h"

/* Percorre os campos na ordem do arquivo; cond e as visitas têm 140 posições */
#define SAVED_FIELDS(ONE, MANY, COND)                                         \
	ONE(turns) ONE(loc) ONE(oldloc) ONE(oldloc2) ONE(newloc)              \
	COND()                                                                \
	MANY(place, ADV_MAXOBJ) MANY(fixed, ADV_MAXOBJ)                       \
	MANY(visited, ADV_MAXLOC) MANY(prop, ADV_MAXOBJ)                      \
	ONE(tally) ONE(tally2) ONE(limit) ONE(lmwarn) ONE(wzdark)             \
	ONE(closing) ONE(closed) ONE(holding) ONE(detail) ONE(knfloc)         \
	ONE(clock1) ONE(clock2) ONE(panic)                                    \
	MANY(dloc, ADV_DWARVES) ONE(dflag)                                    \
	MANY(dseen, ADV_DWARVES) MANY(odloc, ADV_DWARVES)                     \
	ONE(daltloc) ONE(dkill) ONE(chloc) ONE(chloc2) ONE(bonus)             \
	ONE(numdie) ONE(object1) ONE(gaveup) ONE(foobar)

static unsigned char *put32(unsigned char *p, int32_t value)
{
	uint32_t u = (uint32_t)value;
	int i;

	for (i = 0; i < 4; ++i)
		*p++ = (unsigned char)(u >> (8 * i));
	return p;
}

static int32_t get32(const unsigned char **p)
{
	uint32_t u = 0;
	int i;

	for (i = 0; i < 4; ++i)
		u |= (uint32_t)*(*p)++ << (8 * i);
	return u <= INT32_MAX ? (int32_t)u : -(int32_t)(UINT32_MAX - u) - 1;
}

void adv_export(const struct adv_game *g, unsigned char out[ADV_SAVE_SIZE])
{
	unsigned char *p = out;
	int i;

#define ONE(f) p = put32(p, g->f);
#define MANY(f, n) for (i = 0; i < (n); ++i) p = put32(p, g->f[i]);
#define COND() for (i = 0; i < ADV_MAXLOC; ++i) p = put32(p, adv_cond[i]);
	SAVED_FIELDS(ONE, MANY, COND)
#undef ONE
#undef MANY
#undef COND
}

static int within(int v, int lo, int hi)
{
	return v >= lo && v <= hi;
}

/* Recusa o que levaria as regras para fora das tabelas ou a um laço sem fim. */
static int valid(const struct adv_game *g)
{
	const int huge = 1000000000;
	int i;

#define X(f) if (!within(g->f, -huge, huge)) return 0;
	ADV_SCALARS(X)
#undef X
#define X(f, n) for (i = 0; i < (n); ++i) if (!within(g->f[i], -huge, huge)) return 0;
	ADV_ARRAYS(X)
#undef X
	if (!within(g->loc, 1, ADV_MAXLOC) || adv_cond[g->loc] == 2 ||
	    !within(g->newloc, 0, ADV_MAXLOC) ||
	    !within(g->oldloc, 0, ADV_MAXLOC) ||
	    !within(g->oldloc2, 0, ADV_MAXLOC) ||
	    !within(g->chloc, 1, ADV_MAXLOC) ||
	    !within(g->chloc2, 1, ADV_MAXLOC) ||
	    !within(g->daltloc, 1, ADV_MAXLOC) ||
	    !within(g->numdie, 0, ADV_MAXDIE - 1) ||
	    !within(g->prop[BOTTLE], -3, 2))
		return 0;
	for (i = 0; i < ADV_MAXOBJ; ++i)
		if (!within(g->place[i], -1, ADV_MAXLOC) ||
		    !within(g->fixed[i], -1, ADV_MAXLOC))
			return 0;
	for (i = 0; i < ADV_DWARVES; ++i)
		if (!within(g->dloc[i], 0, ADV_MAXLOC) ||
		    !within(g->odloc[i], 0, ADV_MAXLOC))
			return 0;
	return 1;
}

int adv_import(struct adv_game *g, const unsigned char *data, size_t size)
{
	struct adv_game n = *g; /* o que o arquivo não traz fica como está */
	const unsigned char *p = data;
	int i, cond_ok = 1;

	if (size != ADV_SAVE_SIZE)
		return 0;
#define ONE(f) n.f = get32(&p);
#define MANY(f, count) for (i = 0; i < (count); ++i) n.f[i] = get32(&p);
/* a tabela de locais é fixa, e serve para reconhecer o arquivo */
#define COND() for (i = 0; i < ADV_MAXLOC; ++i) cond_ok &= get32(&p) == adv_cond[i];
	SAVED_FIELDS(ONE, MANY, COND)
#undef ONE
#undef MANY
#undef COND
	n.visited[ADV_MAXLOC] = 0;
	if (!cond_ok || !valid(&n))
		return 0;
	*g = n;
	return 1;
}
