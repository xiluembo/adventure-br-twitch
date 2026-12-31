/* Pontuação, morte e fim de jogo, como em legacy/turn.c. */
#include "vm.h"

void adv_score(struct vm *v)
{
	struct adv_game *g = v->g;
	int i, t = 0, s;

	for (i = FIRST_TREASURE; i <= LAST_TREASURE; ++i) {
		if (g->prop[i] >= 0)
			t += 2;
		if (g->place[i] == 3 && g->prop[i] == 0)
			t += i == CHEST ? 12 : i > CHEST ? 14 : 10;
	}
	s = t;
	adv_phrase(v, ADV_PHRASE_SCORE_TREASURES, t, NULL);

	t = (ADV_MAXDIE - g->numdie) * 10;
	if (t)
		adv_phrase(v, ADV_PHRASE_SCORE_SURVIVAL, t, NULL);
	s += t;
	if (!g->gaveup)
		s += 4;

	t = g->dflag ? 25 : 0;
	if (t)
		adv_phrase(v, ADV_PHRASE_SCORE_DWARVES, t, NULL);
	s += t;

	t = g->closing ? 25 : 0;
	if (t)
		adv_phrase(v, ADV_PHRASE_SCORE_CLOSING, t, NULL);
	s += t;

	if (g->closed) {
		if (g->bonus == 0)
			t = 10;
		else if (g->bonus == 135)
			t = 25;
		else if (g->bonus == 134)
			t = 30;
		else if (g->bonus == 133)
			t = 45;
		adv_phrase(v, ADV_PHRASE_SCORE_BONUS, t, NULL);
		s += t;
	}
	if (g->place[MAGAZINE] == 108)
		s += 1;
	s += 2;
	adv_emit(v, ADV_EV_SCORE_SHOWN, s, 350, 0);
	adv_phrase(v, ADV_PHRASE_SCORE_TOTAL, s, NULL);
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
