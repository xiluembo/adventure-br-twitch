/* Movimento do jogador, como em legacy/turn.c. */
#include <string.h>

#include "vm.h"

/*
 * Carrega as saídas de um local. O que passa do fim da nova lista permanece da
 * anterior, e goback() lê essa sobra (A03).
 */
static void gettrav(struct vm *v, int loc)
{
	int i;

	if (loc <= 0 || loc > ADV_MAXLOC)
		adv_bug(v, 42);
	if (loc == ADV_MAXLOC && !adv_fix(v, ADV_FIX_A01)) /* a máquina de vendas */
		adv_bug(v, 42);
	for (i = 0; adv_map[loc][i].dest != -1; ++i)
		v->g->travel[i] = adv_map[loc][i];
	v->g->travel[i].dest = -1; /* os outros campos ficam como estavam */
}

/* O movimento não leva a lugar nenhum. */
static void badmove(struct vm *v)
{
	const struct adv_game *g = v->g;
	int m = g->motion;
	int msg = 12;

	if (m >= 43 && m <= 50)
		msg = 9;
	if (m == 29 || m == 30)
		msg = 9;
	if (m == 7 || m == 36 || m == 37)
		msg = 10;
	if (m == 11 || m == 19)
		msg = 11;
	if (g->verb == FIND || g->verb == INVENTORY)
		msg = 59;
	if (m == 62 || m == 65)
		msg = 42;
	if (m == 17)
		msg = 80;
	adv_rspeak(v, msg);
}

static void spcmove(struct vm *v, int rdest)
{
	struct adv_game *g = v->g;

	switch (rdest - 300) {
	case 1: /* passagem estreita da sala da esmeralda */
		if (!g->holding || (g->holding == 1 && adv_toting(g, EMERALD)))
			g->newloc = (99 + 100) - g->loc;
		else
			adv_rspeak(v, 117);
		break;
	case 2: /* palavra mágica com a esmeralda na mão */
		adv_drop(g, EMERALD, g->loc);
		break;
	case 3: /* ponte do troll */
		if (g->prop[TROLL] == 1) {
			adv_pspeak(v, TROLL, 1);
			g->prop[TROLL] = 0;
			adv_move(g, TROLL2, 0);
			adv_move(g, TROLL2 + ADV_MAXOBJ, 0);
			adv_move(g, TROLL, 117);
			adv_move(g, TROLL + ADV_MAXOBJ, 122);
			g->newloc = g->loc;
			break;
		}
		g->newloc = g->loc == 117 ? 122 : 117;
		if (g->prop[TROLL] == 0)
			++g->prop[TROLL];
		if (!adv_toting(g, BEAR))
			return;
		adv_rspeak(v, 162);
		g->prop[CHASM] = 1;
		g->prop[TROLL] = 2;
		adv_drop(g, BEAR, g->newloc);
		g->fixed[BEAR] = -1;
		g->prop[BEAR] = 3;
		if (g->prop[SPICES] < 0)
			++g->tally2;
		g->oldloc2 = g->newloc;
		adv_death(v, ADV_NEXT_TURN, ADV_DEATH_BRIDGE);
	default:
		adv_bug(v, 38);
	}
}

static void dotrav(struct vm *v)
{
	struct adv_game *g = v->g;
	int chance, k, rdest = 0;
	int moved = 0, hit = 0;

	g->newloc = g->loc;
	chance = adv_rng_next(&g->rng) % 100;

	/* Depois da primeira saída que serve, tenta as seguintes sem olhar a
	 * palavra, até que uma condição seja atendida. */
	for (k = 0; g->travel[k].dest >= 0 && !moved; ++k) {
		int cond = g->travel[k].cond;
		int obj = cond % 100;

		rdest = g->travel[k].dest;
		if (g->travel[k].verb != 1 && g->travel[k].verb != g->motion && !hit)
			continue;
		hit = 1;
		switch (cond / 100) {
		case 0:
			moved = cond == 0 || chance < cond;
			break;
		case 1:
			moved = obj == 0 || adv_toting(g, obj);
			break;
		case 2:
			moved = adv_toting(g, obj) || adv_at(g, obj);
			break;
		case 3:
		case 4:
		case 5:
		case 7:
			moved = g->prop[obj] != cond / 100 - 3;
			break;
		default:
			adv_bug(v, 37);
		}
	}
	if (!moved)
		badmove(v);
	else if (rdest > 500)
		adv_rspeak(v, rdest - 500);
	else if (rdest > 300)
		spcmove(v, rdest);
	else
		g->newloc = rdest;
}

/*
 * A saída que leva de volta, ou -1. Prefere, nesta ordem: direta; direta com
 * condição, que dotrav() confere depois; por um local de passagem.
 */
static int way_back(int loc, int want)
{
	const struct adv_trav *t = adv_map[loc];
	int k, maybe = -1, through = -1;

	for (k = 0; t[k].dest != -1; ++k) {
		if (t[k].dest == want) {
			if (!t[k].cond)
				return k;
			if (maybe < 0)
				maybe = k;
		} else if (adv_forced(t[k].dest) &&
			   adv_map[t[k].dest][0].dest == want) {
			through = k;
		}
	}
	return maybe >= 0 ? maybe : through;
}

/*
 * "back". Preserva os defeitos do original (A03): só a primeira saída do local
 * atual é restaurada depois de consultar a tabela de um vizinho, e um número de
 * local acaba usado como posição na tabela.
 */
static void goback(struct vm *v)
{
	struct adv_game *g = v->g;
	struct adv_trav first;
	int k, k2 = 0, want;

	want = adv_forced(g->oldloc) ? g->oldloc2 : g->oldloc;
	g->oldloc2 = g->oldloc;
	g->oldloc = g->loc;
	if (want == g->loc) {
		adv_rspeak(v, 91);
		return;
	}
	if (adv_fix(v, ADV_FIX_A03)) {
		k = way_back(g->loc, want);
		if (k < 0) {
			adv_rspeak(v, 140);
		} else {
			g->motion = g->travel[k].verb;
			dotrav(v);
		}
		return;
	}
	first = g->travel[0];
	for (k = 0; g->travel[k].dest != -1; ++k) {
		int next = g->travel[k].dest;

		if (g->travel[k].cond)
			continue;
		if (next == want) {
			g->motion = g->travel[k].verb;
			dotrav(v);
			return;
		}
		k2 = k;
		gettrav(v, next);
		if (adv_forced(next) && g->travel[0].dest == want)
			k2 = next;
		g->travel[0] = first;
	}
	if (k2) {
		g->motion = k2 < ADV_MAXTRAV ? g->travel[k2].verb : 0;
		dotrav(v);
	} else {
		adv_rspeak(v, 140);
	}
}

void adv_domove(struct vm *v)
{
	struct adv_game *g = v->g;

	gettrav(v, g->loc);
	switch (g->motion) {
	case NULLX:
		break;
	case BACK:
		goback(v);
		break;
	case LOOK: /* o "local 0" faz o turno seguinte descrever tudo de novo */
		if (g->detail++ < 3)
			adv_rspeak(v, 15);
		g->wzdark = 0;
		g->visited[g->loc] = 0;
		g->newloc = g->loc;
		g->loc = 0;
		v->looking = 1;
		break;
	case CAVE:
		adv_rspeak(v, g->loc < 8 ? 57 : 58);
		break;
	default:
		g->oldloc2 = g->oldloc;
		g->oldloc = g->loc;
		dotrav(v);
	}
}
