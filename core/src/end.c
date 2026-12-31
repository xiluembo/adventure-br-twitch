/* Pontuação, morte e fim de jogo, como em legacy/turn.c. */
#include "vm.h"

/* As parcelas da pontuação */
struct score {
	int treasures, survival, dwarves, closing, bonus, total;
};

static struct score count(const struct adv_game *g)
{
	struct score s = { 0, 0, 0, 0, 0, 0 };
	int i;

	for (i = FIRST_TREASURE; i <= LAST_TREASURE; ++i) {
		if (g->prop[i] >= 0)
			s.treasures += 2;
		if (g->place[i] == 3 && g->prop[i] == 0)
			s.treasures += i == CHEST ? 12 : i > CHEST ? 14 : 10;
	}
	s.survival = (ADV_MAXDIE - g->numdie) * 10;
	s.dwarves = g->dflag ? 25 : 0;
	s.closing = g->closing ? 25 : 0;
	if (g->closed) /* outro valor repete a parcela anterior, como no original */
		s.bonus = g->bonus == 0     ? 10
			  : g->bonus == 135 ? 25
			  : g->bonus == 134 ? 30
			  : g->bonus == 133 ? 45
					    : s.closing;
	s.total = s.treasures + s.survival + s.dwarves + s.closing + s.bonus + 2;
	if (!g->gaveup)
		s.total += 4;
	if (g->place[MAGAZINE] == 108)
		s.total += 1;
	return s;
}

int adv_points(const struct adv_game *g)
{
	return count(g).total;
}

void adv_score(struct vm *v)
{
	struct score s = count(v->g);

	adv_phrase(v, ADV_PHRASE_SCORE_TREASURES, s.treasures, NULL);
	if (s.survival)
		adv_phrase(v, ADV_PHRASE_SCORE_SURVIVAL, s.survival, NULL);
	if (s.dwarves)
		adv_phrase(v, ADV_PHRASE_SCORE_DWARVES, s.dwarves, NULL);
	if (s.closing)
		adv_phrase(v, ADV_PHRASE_SCORE_CLOSING, s.closing, NULL);
	if (v->g->closed)
		adv_phrase(v, ADV_PHRASE_SCORE_BONUS, s.bonus, NULL);
	adv_emit(v, ADV_EV_SCORE_SHOWN, s.total, 350, 0);
	adv_phrase(v, ADV_PHRASE_SCORE_TOTAL, s.total, NULL);
}

void adv_normend(struct vm *v, enum adv_end why)
{
	adv_score(v);
	adv_finish(v, why);
}

/*
 * O jogador morreu. Se puder voltar, a pergunta interrompe a jogada, e
 * adv_reincarnate() continua dela; then diz o que falta fazer no turno.
 */
void adv_death(struct vm *v, enum adv_resume then, enum adv_death_cause cause)
{
	struct adv_game *g = v->g;

	adv_emit(v, ADV_EV_DEATH, cause, 0, 0);
	if (!g->closing) {
		adv_rspeak(v, 81 + g->numdie * 2);
		adv_ask(v, ADV_Q_RESURRECT, then);
	}
	adv_rspeak(v, 131);
	++g->numdie;
	adv_normend(v, then == ADV_AFTER_DWARFEND ? ADV_END_DWARVES
					      : ADV_END_CLOSING_DEATH);
}

void adv_reincarnate(struct vm *v, int yes)
{
	struct adv_game *g = v->g;
	int i;

	adv_rspeak(v, yes ? 82 + g->numdie * 2 : 54);
	++g->numdie;
	if (!yes)
		adv_normend(v, ADV_END_NOT_RESURRECTED);
	if (g->numdie >= ADV_MAXDIE)
		adv_normend(v, ADV_END_THIRD_DEATH);

	g->place[WATER] = 0;
	g->place[OIL] = 0;
	if (adv_toting(g, LAMP))
		g->prop[LAMP] = 0;
	for (i = ADV_MAXOBJ - 1; i >= 1; --i)
		if (adv_toting(g, i))
			adv_drop(g, i, i == LAMP ? 1 : g->oldloc2);
	g->newloc = 3;
	g->oldloc = g->loc;
	adv_emit(v, ADV_EV_RESURRECTED, g->numdie, 0, 0);
}

void adv_dwarfend(struct vm *v)
{
	if (adv_fix(v, ADV_FIX_B12))
		adv_rspeak(v, 136);
	adv_death(v, ADV_AFTER_DWARFEND, ADV_DEATH_WOKEN);
}
