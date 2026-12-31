/* Emissão dos eventos. Ver a ordem e a visibilidade em advent/event.h. */
#include "vm.h"

static const struct adv_event_info info[] = {
#define X(id, public, name, a, b, c) { public, name, { a, b, c } },
	ADV_EVENTS(X)
#undef X
};

const struct adv_event_info *adv_event_info(enum adv_event_kind kind)
{
	return &info[kind];
}

int adv_place_look(int loc, enum adv_look_mode mode)
{
	if (mode == ADV_LOOK_DARK)
		return 0;
	switch (loc) {
	case 42: case 43: case 44: case 45: case 49: case 50: case 51:
	case 52: case 53: case 55: case 80: case 83: case 84: case 87:
		return 42; /* "all alike" */
	case 46: case 47: case 48: case 54: case 56: case 58: case 63:
	case 81: case 82: case 85: case 86: case 114: case 140:
		return 46; /* becos sem saída */
	case 119: case 120: case 121:
		return 119; /* desfiladeiro do dragão */
	case 5: case 6:
		return mode == ADV_LOOK_SHORT ? 141 : loc; /* floresta */
	case 35: case 110:
		return mode == ADV_LOOK_SHORT ? 142 : loc; /* janelas */
	case 40: case 59:
		return 40; /* os dois sentidos da passagem ao norte das Névoas */
	}
	return loc;
}

enum adv_end_class adv_end_class(int end)
{
	switch (end) {
	case ADV_RUNNING:
	case ADV_END_SAVED:
	case ADV_END_ERROR:
		return ADV_CLASS_NONE;
	case ADV_END_BLAST_VICTORY:
		return ADV_CLASS_GOOD;
	case ADV_END_QUIT:
		return ADV_CLASS_NEUTRAL;
	}
	return ADV_CLASS_BAD;
}

/* ---- emissão ------------------------------------------------------------- */

static void send(struct vm *v, enum adv_event_kind kind, int visible, int a,
		 int b, int c)
{
	struct adv_event e;

	e.kind = kind;
	e.visible = visible && info[kind].may_be_visible;
	e.a = a;
	e.b = b;
	e.c = c;
	v->out->event(v->out->ctx, &e);
}

static int lit(const struct adv_game *g, int loc)
{
	return (adv_cond_at(loc) & LIGHT) ||
	       (g->prop[LAMP] == 1 && (g->place[LAMP] == loc || adv_toting(g, LAMP)));
}

/* O jogador vê o objeto agora? Durante "look", loc é 0 por um instante. */
static int in_view(const struct adv_game *g, int obj)
{
	int loc = g->loc ? g->loc : g->newloc;

	if (adv_toting(g, obj))
		return 1;
	return (g->place[obj] == loc || g->fixed[obj] == loc) && lit(g, loc);
}

/*
 * Conta o que mudou nos objetos e nos anões desde a última vez. Sai da comparação
 * do estado, e não de cada regra, para que nenhuma mudança fique de fora.
 */
void adv_sync(struct vm *v)
{
	const struct adv_game *g = v->g;
	struct adv_game *was = &v->seen;
	int i;

	if (!v->out->event)
		return;
	for (i = 1; i < ADV_MAXOBJ; ++i) {
		int from = was->place[i], to = g->place[i];
		int here = g->loc ? g->loc : g->newloc;
		int before = from == here || was->fixed[i] == here;
		int after = to == here || g->fixed[i] == here;

		if (from != to) {
			send(v, ADV_EV_OBJECT_MOVED, 0, i, to, from);
			if (to == -1)
				send(v, ADV_EV_OBJECT_TAKEN, 1, i, 0, 0);
			else if (from == -1)
				send(v, to == here ? ADV_EV_OBJECT_DROPPED
						   : ADV_EV_OBJECT_LOST, 1, i, 0, 0);
		}
		if (was->fixed[i] != g->fixed[i])
			send(v, ADV_EV_OBJECT_FIXED, 0, i, g->fixed[i], was->fixed[i]);
		if (before != after && from != -1 && to != -1 && !v->quiet && lit(g, here))
			send(v, after ? ADV_EV_OBJECT_APPEARED : ADV_EV_OBJECT_VANISHED,
			     1, i, 0, 0);
		if (was->prop[i] != g->prop[i]) {
			int seen = g->prop[i] >= 0 && !v->quiet && in_view(g, i);

			if (seen && i >= FIRST_TREASURE && was->prop[i] < 0 && !g->closed)
				send(v, ADV_EV_TREASURE_FOUND, 1, i, 0, 0);
			send(v, ADV_EV_OBJECT_STATE, seen, i, g->prop[i], was->prop[i]);
		}
	}
	for (i = 1; i < ADV_DWARVES; ++i)
		if (was->dloc[i] != g->dloc[i])
			send(v, ADV_EV_DWARF_MOVED, 0, i, g->dloc[i], was->dloc[i]);
	*was = *g;
}

void adv_emit(struct vm *v, enum adv_event_kind kind, int a, int b, int c)
{
	if (!v->out->event)
		return;
	adv_sync(v);
	send(v, kind, 1, a, b, c);
}

/* A correção está ligada? Só pergunte quando ela muda alguma coisa. */
int adv_fix(struct vm *v, enum adv_fix_id id)
{
	if (!(v->g->fixes >> id & 1))
		return 0;
	adv_emit(v, ADV_EV_FIX_APPLIED, id, 0, 0);
	return 1;
}
