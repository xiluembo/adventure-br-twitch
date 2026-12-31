/* Tudo o que o jogo diz. */
#include "vm.h"

static void say(struct vm *v, enum adv_speech_kind kind, int id, int number,
		const char *word)
{
	struct adv_speech s;

	adv_sync(v);
	s.kind = kind;
	s.id = id;
	s.number = number;
	s.word = word;
	v->out->say(v->out->ctx, &s);
}

void adv_rspeak(struct vm *v, int msg)
{
	if (msg < 1 || msg > ADV_MAXMSG)
		adv_bug(v, 45);
	say(v, ADV_SAY_MESSAGE, msg, 0, NULL);
}

/* state -1: nome no inventário. Uma situação sem texto é erro fatal, como no
 * original, que não acha o separador. */
void adv_pspeak(struct vm *v, int obj, int state)
{
	if (obj > ADV_NAMED)
		adv_bug(v, 40);
	if (adv_object_states[obj] < 0)
		adv_bug(v, 31);
	if (state == -2) /* o trecho vazio antes do nome */
		return;
	if (state < -2 || state > adv_object_states[obj])
		adv_bug(v, 32);
	if (state == -1)
		say(v, ADV_SAY_OBJECT_NAME, obj, 0, NULL);
	else
		say(v, ADV_SAY_OBJECT, obj, state, NULL);
}

void adv_phrase(struct vm *v, enum adv_phrase id, int number, const char *word)
{
	say(v, ADV_SAY_PHRASE, id, number, word);
}

void adv_actspk(struct vm *v, int verb)
{
	if (verb < 1 || verb > 31)
		adv_bug(v, 39);
	if (adv_actmsg[verb])
		adv_rspeak(v, adv_actmsg[verb]);
}

/* O verbo pede um objeto: "take what?" */
void adv_needobj(struct vm *v)
{
	struct adv_game *g = v->g;
	int type = adv_vocab_code(g->word1, 0) / 1000;

	adv_phrase(v, ADV_PHRASE_WHAT, 0, type == WORD_VERB ? g->word1 : g->word2);
}

/* A palavra digitada para o objeto */
const char *adv_probj(const struct adv_game *g)
{
	int type = adv_vocab_code(g->word1, 0) / 1000;

	return type == WORD_OBJECT ? g->word1 : g->word2;
}

static void say_place(struct vm *v, enum adv_look_mode mode)
{
	int loc = v->g->loc;

	adv_emit(v, ADV_EV_LOCATION_DESCRIBED, adv_place_look(loc, mode), mode, 0);
	if (mode == ADV_LOOK_DARK)
		adv_rspeak(v, 16);
	else
		say(v, mode == ADV_LOOK_SHORT ? ADV_SAY_PLACE_SHORT
					      : ADV_SAY_PLACE_LONG, loc, 0, NULL);
}

void adv_describe(struct vm *v)
{
	struct adv_game *g = v->g;

	if (adv_toting(g, BEAR))
		adv_rspeak(v, 141);
	if (adv_dark(g))
		say_place(v, ADV_LOOK_DARK);
	else if (g->loc != 31 || !adv_fix(v, ADV_FIX_B12)) /* só o marcador ">$<" */
		say_place(v, g->visited[g->loc] ? ADV_LOOK_SHORT : ADV_LOOK_LONG);
	if (g->loc == 33 && adv_pct(g, 25) && !g->closing)
		adv_rspeak(v, 8);
}

void adv_descitem(struct vm *v)
{
	struct adv_game *g = v->g;
	int i, state;

	for (i = 1; i < ADV_MAXOBJ; ++i) {
		if (!adv_at(g, i))
			continue;
		if (i == STEPS && adv_toting(g, NUGGET))
			continue;
		if (g->prop[i] < 0) { /* tesouro visto pela primeira vez */
			if (g->closed)
				continue;
			g->prop[i] = 0;
			if (i == RUG || i == CHAIN)
				++g->prop[i];
			--g->tally;
		}
		if (i == STEPS && g->loc == g->fixed[STEPS])
			state = 1;
		else
			state = g->prop[i];
		adv_emit(v, ADV_EV_OBJECT_SEEN, i, state, 0);
		adv_pspeak(v, i, state);
	}
	/* os tesouros que faltam se perderam: apressa o fim da lâmpada */
	if (g->tally == g->tally2 && g->tally != 0 && g->limit > 35)
		g->limit = 35;
}

/* Movimentos e ações do vocabulário, seis por linha, com pausa a cada vinte */
void adv_list_words(struct vm *v, int from)
{
	int i, col = 0, line = 0;

	for (i = from; i < adv_vocab_size; ++i) {
		int type = adv_vocab[i].code / 1000;
		int last;

		if (type != WORD_MOTION && type != WORD_VERB)
			continue;
		last = ++col == 6 || i == adv_vocab_size - 1;
		say(v, ADV_SAY_VOCAB, i, last, adv_vocab[i].text);
		if (last) {
			col = 0;
			if (++line == 20) {
				v->g->listed = i + 1;
				adv_wait_for(v, ADV_WAIT_MORE);
			}
		}
	}
}

void adv_inventory(struct vm *v)
{
	struct adv_game *g = v->g;
	int i, msg = 98;

	for (i = 1; i <= ADV_NAMED; ++i) {
		if (i == BEAR || !adv_toting(g, i))
			continue;
		if (msg)
			adv_rspeak(v, 99);
		msg = 0;
		adv_pspeak(v, i, -1);
	}
	if (adv_toting(g, BEAR))
		msg = 141;
	if (msg)
		adv_rspeak(v, msg);
}
