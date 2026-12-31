/* Ações sem objeto, como em legacy/itverb.c. */
#include "vm.h"

static void ivtake(struct vm *v)
{
	struct adv_game *g = v->g;
	int i, only = 0;

	for (i = 1; i < ADV_MAXOBJ; ++i) {
		if (g->place[i] != g->loc)
			continue;
		if (only) {
			adv_needobj(v);
			return;
		}
		only = i;
	}
	if (!only || (adv_dcheck(g) && g->dflag >= 2)) {
		adv_needobj(v);
		return;
	}
	g->object = only;
	adv_vtake(v);
}

static void ivopen(struct vm *v)
{
	struct adv_game *g = v->g;

	if (adv_here(g, CLAM))
		g->object = CLAM;
	if (adv_here(g, OYSTER))
		g->object = OYSTER;
	if (adv_at(g, DOOR))
		g->object = DOOR;
	if (adv_at(g, GRATE))
		g->object = GRATE;
	if (adv_here(g, CHAIN)) {
		if (g->object != 0) {
			adv_needobj(v);
			return;
		}
		g->object = CHAIN;
	}
	if (g->object == 0)
		adv_rspeak(v, 28);
	else
		adv_vopen(v);
}

/* Aceita um alvo; o segundo torna o pedido ambíguo. */
static void addobj(struct adv_game *g, int obj)
{
	if (g->object1 != 0)
		return;
	if (g->object != 0)
		g->object1 = -1;
	else
		g->object = obj;
}

static void ivkill(struct vm *v)
{
	struct adv_game *g = v->g;

	g->object1 = 0;
	if (adv_dcheck(g) && g->dflag >= 2)
		g->object = DWARF;
	if (adv_here(g, SNAKE))
		addobj(g, SNAKE);
	if (adv_at(g, DRAGON) && g->prop[DRAGON] == 0)
		addobj(g, DRAGON);
	if (adv_at(g, TROLL))
		addobj(g, TROLL);
	if (adv_here(g, BEAR) && g->prop[BEAR] == 0)
		addobj(g, BEAR);
	if (g->object1 != 0) {
		adv_needobj(v);
		return;
	}
	if (g->object != 0) {
		adv_vkill(v);
		return;
	}
	if (adv_here(g, BIRD) && g->verb != THROW)
		g->object = BIRD;
	if (adv_here(g, CLAM) || adv_here(g, OYSTER))
		addobj(g, CLAM);
	if (g->object1 != 0)
		adv_needobj(v);
	else
		adv_vkill(v);
}

/* "fee", "fie", "foe", "foo", nesta ordem, em comandos seguidos */
static void ivfoo(struct vm *v)
{
	struct adv_game *g = v->g;
	int k = adv_vocab_fixed(g->word1, 3000, g->fixes);

	if (k != adv_vocab_code(g->word1, 3000))
		adv_fix(v, ADV_FIX_B01);
	if (g->foobar != 1 - k) {
		adv_rspeak(v, g->foobar != 0 ? 151 : 42);
		return;
	}
	g->foobar = k;
	if (k != 4)
		return;

	g->foobar = 0;
	if (g->place[EGGS] == 92 || (adv_toting(g, EGGS) && g->loc == 92)) {
		adv_rspeak(v, 42);
		return;
	}
	if (g->place[EGGS] == 0 && g->place[TROLL] == 0 && g->prop[TROLL] == 0)
		g->prop[TROLL] = 1;
	k = adv_here(g, EGGS) ? 1 : g->loc == 92 ? 0 : 2;
	adv_move(g, EGGS, 92);
	adv_pspeak(v, EGGS, k);
}

/* "read" sozinho: o que houver para ler, se for uma coisa só */
static void ivread(struct vm *v)
{
	static const int readable[] = { MAGAZINE, TABLET, MESSAGE, OYSTER };
	struct adv_game *g = v->g;
	int i, only = 0, count = 0;

	for (i = 0; i < 4; ++i) {
		int obj = readable[i];

		if (!adv_here(g, obj) || (obj == OYSTER && !g->closed))
			continue;
		only = obj;
		++count;
	}
	if (count != 1 || adv_dark(g)) {
		adv_needobj(v);
		return;
	}
	g->object = only;
	adv_vread(v);
}

/* Verbos que o original aceita e não implementa (D02). Devolve 0 se não for um. */
static int unfinished(struct vm *v)
{
	switch (v->g->verb) {
	case READ:
		if (adv_fix(v, ADV_FIX_D02)) {
			ivread(v);
			return 1;
		}
		break;
	case BRIEF: /* o jogo já faz o que a mensagem promete */
		if (adv_fix(v, ADV_FIX_D02)) {
			adv_rspeak(v, 156);
			return 1;
		}
		break;
	case HOURS:
		if (adv_fix(v, ADV_FIX_D02)) {
			adv_phrase(v, ADV_PHRASE_HOURS, 0, NULL);
			return 1;
		}
		break;
	case LOG:
		if (adv_fix(v, ADV_FIX_D02)) {
			adv_rspeak(v, 13);
			return 1;
		}
		break;
	}
	return 0;
}

void adv_itverb(struct vm *v)
{
	struct adv_game *g = v->g;

	switch (g->verb) {
	case DROP:
	case SAY:
	case WAVE:
	case CALM:
	case RUB:
	case THROW:
	case FIND:
	case FEED:
	case BREAK:
	case WAKE:
		adv_needobj(v);
		break;
	case TAKE:
		ivtake(v);
		break;
	case OPEN:
	case LOCK:
		ivopen(v);
		break;
	case NOTHING:
		adv_rspeak(v, 54);
		break;
	case ON:
	case OFF:
	case POUR:
		adv_trverb(v);
		break;
	case WALK:
		adv_actspk(v, g->verb);
		break;
	case KILL:
		ivkill(v);
		break;
	case EAT:
		if (!adv_here(g, FOOD)) {
			adv_needobj(v);
			break;
		}
		g->object = FOOD;
		adv_veat(v);
		break;
	case DRINK:
		if (adv_liqloc(g->loc) != WATER && (adv_liq(g) != WATER || !adv_here(g, BOTTLE))) {
			adv_needobj(v);
			break;
		}
		g->object = WATER;
		adv_vdrink(v);
		break;
	case QUIT:
		adv_rspeak(v, 22);
		adv_ask(v, ADV_Q_QUIT, ADV_NEXT_TURN);
	case FILL:
		if (!adv_here(g, BOTTLE)) {
			adv_needobj(v);
			break;
		}
		g->object = BOTTLE;
		adv_vfill(v);
		break;
	case BLAST:
		adv_vblast(v);
		break;
	case SCORE:
		adv_score(v);
		break;
	case FOO:
		ivfoo(v);
		break;
	case SUSPEND:
		adv_finish(v, ADV_END_SAVED);
	case INVENTORY:
		adv_inventory(v);
		break;
	case LOAD:
		g->resume = ADV_NEXT_TURN;
		adv_wait_for(v, ADV_WAIT_LOAD);
	default:
		if (!unfinished(v))
			adv_phrase(v, ADV_PHRASE_NO_IVERB, 0, NULL);
	}
}
