/* Anões e pirata, como em legacy/turn.c. A ordem dos sorteios importa. */
#include "vm.h"

#define PIRATE (ADV_DWARVES - 1)

/* Perto da pirâmide ou da esmeralda, o pirata deixa a pirâmide em paz. */
static int spares(const struct adv_game *g, int obj)
{
	return obj == PYRAMID && (g->newloc == g->place[PYRAMID] ||
				  g->newloc == g->place[EMERALD]);
}

static void pirate_leaves(struct adv_game *g)
{
	g->dloc[PIRATE] = g->chloc;
	g->odloc[PIRATE] = g->chloc;
	g->dseen[PIRATE] = 0;
}

static void dopirate(struct vm *v)
{
	struct adv_game *g = v->g;
	int j, near = 0;

	if (g->newloc == g->chloc || g->prop[CHEST] >= 0)
		return;

	for (j = FIRST_TREASURE; j <= LAST_TREASURE; ++j) {
		if (spares(g, j))
			continue;
		if (adv_toting(g, j))
			break;
		if (adv_here(g, j)) /* loc ainda é o local anterior (P07) */
			++near;
	}

	if (j <= LAST_TREASURE) {
		adv_emit(v, ADV_EV_PIRATE_STOLE, 0, 0, 0);
		adv_rspeak(v, 128);
		if (g->place[MESSAGE] == 0)
			adv_move(g, CHEST, g->chloc);
		adv_move(g, MESSAGE, g->chloc2);
		for (j = FIRST_TREASURE; j <= LAST_TREASURE; ++j) {
			if (spares(g, j))
				continue;
			if ((j == SPICES || j == CHAIN) && adv_at(g, j))
				adv_fix(v, ADV_FIX_B02); /* fixed[j] pode ser outro */
			if (adv_at(g, j) && g->fixed[j] == 0)
				adv_carry(g, j);
			if (adv_toting(g, j))
				adv_drop(g, j, g->chloc);
		}
		pirate_leaves(g);
		return;
	}

	if (g->tally == g->tally2 + 1 && near == 0 && g->place[CHEST] == 0 &&
	    adv_here(g, LAMP) && g->prop[LAMP] == 1) {
		adv_emit(v, ADV_EV_PIRATE_HID_CHEST, 0, 0, 0);
		adv_rspeak(v, 186);
		adv_move(g, CHEST, g->chloc);
		adv_move(g, MESSAGE, g->chloc2);
		pirate_leaves(g);
		return;
	}
	if (g->odloc[PIRATE] != g->dloc[PIRATE] && adv_pct(g, 20)) {
		adv_emit(v, ADV_EV_PIRATE_NOISE, 0, 0, 0);
		adv_rspeak(v, 127);
	}
}

/* Os anões aparecem: até dois somem, e o primeiro atira um machado. */
static void first_meeting(struct vm *v)
{
	struct adv_game *g = v->g;
	int i;

	++g->dflag;
	for (i = 1; i < 3; ++i)
		if (adv_pct(g, 50))
			g->dloc[adv_rng_next(&g->rng) % 5 + 1] = 0;
	for (i = 1; i < PIRATE; ++i) {
		if (g->dloc[i] == g->newloc)
			g->dloc[i] = g->daltloc;
		g->odloc[i] = g->dloc[i];
	}
	adv_emit(v, ADV_EV_DWARF_FIRST, 0, 0, 0);
	adv_rspeak(v, 3);
	adv_drop(g, AXE, g->newloc);
}

void adv_dwarves(struct vm *v)
{
	struct adv_game *g = v->g;
	int i, j = 0, k, try, present = 0, attack = 0, stick = 0;

	if (g->newloc == 0 || adv_forced(g->newloc) || adv_nopirat(v, g->newloc))
		return;
	if (!g->dflag) {
		if (g->newloc > 15)
			++g->dflag;
		return;
	}
	if (g->dflag == 1) {
		if (g->newloc >= 15 && !adv_pct(g, 95))
			first_meeting(v);
		return;
	}

	for (i = 1; i < ADV_DWARVES; ++i) {
		if (g->dloc[i] == 0)
			continue;
		/* sorteia um local qualquer: não seguem as passagens */
		for (try = 1; try < 20; ++try) {
			j = adv_rng_next(&g->rng) % 106 + 15;
			if (j != g->odloc[i] && j != g->dloc[i] &&
			    !(i == PIRATE && adv_nopirat(v, j)))
				break;
		}
		g->odloc[i] = g->dloc[i];
		g->dloc[i] = j;
		g->dseen[i] = (g->dseen[i] && g->newloc >= 15) ||
			      g->dloc[i] == g->newloc || g->odloc[i] == g->newloc;
		if (!g->dseen[i])
			continue;
		g->dloc[i] = g->newloc;
		if (i == PIRATE) {
			dopirate(v);
			continue;
		}
		++present;
		if (g->odloc[i] == g->dloc[i]) {
			++attack;
			if (g->knfloc >= 0)
				g->knfloc = g->newloc;
			if (adv_rng_next(&g->rng) % 1000 < 95 * (g->dflag - 2))
				++stick;
		}
	}

	if (present == 0)
		return;
	adv_emit(v, ADV_EV_DWARF_NEAR, present, 0, 0);
	if (present > 1)
		adv_phrase(v, ADV_PHRASE_DWARVES, present, NULL);
	else
		adv_rspeak(v, 4);
	if (attack == 0)
		return;
	adv_emit(v, ADV_EV_DWARF_ATTACK, attack, stick, 0);
	if (g->dflag == 2)
		++g->dflag;
	if (attack > 1) {
		adv_phrase(v, ADV_PHRASE_KNIVES, attack, NULL);
		k = 6;
	} else {
		adv_rspeak(v, 5);
		k = 52;
	}
	if (stick <= 1) {
		adv_rspeak(v, stick + k);
		if (stick == 0)
			return;
	} else {
		adv_phrase(v, ADV_PHRASE_KNIVES_HIT, stick, NULL);
	}
	g->oldloc2 = g->newloc;
	adv_death(v, ADV_AFTER_DWARVES, ADV_DEATH_KNIFE);
}
