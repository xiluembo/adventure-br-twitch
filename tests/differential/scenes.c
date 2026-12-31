#include "scenes.h"

#include "advent/world.h"

static struct adv_rng rng;

void pick_seed(unsigned seed) { adv_rng_seed(&rng, seed); }
int pick(int n) { return adv_rng_next(&rng) % n; }

int pick_place(void)
{
	int loc;

	do
		loc = 1 + pick(ADV_MAXLOC);
	while (adv_cond[loc] == 2);
	return loc;
}

const char *pick_word(int type)
{
	for (;;) {
		const struct adv_word *w = &adv_vocab[pick(adv_vocab_size)];

		if (w->code / 1000 == type && w->code != 2000 + SUSPEND)
			return w->text;
	}
}

/* Mantém o que é da conversa em andamento e recomeça o resto */
static void fresh(struct adv_game *g, int loc)
{
	struct adv_game n;

	adv_init(&n);
	adv_setup(&n, g->fixes, g->seed);
	n.pending = g->pending;
	n.limit = 330;
	n.loc = n.newloc = n.oldloc = n.oldloc2 = loc;
	adv_rng_seed(&n.rng, (uint32_t)pick(1 << 30));
	*g = n;
}

static void hold(struct adv_game *g, int obj)
{
	if (g->place[obj] != -1) {
		g->place[obj] = -1;
		++g->holding;
	}
	if (g->prop[obj] < 0)
		g->prop[obj] = 0;
}

void scene_fixed(struct adv_game *g, int scene, int loc)
{
	fresh(g, loc);
	g->oldloc = pick_place();
	g->oldloc2 = pick_place();
	g->turns = 10;
	if (scene != SCENE_DARK) {
		hold(g, LAMP);
		g->prop[LAMP] = 1;
	}
	switch (scene) {
	case SCENE_EMERALD:
		g->place[LAMP] = loc;
		g->holding = 0;
		hold(g, EMERALD);
		break;
	case SCENE_BEAR:
		hold(g, BEAR);
		g->fixed[BEAR] = 0;
		g->prop[BEAR] = 2;
		g->prop[TROLL] = pick(3);
		break;
	case SCENE_OPENED:
		hold(g, KEYS);
		g->prop[GRATE] = g->prop[FISSURE] = g->prop[DOOR] = 1;
		g->prop[PLANT] = 4;
		g->prop[PLANT2] = 2;
		g->place[SNAKE] = 0;
		g->prop[SNAKE] = -1;
		g->prop[DRAGON] = 2;
		g->prop[TROLL] = 1;
		break;
	case SCENE_CLOSING:
		g->closing = 1;
		g->tally = 0;
		g->clock1 = -1;
		g->clock2 = 1 + pick(20);
		break;
	case SCENE_REPOSITORY:
		g->closing = g->closed = 1;
		g->tally = 0;
		g->clock1 = -1;
		g->clock2 = -5;
		g->place[ROD2] = pick(2) ? loc : -1;
		g->prop[ROD2] = 0;
		if (g->place[ROD2] == -1)
			++g->holding;
		break;
	}
}

void scene_random(struct adv_game *g)
{
	int loc = pick_place(), i;

	fresh(g, loc);
	g->oldloc = pick_place();
	g->oldloc2 = pick_place();
	g->turns = pick(500);
	for (i = 1; i <= ADV_NAMED; ++i) {
		int states = adv_object_states[i] > 0 ? adv_object_states[i] : 1;

		switch (pick(12)) {
		case 0: case 1:
			g->place[i] = loc;
			break;
		case 2: case 3:
			hold(g, i);
			break;
		case 4:
			g->place[i] = 0;
			break;
		case 5:
			g->place[i] = pick(ADV_MAXLOC + 1);
			break;
		}
		if (pick(6) == 0)
			g->fixed[i] = pick(3) ? pick(2) - 1 : loc;
		if (pick(3) == 0)
			g->prop[i] = i >= FIRST_TREASURE && !pick(3) ? -1 : pick(states);
	}
	g->prop[BOTTLE] = pick(3);
	if (pick(2)) {
		hold(g, LAMP);
		g->prop[LAMP] = 1;
	}
	if (pick(3) == 0) {
		g->dflag = pick(5);
		for (i = 1; i < ADV_DWARVES; ++i) {
			const int where[] = { 0, loc, 15 + pick(106), 114 };

			g->dloc[i] = where[pick(4)];
			g->odloc[i] = where[pick(4)];
			g->dseen[i] = pick(3) == 0;
		}
	}
	g->knfloc = pick(4) ? 0 : pick(2) ? -1 : loc;
	g->limit = pick(3) ? 330 : pick(40) - 3;
	g->lmwarn = pick(2);
	g->tally = pick(4) ? pick(15) : 0;
	g->tally2 = pick(4) ? 0 : pick(4);
	/* Fechar com o jogador na superfície não acontece jogando, e faz o original
	 * girar para sempre: ver o teste "laco" em tests/unit. */
	if (loc >= 9 && pick(4) == 0) {
		g->closing = 1;
		g->clock1 = -1;
		g->clock2 = 1 + pick(10);
		g->panic = pick(2);
		if (pick(2)) {
			g->closed = 1;
			g->clock2 = -1 - pick(10);
			for (i = 1; i <= ADV_NAMED; ++i)
				if (g->prop[i] >= 0 && pick(2))
					g->prop[i] = -1 - g->prop[i];
		}
	} else if (pick(3) == 0) {
		g->clock1 = 1 + pick(3);
	}
	g->foobar = pick(3) ? 0 : pick(9) - 4;
	g->numdie = pick(3);
	g->detail = pick(5);
	g->wzdark = pick(2);
	g->object1 = -pick(2);
	for (i = 1; i <= ADV_MAXLOC; ++i)
		g->visited[i] = pick(2);
}
