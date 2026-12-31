/* Instantâneos, hash do estado e partidas salvas, nos dois formatos. */
#include <string.h>

#include "advent/game.h"
#include "advent/world.h"

/*
 * Formato do original: 629 inteiros de 32 bits, na ordem de legacy/advent.c. Não
 * guarda as regras, o sorteio nem as visitas ao local 140.
 *
 * Percorre os campos na ordem do arquivo; cond e as visitas têm 140 posições.
 */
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

void adv_export_legacy(const struct adv_game *g,
		       unsigned char out[ADV_LEGACY_SAVE_SIZE])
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

/*
 * Recusa o que levaria as regras para fora das tabelas ou a um laço sem fim. standing:
 * o jogador está parado num local, e não no meio de um turno.
 */
static int valid(const struct adv_game *g, int standing)
{
	const int huge = 1000000000;
	int i;

#define X(f) if (!within(g->f, -huge, huge)) return 0;
	ADV_SCALARS(X)
#undef X
#define X(f, n) for (i = 0; i < (n); ++i) if (!within(g->f[i], -huge, huge)) return 0;
	ADV_ARRAYS(X)
#undef X
	if (!within(g->loc, standing, ADV_MAXLOC) ||
	    (standing && adv_cond[g->loc] == 2) ||
	    !within(g->newloc, 0, ADV_MAXLOC) ||
	    !within(g->oldloc, 0, ADV_MAXLOC) ||
	    !within(g->oldloc2, 0, ADV_MAXLOC) ||
	    !within(g->chloc, 1, ADV_MAXLOC) ||
	    !within(g->chloc2, 1, ADV_MAXLOC) ||
	    !within(g->daltloc, 1, ADV_MAXLOC) ||
	    !within(g->numdie, 0, standing ? ADV_MAXDIE - 1 : ADV_MAXDIE) ||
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

/* ---- instantâneo ---------------------------------------------------------- */

#define SNAPSHOT_VERSION 1

static const unsigned char magic[8] = { 'A', 'D', 'V', 'E', 'N', 'T', 'B', 'R' };

/* FNV-1a de 64 bits */
static uint64_t checksum(const unsigned char *p, size_t n)
{
	uint64_t h = 14695981039346656037u;

	while (n--)
		h = (h ^ *p++) * 1099511628211u;
	return h;
}

/* Percorre os campos na ordem do arquivo. WORD: texto de tamanho fixo */
#define SNAPSHOT_FIELDS(ONE, MANY, WORD)                                      \
	ADV_SCALARS(ONE)                                                      \
	ADV_ARRAYS(MANY)                                                      \
	for (i = 0; i < ADV_MAXTRAV; ++i) {                                   \
		ONE(travel[i].dest) ONE(travel[i].verb) ONE(travel[i].cond)   \
	}                                                                     \
	WORD(word1) WORD(word2)                                               \
	MANY(rng.r, 31) ONE(rng.pos) ONE(rng.draws)                           \
	ONE(pending) ONE(question) ONE(resume) ONE(listed) ONE(end) ONE(error)

void adv_snapshot(const struct adv_game *g, unsigned char out[ADV_SNAPSHOT_SIZE])
{
	unsigned char *p = out;
	uint64_t sum;
	int i;

	memset(out, 0, ADV_SNAPSHOT_SIZE);
	memcpy(p, magic, sizeof(magic));
	p = put32(p + sizeof(magic), SNAPSHOT_VERSION);
	p = put32(p, (int32_t)g->fixes);
	p = put32(p, (int32_t)g->seed);
#define ONE(f) p = put32(p, (int32_t)g->f);
#define MANY(f, n) for (i = 0; i < (n); ++i) p = put32(p, (int32_t)g->f[i]);
#define WORD(f) memcpy(p, g->f, strlen(g->f)); p += ADV_WORDSIZE;
	SNAPSHOT_FIELDS(ONE, MANY, WORD)
#undef ONE
#undef MANY
#undef WORD
	sum = checksum(out, (size_t)(p - out));
	p = put32(p, (int32_t)(uint32_t)sum);
	put32(p, (int32_t)(uint32_t)(sum >> 32));
}

uint64_t adv_state_hash(const struct adv_game *g)
{
	unsigned char data[ADV_SNAPSHOT_SIZE];

	adv_snapshot(g, data);
	return checksum(data, sizeof(data) - 8);
}

/* O que a soma não garante, porque ela pode ter sido refeita à mão */
static int valid_request(const struct adv_game *g)
{
	int asking = g->pending == ADV_WAIT_YESNO;
	int i;

	for (i = 0; i < ADV_MAXTRAV; ++i)
		if (!within(g->travel[i].dest, -1, 1000) ||
		    !within(g->travel[i].verb, 0, 1000) ||
		    !within(g->travel[i].cond, 0, 799))
			return 0;
	return g->travel[ADV_MAXTRAV - 1].dest <= 0 &&
	       within(g->rng.pos, 0, 30) &&
	       within(g->pending, ADV_NOT_STARTED, ADV_OVER) &&
	       within(g->question, asking ? ADV_Q_INSTRUCTIONS : ADV_Q_NONE,
		      asking ? ADV_Q_OYSTER : ADV_Q_NONE) &&
	       within(g->resume, ADV_NEXT_TURN, ADV_FIRST_TURN) &&
	       within(g->listed, 0, 10000) &&
	       within(g->end, ADV_RUNNING, ADV_END_ERROR) &&
	       (g->pending == ADV_OVER) == (g->end != ADV_RUNNING);
}

enum adv_restore_result adv_restore(struct adv_game *g, const unsigned char *data,
				    size_t size)
{
	const unsigned char *p = data;
	struct adv_game n;
	uint64_t sum;
	uint32_t low;
	int i;

	if (size < sizeof(magic) + 8 || memcmp(p, magic, sizeof(magic)) != 0)
		return ADV_RESTORE_UNKNOWN;
	p += sizeof(magic);
	memset(&n, 0, sizeof(n));
	i = get32(&p);
	n.fixes = (uint32_t)get32(&p);
	if (i > SNAPSHOT_VERSION || (i == SNAPSHOT_VERSION && n.fixes & ~ADV_RULES_FIXED))
		return ADV_RESTORE_NEWER;
	if (i != SNAPSHOT_VERSION || size != ADV_SNAPSHOT_SIZE)
		return ADV_RESTORE_DAMAGED;
	n.seed = (uint32_t)get32(&p);
#define ONE(f) n.f = get32(&p);
#define MANY(f, count) for (i = 0; i < (count); ++i) n.f[i] = get32(&p);
#define WORD(f) memcpy(n.f, p, ADV_WORDSIZE - 1); p += ADV_WORDSIZE;
	SNAPSHOT_FIELDS(ONE, MANY, WORD)
#undef ONE
#undef MANY
#undef WORD
	sum = checksum(data, (size_t)(p - data));
	low = (uint32_t)get32(&p);
	if (low != (uint32_t)sum || (uint32_t)get32(&p) != (uint32_t)(sum >> 32))
		return ADV_RESTORE_DAMAGED;
	if (!valid(&n, n.pending == ADV_WAIT_COMMAND) || !valid_request(&n))
		return ADV_RESTORE_DAMAGED;
	*g = n;
	return ADV_RESTORE_OK;
}

typedef char save_max_is_enough[ADV_SNAPSHOT_SIZE <= ADV_SAVE_MAX ? 1 : -1];

/* ---- partida salva ------------------------------------------------------- */

static enum adv_restore_result import_snapshot(struct adv_game *g,
					       const unsigned char *data, size_t size)
{
	struct adv_game n;
	enum adv_restore_result r = adv_restore(&n, data, size);

	if (r != ADV_RESTORE_OK)
		return r;
	/* só o que foi salvo pelo jogador, com "suspend" */
	if (n.end != ADV_END_SAVED || !valid(&n, 1))
		return ADV_RESTORE_DAMAGED;
	n.pending = g->pending;
	n.end = ADV_RUNNING;
	n.resume = ADV_NEXT_TURN; /* com "-r", não sorteia de novo a semente */
	*g = n;
	return ADV_RESTORE_OK;
}

enum adv_restore_result adv_import(struct adv_game *g, const unsigned char *data,
				   size_t size)
{
	struct adv_game n = *g; /* o que o arquivo não traz fica como está */
	const unsigned char *p = data;
	int i, cond_ok = 1;

	if (size >= sizeof(magic) && memcmp(data, magic, sizeof(magic)) == 0)
		return import_snapshot(g, data, size);
	if (size != ADV_LEGACY_SAVE_SIZE)
		return ADV_RESTORE_UNKNOWN;
#define ONE(f) n.f = get32(&p);
#define MANY(f, count) for (i = 0; i < (count); ++i) n.f[i] = get32(&p);
/* a tabela de locais é fixa, e serve para reconhecer o arquivo */
#define COND() for (i = 0; i < ADV_MAXLOC; ++i) cond_ok &= get32(&p) == adv_cond[i];
	SAVED_FIELDS(ONE, MANY, COND)
#undef ONE
#undef MANY
#undef COND
	n.visited[ADV_MAXLOC] = 0;
	if (!cond_ok)
		return ADV_RESTORE_UNKNOWN;
	if (!valid(&n, 1))
		return ADV_RESTORE_DAMAGED;
	if (n.fixes >> ADV_FIX_B02 & 1) { /* conserta o que o original trocou */
		n.fixed[SPICES] = 0;
		n.fixed[CHAIN] = n.prop[CHAIN] == 0 || n.place[CHAIN] == -1 ? 0 : -1;
	}
	*g = n;
	return ADV_RESTORE_OK;
}
