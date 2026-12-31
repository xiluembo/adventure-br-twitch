/* Ações com objeto, como em legacy/verb.c. */
#include "vm.h"

/* O troll sai de cena, e fica só o aviso de que ele foi embora. */
static void troll_leaves(struct adv_game *g)
{
	adv_move(g, TROLL, 0);
	adv_move(g, TROLL + ADV_MAXOBJ, 0);
	adv_move(g, TROLL2, 117);
	adv_move(g, TROLL2 + ADV_MAXOBJ, 122);
}

void adv_vtake(struct vm *v)
{
	struct adv_game *g = v->g;
	int msg = 25, i;

	if (adv_toting(g, g->object)) {
		adv_actspk(v, g->verb);
		return;
	}
	if (g->object == PLANT && g->prop[PLANT] <= 0)
		msg = 115;
	if (g->object == BEAR && g->prop[BEAR] == 1)
		msg = 169;
	if (g->object == CHAIN && g->prop[BEAR] != 0)
		msg = 170;
	if (g->object == SPICES || g->object == CHAIN)
		adv_fix(v, ADV_FIX_B02); /* fixed é outro desde o começo */
	if (g->fixed[g->object]) {
		adv_rspeak(v, msg);
		return;
	}

	if (g->object == WATER || g->object == OIL) {
		if (!adv_here(g, BOTTLE) || adv_liq(g) != g->object) {
			g->object = BOTTLE;
			if (adv_toting(g, BOTTLE) && g->prop[BOTTLE] == 1) {
				adv_vfill(v);
				return;
			}
			if (g->prop[BOTTLE] != 1)
				msg = 105;
			if (!adv_toting(g, BOTTLE))
				msg = 104;
			adv_rspeak(v, msg);
			return;
		}
		g->object = BOTTLE;
	}
	if (g->holding >= 7) {
		adv_rspeak(v, 92);
		return;
	}

	if (g->object == BIRD && g->prop[BIRD] == 0) {
		if (adv_toting(g, ROD)) {
			adv_rspeak(v, 26);
			return;
		}
		if (!adv_toting(g, CAGE)) {
			adv_rspeak(v, 27);
			return;
		}
		g->prop[BIRD] = 1;
	}
	if ((g->object == BIRD || g->object == CAGE) && g->prop[BIRD] != 0)
		adv_carry(g, (BIRD + CAGE) - g->object);
	adv_carry(g, g->object);
	i = adv_liq(g);
	if (g->object == BOTTLE && i != 0)
		g->place[i] = -1;
	adv_rspeak(v, 54);
}

static void vdrop(struct vm *v)
{
	struct adv_game *g = v->g;
	int i;

	if (adv_toting(g, ROD2) && g->object == ROD && !adv_toting(g, ROD))
		g->object = ROD2;
	if (!adv_toting(g, g->object)) {
		adv_actspk(v, g->verb);
		return;
	}

	if (g->object == BIRD && adv_here(g, SNAKE)) {
		adv_rspeak(v, 30);
		if (g->closed)
			adv_dwarfend(v);
		adv_move(g, SNAKE, 0);
		g->prop[SNAKE] = -1;
	} else if (g->object == COINS && adv_here(g, VEND)) {
		adv_move(g, COINS, 0);
		adv_drop(g, BATTERIES, g->loc);
		adv_pspeak(v, BATTERIES, 0);
		return;
	} else if (g->object == BIRD && adv_at(g, DRAGON) && g->prop[DRAGON] == 0) {
		adv_rspeak(v, 154);
		adv_move(g, BIRD, 0);
		g->prop[BIRD] = 0;
		if (g->place[SNAKE] != 0)
			++g->tally2;
		return;
	}

	if (g->object == BEAR && adv_at(g, TROLL)) {
		adv_rspeak(v, 163);
		troll_leaves(g);
		g->prop[TROLL] = 2;
	} else if (g->object == VASE) {
		if (g->loc == 96) {
			adv_rspeak(v, 54);
		} else {
			g->prop[VASE] = adv_at(g, PILLOW) ? 0 : 2;
			adv_pspeak(v, VASE, g->prop[VASE] + 1);
			if (g->prop[VASE] != 0)
				g->fixed[VASE] = -1;
		}
	}

	i = adv_liq(g);
	if (i == g->object)
		g->object = BOTTLE;
	if (g->object == BOTTLE && i != 0)
		g->place[i] = 0;
	if (g->object == CAGE && g->prop[BIRD] != 0)
		adv_drop(g, BIRD, g->loc);
	if (g->object == BIRD)
		g->prop[BIRD] = 0;
	adv_drop(g, g->object, g->loc);
}

static int open_shell(struct vm *v)
{
	struct adv_game *g = v->g;
	int oyster = g->object == OYSTER;

	if (g->verb == LOCK)
		return 61;
	if (!adv_toting(g, TRIDENT))
		return 122 + oyster;
	if (adv_toting(g, g->object))
		return 120 + oyster;
	adv_move(g, CLAM, 0);
	adv_drop(g, OYSTER, g->loc);
	if (!oyster || g->place[PEARL] == 105 || !adv_fix(v, ADV_FIX_B05))
		adv_drop(g, PEARL, 105);
	return 124 + oyster;
}

static int open_chain(struct adv_game *g)
{
	if (!adv_here(g, KEYS))
		return 31;
	if (g->verb == LOCK) {
		if (g->prop[CHAIN] != 0)
			return 34;
		if (g->loc != 130)
			return 173;
		g->prop[CHAIN] = 2;
		if (adv_toting(g, CHAIN))
			adv_drop(g, CHAIN, g->loc);
		g->fixed[CHAIN] = -1;
		return 172;
	}
	if (g->prop[BEAR] == 0)
		return 41;
	if (g->prop[CHAIN] == 0)
		return 37;
	g->prop[CHAIN] = 0;
	g->fixed[CHAIN] = 0;
	if (g->prop[BEAR] != 3)
		g->prop[BEAR] = 2;
	g->fixed[BEAR] = 2 - g->prop[BEAR];
	return 171;
}

static int open_grate(struct adv_game *g)
{
	int msg;

	if (!adv_here(g, KEYS))
		return 31;
	if (g->closing) {
		if (!g->panic) {
			g->clock2 = 15;
			++g->panic;
		}
		return 130;
	}
	msg = 34 + g->prop[GRATE];
	g->prop[GRATE] = g->verb == LOCK ? 0 : 1;
	return msg + 2 * g->prop[GRATE];
}

void adv_vopen(struct vm *v)
{
	struct adv_game *g = v->g;
	int msg = 33;

	switch (g->object) {
	case CLAM:
	case OYSTER:
		msg = open_shell(v);
		break;
	case DOOR:
		msg = g->prop[DOOR] == 1 ? 54 : 111;
		break;
	case CAGE:
		msg = 32;
		break;
	case KEYS:
		msg = 55;
		break;
	case CHAIN:
		msg = open_chain(g);
		break;
	case GRATE:
		msg = open_grate(g);
		break;
	}
	adv_rspeak(v, msg);
}

void adv_vsay(struct vm *v)
{
	struct adv_game *g = v->g;
	int code = adv_vocab_code(g->word1, 0);

	adv_phrase(v, ADV_PHRASE_SAID, 0, code % 1000 == SAY ? g->word2 : g->word1);
}

static void von(struct vm *v)
{
	struct adv_game *g = v->g;

	if (!adv_here(g, LAMP)) {
		adv_actspk(v, g->verb);
	} else if (g->limit < 0) {
		adv_rspeak(v, 184);
	} else {
		g->prop[LAMP] = 1;
		adv_rspeak(v, 39);
		if (g->wzdark) {
			g->wzdark = 0;
			adv_describe(v);
		}
	}
}

static void voff(struct vm *v)
{
	struct adv_game *g = v->g;

	if (!adv_here(g, LAMP)) {
		adv_actspk(v, g->verb);
	} else {
		g->prop[LAMP] = 0;
		adv_rspeak(v, 40);
	}
}

static void vwave(struct vm *v)
{
	struct adv_game *g = v->g;

	if (!adv_toting(g, g->object) && (g->object != ROD || !adv_toting(g, ROD2))) {
		adv_rspeak(v, 29);
	} else if (g->object != ROD || !adv_at(g, FISSURE) || !adv_toting(g, g->object) ||
		   g->closing) {
		adv_actspk(v, g->verb);
	} else {
		g->prop[FISSURE] = 1 - g->prop[FISSURE];
		adv_pspeak(v, FISSURE, 2 - g->prop[FISSURE]);
	}
}

void adv_vkill(struct vm *v)
{
	struct adv_game *g = v->g;
	int msg;

	switch (g->object) {
	case BIRD:
		if (g->closed) {
			msg = 137;
			break;
		}
		adv_move(g, BIRD, 0);
		g->prop[BIRD] = 0;
		if (g->place[SNAKE] == 19)
			++g->tally2;
		msg = 45;
		break;
	case 0:
		msg = 44;
		break;
	case CLAM:
	case OYSTER:
		msg = 150;
		break;
	case SNAKE:
		msg = 46;
		break;
	case DWARF:
		if (g->closed)
			adv_dwarfend(v);
		msg = 49;
		break;
	case TROLL:
		msg = 157;
		break;
	case BEAR:
		msg = 165 + (g->prop[BEAR] + 1) / 2;
		break;
	case DRAGON:
		if (g->prop[DRAGON] == 0) {
			adv_rspeak(v, 49);
			adv_ask(v, ADV_Q_DRAGON, ADV_NEXT_TURN);
		}
		msg = 167;
		break;
	default:
		adv_actspk(v, g->verb);
		return;
	}
	adv_rspeak(v, msg);
}

/* "Com as próprias mãos?" "Sim." */
void adv_vkill_dragon(struct vm *v)
{
	struct adv_game *g = v->g;
	int i;

	adv_pspeak(v, DRAGON, 1);
	g->prop[DRAGON] = 2;
	g->prop[RUG] = 0;
	adv_move(g, DRAGON + ADV_MAXOBJ, -1);
	adv_move(g, RUG + ADV_MAXOBJ, 0);
	adv_move(g, DRAGON, 120);
	adv_move(g, RUG, 120);
	for (i = 1; i < ADV_MAXOBJ; ++i)
		if (g->place[i] == 119 || g->place[i] == 121)
			adv_move(g, i, 120);
	g->newloc = 120;
}

static void vpour(struct vm *v)
{
	struct adv_game *g = v->g;

	if (g->object == BOTTLE || g->object == 0)
		g->object = adv_liq(g);
	if (g->object == 0) {
		adv_needobj(v);
		return;
	}
	if (!adv_toting(g, g->object)) {
		adv_actspk(v, g->verb);
		return;
	}
	if (g->object != OIL && g->object != WATER) {
		adv_rspeak(v, 78);
		return;
	}
	g->prop[BOTTLE] = 1;
	g->place[g->object] = 0;
	if (adv_at(g, PLANT)) {
		if (g->object != WATER) {
			adv_rspeak(v, 112);
			return;
		}
		adv_pspeak(v, PLANT, g->prop[PLANT] + 1);
		g->prop[PLANT] = (g->prop[PLANT] + 2) % 6;
		g->prop[PLANT2] = g->prop[PLANT] / 2;
		adv_describe(v);
	} else if (adv_at(g, DOOR)) {
		g->prop[DOOR] = g->object == OIL ? 1 : 0;
		adv_rspeak(v, 113 + g->prop[DOOR]);
	} else {
		adv_rspeak(v, 77);
	}
}

void adv_veat(struct vm *v)
{
	struct adv_game *g = v->g;

	switch (g->object) {
	case FOOD:
		adv_move(g, FOOD, 0);
		adv_rspeak(v, 72);
		break;
	case BIRD:
	case SNAKE:
	case CLAM:
	case OYSTER:
	case DWARF:
	case DRAGON:
	case TROLL:
	case BEAR:
		adv_rspeak(v, 71);
		break;
	default:
		adv_actspk(v, g->verb);
	}
}

void adv_vdrink(struct vm *v)
{
	struct adv_game *g = v->g;

	if (g->object != WATER) {
		adv_rspeak(v, 110);
	} else if (adv_liq(g) != WATER || !adv_here(g, BOTTLE)) {
		adv_actspk(v, g->verb);
	} else {
		g->prop[BOTTLE] = 1;
		g->place[WATER] = 0;
		adv_rspeak(v, 74);
	}
}

static void vfeed(struct vm *v)
{
	struct adv_game *g = v->g;
	int msg = 14;

	switch (g->object) {
	case BIRD:
		msg = 100;
		break;
	case DWARF:
		if (!adv_here(g, FOOD)) {
			adv_actspk(v, g->verb);
			return;
		}
		++g->dflag;
		msg = 103;
		break;
	case BEAR:
		if (adv_here(g, FOOD)) {
			adv_move(g, FOOD, 0);
			g->prop[BEAR] = 1;
			g->fixed[AXE] = 0;
			g->prop[AXE] = 0;
			msg = 168;
		} else if (g->prop[BEAR] == 0) {
			msg = 102;
		} else if (g->prop[BEAR] == 3) {
			msg = 110;
		} else {
			adv_actspk(v, g->verb);
			return;
		}
		break;
	case DRAGON:
		msg = g->prop[DRAGON] != 0 ? 110 : 102;
		break;
	case TROLL:
		msg = 182;
		break;
	case SNAKE:
		if (g->closed || !adv_here(g, BIRD)) {
			msg = 102;
			break;
		}
		msg = 101;
		adv_move(g, BIRD, 0);
		g->prop[BIRD] = 0;
		++g->tally2;
		break;
	}
	adv_rspeak(v, msg);
}

static void vthrow(struct vm *v)
{
	struct adv_game *g = v->g;
	int msg, i;

	if (adv_toting(g, ROD2) && g->object == ROD && !adv_toting(g, ROD))
		g->object = ROD2;
	if (!adv_toting(g, g->object)) {
		adv_actspk(v, g->verb);
		return;
	}
	/* pagar o pedágio com um tesouro */
	if (adv_at(g, TROLL) && g->object >= FIRST_TREASURE && g->object < ADV_MAXOBJ) {
		adv_rspeak(v, 159);
		adv_drop(g, g->object, 0);
		troll_leaves(g);
		return;
	}
	if (g->object == FOOD && adv_here(g, BEAR)) {
		g->object = BEAR;
		vfeed(v);
		return;
	}
	if (g->object != AXE) {
		vdrop(v);
		return;
	}

	i = adv_dcheck(g);
	if (i) {
		msg = 48;
		if (adv_pct(g, 33)) {
			g->dseen[i] = g->dloc[i] = 0;
			msg = ++g->dkill == 1 ? 149 : 47;
			adv_emit(v, ADV_EV_DWARF_KILLED, g->dkill, 0, 0);
		}
	} else if (adv_at(g, DRAGON) && g->prop[DRAGON] == 0) {
		msg = 152;
	} else if (adv_at(g, TROLL)) {
		msg = 158;
	} else if (adv_here(g, BEAR) && g->prop[BEAR] == 0) {
		adv_rspeak(v, 164);
		adv_drop(g, AXE, g->loc);
		g->fixed[AXE] = -1;
		g->prop[AXE] = 1;
		return;
	} else { /* sem alvo especial, vale como ataque */
		g->verb = KILL;
		g->object = 0;
		adv_itverb(v);
		return;
	}
	adv_rspeak(v, msg);
	adv_drop(g, AXE, g->loc);
	adv_describe(v);
}

static void vfind(struct vm *v)
{
	struct adv_game *g = v->g;

	if (adv_toting(g, g->object))
		adv_rspeak(v, 24);
	else if (g->closed)
		adv_rspeak(v, 138);
	else if ((adv_dcheck(g) && g->dflag >= 2 && g->object == DWARF) ||
		 adv_at(g, g->object) || (adv_liq(g) == g->object && adv_here(g, BOTTLE)) ||
		 g->object == adv_liqloc(g->loc))
		adv_rspeak(v, 94);
	else
		adv_actspk(v, g->verb);
}

void adv_vfill(struct vm *v)
{
	struct adv_game *g = v->g;
	int msg = 29, i;

	switch (g->object) {
	case BOTTLE:
		if (adv_liq(g) != 0) {
			msg = 105;
		} else if (adv_liqloc(g->loc) == 0) {
			msg = 106;
		} else {
			g->prop[BOTTLE] = adv_cond_at(g->loc) & WATOIL;
			i = adv_liq(g);
			if (adv_toting(g, BOTTLE))
				g->place[i] = -1;
			msg = i == OIL ? 108 : 107;
		}
		break;
	case VASE:
		if (adv_liqloc(g->loc) == 0) {
			msg = 144;
		} else if (adv_toting(g, VASE)) {
			adv_rspeak(v, 145);
			vdrop(v);
			return;
		}
		break;
	}
	adv_rspeak(v, msg);
}

void adv_vread(struct vm *v)
{
	struct adv_game *g = v->g;

	if (adv_dark(g)) {
		adv_phrase(v, ADV_PHRASE_NOT_HERE, 0, adv_probj(g));
		return;
	}
	switch (g->object) {
	case MAGAZINE:
		adv_rspeak(v, 190);
		break;
	case TABLET:
		adv_rspeak(v, 196);
		break;
	case MESSAGE:
		adv_rspeak(v, 191);
		break;
	case OYSTER:
		if (adv_toting(g, OYSTER) && g->closed) {
			adv_rspeak(v, 192);
			adv_ask(v, ADV_Q_OYSTER, ADV_NEXT_TURN);
		}
		/* fallthrough */
	default:
		adv_actspk(v, g->verb);
	}
}

void adv_vblast(struct vm *v)
{
	struct adv_game *g = v->g;
	enum adv_end why = ADV_END_BLAST_VICTORY;

	if (g->prop[ROD2] < 0 || !g->closed) {
		adv_actspk(v, g->verb);
		return;
	}
	g->bonus = 133;
	if (g->loc == 115) {
		g->bonus = 134;
		why = ADV_END_BLAST_LAVA;
	}
	if (adv_here(g, ROD2)) {
		g->bonus = 135;
		why = ADV_END_BLAST_SELF;
	}
	adv_rspeak(v, g->bonus);
	adv_normend(v, why);
}

static void vbreak(struct vm *v)
{
	struct adv_game *g = v->g;

	if (g->object == MIRROR) {
		if (g->closed) {
			adv_rspeak(v, 197);
			adv_dwarfend(v);
		}
		adv_rspeak(v, 148);
	} else if (g->object == VASE && g->prop[VASE] == 0) {
		if (adv_toting(g, VASE))
			adv_drop(g, VASE, g->loc);
		g->prop[VASE] = 2;
		g->fixed[VASE] = -1;
		adv_rspeak(v, 198);
	} else {
		adv_actspk(v, g->verb);
	}
}

static void vwake(struct vm *v)
{
	struct adv_game *g = v->g;

	if (g->object != DWARF || !g->closed) {
		adv_actspk(v, g->verb);
	} else {
		adv_rspeak(v, 199);
		adv_dwarfend(v);
	}
}

void adv_trverb(struct vm *v)
{
	struct adv_game *g = v->g;

	switch (g->verb) {
	case LOG: /* sem resposta padrão: erro fatal 39 */
		if (adv_fix(v, ADV_FIX_A05))
			adv_rspeak(v, 13);
		else
			adv_actspk(v, g->verb);
		break;
	case CALM:
	case WALK:
	case QUIT:
	case SCORE:
	case FOO:
	case BRIEF:
	case SUSPEND:
	case HOURS:
		adv_actspk(v, g->verb);
		break;
	case TAKE:
		adv_vtake(v);
		break;
	case DROP:
		vdrop(v);
		break;
	case OPEN:
	case LOCK:
		adv_vopen(v);
		break;
	case SAY:
		adv_vsay(v);
		break;
	case NOTHING:
		adv_rspeak(v, 54);
		break;
	case ON:
		von(v);
		break;
	case OFF:
		voff(v);
		break;
	case WAVE:
		vwave(v);
		break;
	case KILL:
		adv_vkill(v);
		break;
	case POUR:
		vpour(v);
		break;
	case EAT:
		adv_veat(v);
		break;
	case DRINK:
		adv_vdrink(v);
		break;
	case RUB:
		if (g->object != LAMP)
			adv_rspeak(v, 76);
		else
			adv_actspk(v, RUB);
		break;
	case THROW:
		vthrow(v);
		break;
	case FEED:
		vfeed(v);
		break;
	case FIND:
	case INVENTORY:
		vfind(v);
		break;
	case FILL:
		adv_vfill(v);
		break;
	case READ:
		adv_vread(v);
		break;
	case BLAST:
		adv_vblast(v);
		break;
	case BREAK:
		vbreak(v);
		break;
	case WAKE:
		vwake(v);
		break;
	default:
		if (adv_fix(v, ADV_FIX_D02))
			adv_rspeak(v, 13);
		else
			adv_phrase(v, ADV_PHRASE_NO_VERB, 0, NULL);
	}
}
