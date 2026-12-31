/* Consultas e mudanças simples no mundo, como em legacy/database.c. */
#include "vm.h"

int adv_cond_at(int loc)
{
	return loc >= 0 && loc <= ADV_MAXLOC ? adv_cond[loc] : 0;
}

int adv_dark(const struct adv_game *g)
{
	return !(adv_cond_at(g->loc) & LIGHT) && (!g->prop[LAMP] || !adv_here(g, LAMP));
}

int adv_here(const struct adv_game *g, int obj)
{
	return g->place[obj] == g->loc || adv_toting(g, obj);
}

int adv_toting(const struct adv_game *g, int obj)
{
	return g->place[obj] == -1;
}

/* De qualquer dos lados de um objeto que ocupa dois locais */
int adv_at(const struct adv_game *g, int obj)
{
	return g->place[obj] == g->loc || g->fixed[obj] == g->loc;
}

/* O local só descreve uma passagem e empurra o jogador adiante? */
int adv_forced(int loc)
{
	return adv_cond_at(loc) == 2;
}

/*
 * O pirata não passa por aqui. No original, os becos 54, 56 e 58 trocaram de lugar
 * com os vizinhos (B08).
 */
int adv_nopirat(struct vm *v, int loc)
{
	int is = (adv_cond_at(loc) & NOPIRAT) != 0;

	if (loc >= 53 && loc <= 58 && adv_fix(v, ADV_FIX_B08))
		is = !is;
	return is;
}

int adv_pct(struct adv_game *g, int x)
{
	return adv_rng_next(&g->rng) % 100 < x;
}

/* obj + ADV_MAXOBJ é o segundo local do objeto */
void adv_move(struct adv_game *g, int obj, int where)
{
	int from = obj < ADV_MAXOBJ ? g->place[obj] : g->fixed[obj - ADV_MAXOBJ];

	if (from > 0 && from <= 300)
		adv_carry(g, obj);
	adv_drop(g, obj, where);
}

void adv_carry(struct adv_game *g, int obj)
{
	if (obj < ADV_MAXOBJ && g->place[obj] != -1) {
		g->place[obj] = -1;
		++g->holding;
	}
}

void adv_drop(struct adv_game *g, int obj, int where)
{
	if (obj < ADV_MAXOBJ) {
		if (g->place[obj] == -1)
			--g->holding;
		g->place[obj] = where;
	} else {
		g->fixed[obj - ADV_MAXOBJ] = where;
	}
}

/* Move e devolve o prop negado, usado no depósito final */
int adv_put(struct adv_game *g, int obj, int where, int pval)
{
	adv_move(g, obj, where);
	return -1 - pval;
}

/* Número de um anão presente, ou 0 */
int adv_dcheck(const struct adv_game *g)
{
	int i;

	for (i = 1; i < ADV_DWARVES - 1; ++i)
		if (g->dloc[i] == g->loc)
			return i;
	return 0;
}

/* 0: água; 1: nada; 2: óleo */
static int liquid(int n)
{
	return (1 - n) * WATER + (n >> 1) * (WATER + OIL);
}

/* Líquido na garrafa */
int adv_liq(const struct adv_game *g)
{
	int i = g->prop[BOTTLE], j = -1 - i;

	return liquid(i > j ? i : j);
}

int adv_liqloc(int loc)
{
	int c = adv_cond_at(loc);

	return liquid(c & LIQUID ? c & WATOIL : 1);
}
