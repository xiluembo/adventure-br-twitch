/* Início, turnos e continuação depois de cada entrada. */
#include <string.h>

#include "vm.h"

/* ---- interrupções -------------------------------------------------------- */

void adv_wait_for(struct vm *v, enum adv_pending what)
{
	struct adv_game *g = v->g;

	adv_sync(v);
	g->pending = what;
	if (what == ADV_WAIT_COMMAND) {
		g->verb = g->object = g->motion = 0;
		g->word1[0] = g->word2[0] = '\0';
	}
	longjmp(v->unwind, 1);
}

void adv_ask(struct vm *v, enum adv_question q, enum adv_resume then)
{
	v->g->question = q;
	v->g->resume = then;
	adv_emit(v, ADV_EV_QUESTION_OPENED, q, 0, 0);
	adv_wait_for(v, ADV_WAIT_YESNO);
}

void adv_finish(struct vm *v, enum adv_end why)
{
	v->g->end = why;
	adv_emit(v, ADV_EV_GAME_ENDED, why, adv_end_class(why), 0);
	adv_wait_for(v, ADV_OVER);
}

void adv_bug(struct vm *v, int n)
{
	v->g->error = n;
	adv_phrase(v, ADV_PHRASE_FATAL, n, NULL);
	adv_finish(v, ADV_END_ERROR);
}

/* ---- turno --------------------------------------------------------------- */

/* A planta no poço se vê de fora? O original responde ao contrário (B03). */
static int phony_plant(struct vm *v)
{
	int tall = v->g->prop[PLANT2] != 0;

	return adv_fix(v, ADV_FIX_B03) ? tall : !tall;
}

static void doobj(struct vm *v)
{
	struct adv_game *g = v->g;
	int obj = g->object;

	if (g->verb == SAY && adv_fix(v, ADV_FIX_B04)) {
		if (g->word2[0])
			adv_vsay(v);
		else
			adv_needobj(v);
		return;
	}
	if (g->fixed[obj] == g->loc || adv_here(g, obj))
		;
	else if (obj == GRATE) { /* a grade como destino (P14) */
		if (g->loc == 1 || g->loc == 4 || g->loc == 7) {
			g->motion = DEPRESSION;
			adv_domove(v);
		} else if (g->loc > 9 && g->loc < 15) {
			g->motion = ENTRANCE;
			adv_domove(v);
		}
		return;
	} else if (adv_dcheck(g) && g->dflag >= 2) { /* P06 */
		g->object = DWARF;
	} else if ((adv_liq(g) == obj && adv_here(g, BOTTLE)) || adv_liqloc(g->loc) == obj) {
		;
	} else if (obj == PLANT && adv_at(g, PLANT2) && phony_plant(v)) {
		g->object = PLANT2;
	} else if (obj == KNIFE && g->knfloc == g->loc) {
		adv_rspeak(v, 116);
		g->knfloc = -1;
		return;
	} else if (obj == ROD && adv_here(g, ROD2)) {
		g->object = ROD2;
	} else {
		adv_phrase(v, ADV_PHRASE_NOT_HERE, 0, adv_probj(g));
		return;
	}

	if (g->verb)
		adv_trverb(v);
	else
		adv_phrase(v, ADV_PHRASE_DO_WHAT, 0, adv_probj(g));
}

static void start_closing(struct vm *v)
{
	struct adv_game *g = v->g;
	int i;

	adv_sync(v);
	v->quiet = 1; /* a ponte some, mas o texto não conta */
	g->prop[GRATE] = 0;
	g->prop[FISSURE] = 0;
	for (i = 1; i < ADV_DWARVES; ++i)
		g->dseen[i] = 0;
	adv_move(g, TROLL, 0);
	adv_move(g, TROLL + ADV_MAXOBJ, 0);
	adv_move(g, TROLL2, 117);
	adv_move(g, TROLL2 + ADV_MAXOBJ, 122);
	if (g->prop[BEAR] != 3)
		adv_move(g, BEAR, 0);
	g->prop[CHAIN] = 0;
	g->fixed[CHAIN] = 0;
	g->prop[AXE] = 0;
	g->fixed[AXE] = 0;
	adv_emit(v, ADV_EV_CAVE_CLOSING, 0, 0, 0);
	v->quiet = 0;
	adv_rspeak(v, 129);
	g->clock1 = -1;
	g->closing = 1;
}

/* Leva o jogador ao depósito final. */
static void close_cave(struct vm *v)
{
	struct adv_game *g = v->g;
	int i, from = g->loc;

	adv_sync(v);
	v->quiet = 1;
	g->prop[BOTTLE] = adv_put(g, BOTTLE, 115, 1);
	g->prop[PLANT] = adv_put(g, PLANT, 115, 0);
	g->prop[OYSTER] = adv_put(g, OYSTER, 115, 0);
	g->prop[LAMP] = adv_put(g, LAMP, 115, 0);
	g->prop[ROD] = adv_put(g, ROD, 115, 0);
	g->prop[DWARF] = adv_put(g, DWARF, 115, 0);
	g->loc = g->oldloc = g->newloc = 115;
	adv_put(g, GRATE, 116, 0);
	g->prop[SNAKE] = adv_put(g, SNAKE, 116, 1);
	g->prop[BIRD] = adv_put(g, BIRD, 116, 1);
	g->prop[CAGE] = adv_put(g, CAGE, 116, 0);
	g->prop[ROD2] = adv_put(g, ROD2, 116, 0);
	g->prop[PILLOW] = adv_put(g, PILLOW, 116, 0);
	g->prop[MIRROR] = adv_put(g, MIRROR, 115, 0);
	g->fixed[MIRROR] = 116;
	for (i = WATER; i <= OIL; ++i) /* não contam como itens carregados */
		if (adv_toting(g, i) && adv_fix(v, ADV_FIX_B07))
			g->place[i] = 0;
	for (i = 1; i < ADV_MAXOBJ; ++i)
		if (adv_toting(g, i))
			adv_move(g, i, 0);
	adv_emit(v, ADV_EV_CAVE_CLOSED, 0, 0, 0);
	v->quiet = 0;
	adv_rspeak(v, 132);
	g->closed = 1;
	adv_emit(v, ADV_EV_LOCATION_ENTERED, g->loc, from, 0);
	if (adv_fix(v, ADV_FIX_B06)) {
		adv_describe(v);
		++g->visited[g->loc];
		adv_descitem(v);
	}
}

/* Relógios da caverna e da lâmpada. Devolve 1 se o turno acaba aqui. */
static int stimer(struct vm *v)
{
	struct adv_game *g = v->g;
	int msg;

	g->foobar = g->foobar > 0 ? -g->foobar : 0;
	if (g->tally == 0 && g->loc >= 15 && g->loc != 33)
		--g->clock1;
	if (g->clock1 == 0) {
		start_closing(v);
		return 0;
	}
	if (g->clock1 < 0)
		--g->clock2;
	if (g->clock2 == 0) {
		close_cave(v);
		return 1;
	}

	if (g->prop[LAMP] == 1)
		--g->limit;
	if (g->limit <= 30 && adv_here(g, BATTERIES) && g->prop[BATTERIES] == 0 &&
	    adv_here(g, LAMP)) {
		adv_emit(v, ADV_EV_LAMP_RECHARGED, 0, 0, 0);
		adv_rspeak(v, 188);
		g->prop[BATTERIES] = 1;
		if (adv_toting(g, BATTERIES))
			adv_drop(g, BATTERIES, g->loc);
		g->limit += 2500;
		g->lmwarn = 0;
		return 0;
	}
	if (g->limit == 0) {
		--g->limit;
		g->prop[LAMP] = 0;
		if (adv_here(g, LAMP)) {
			adv_emit(v, ADV_EV_LAMP_OUT, 0, 0, 0);
			adv_rspeak(v, 184);
		}
		return 0;
	}
	if (g->limit < 0 && g->loc <= 8) {
		adv_rspeak(v, 185);
		g->gaveup = 1;
		adv_normend(v, ADV_END_LAMP_OUT);
	}
	if (g->limit <= 30 && !g->lmwarn && adv_here(g, LAMP)) {
		g->lmwarn = 1;
		msg = 187;
		if (g->place[BATTERIES] == 0)
			msg = 183;
		if (g->prop[BATTERIES] == 1)
			msg = 189;
		adv_emit(v, ADV_EV_LAMP_LOW, 0, 0, 0);
		adv_rspeak(v, msg);
	}
	return 0;
}

/* Primeira parte do turno: quem impede a passagem, e os anões */
static void before_move(struct vm *v)
{
	struct adv_game *g = v->g;
	int i;

	if (g->newloc < 9 && g->newloc != 0 && g->closing) {
		adv_rspeak(v, 130);
		g->newloc = g->loc;
		if (!g->panic)
			g->clock2 = 15;
		g->panic = 1;
	}
	if (g->newloc != g->loc && !adv_forced(g->loc) &&
	    !adv_nopirat(v, g->loc)) {
		for (i = 1; i < ADV_DWARVES - 1; ++i) {
			if (g->odloc[i] == g->newloc && g->dseen[i]) {
				/* "look" não sai do lugar */
				if (g->loc == 0 && adv_fix(v, ADV_FIX_A04))
					break;
				g->newloc = g->loc;
				adv_emit(v, ADV_EV_DWARF_BLOCKED, 0, 0, 0);
				adv_rspeak(v, 2);
				break;
			}
		}
	}
	adv_dwarves(v);
}

/*
 * Segunda parte: muda de local e espera um comando. Só volta quando o turno
 * acaba sem precisar de entrada.
 */
static void after_dwarves(struct vm *v)
{
	struct adv_game *g = v->g;
	int i, from = g->loc;

	if (g->loc != g->newloc) {
		++g->turns;
		g->loc = g->newloc;
		if (!v->looking)
			adv_emit(v, ADV_EV_LOCATION_ENTERED, g->loc, from, g->motion);
		v->looking = 0;
		if (g->loc < 0 || g->loc > ADV_MAXLOC)
			adv_bug(v, 42);
		if (g->loc == 0)
			adv_death(v, ADV_NEXT_TURN, ADV_DEATH_LOST);
		if (adv_forced(g->loc)) {
			adv_describe(v);
			adv_domove(v);
			return;
		}
		if (g->wzdark && adv_dark(g) && adv_pct(g, 35)) {
			adv_rspeak(v, 23);
			g->oldloc2 = g->loc;
			adv_death(v, ADV_NEXT_TURN, ADV_DEATH_PIT);
		}
		adv_describe(v);
		if (!adv_dark(g)) {
			++g->visited[g->loc];
			adv_descitem(v);
		}
	}

	if (g->closed) {
		if (g->prop[OYSTER] < 0 && adv_toting(g, OYSTER))
			adv_pspeak(v, OYSTER, 1);
		for (i = 1; i < ADV_MAXOBJ; ++i)
			if (adv_toting(g, i) && g->prop[i] < 0)
				g->prop[i] = -1 - g->prop[i];
	}
	g->wzdark = adv_dark(g);
	if (g->knfloc > 0 && g->knfloc != g->loc)
		g->knfloc = 0;

	if (!stimer(v))
		adv_wait_for(v, ADV_WAIT_COMMAND);
}

ADV_NORETURN static void run(struct vm *v, enum adv_resume from)
{
	int idle;

	if (from != ADV_AFTER_DWARVES)
		before_move(v);
	for (idle = 0; idle < 1000; ++idle) {
		after_dwarves(v);
		before_move(v);
	}
	adv_bug(v, 44); /* um estado inválido faria o original girar para sempre */
}

/* ---- entradas ------------------------------------------------------------ */

static void on_command(struct vm *v, const char *line)
{
	struct adv_game *g = v->g;
	struct adv_command c;
	static const int puzzled[] = { 60, 61, 13 };

	adv_parse(line, g->fixes, &c);
	g->verb = c.verb;
	g->object = c.object;
	g->motion = c.motion;
	memcpy(g->word1, c.word1, sizeof(g->word1));
	memcpy(g->word2, c.word2, sizeof(g->word2));

	if (c.fixed)
		adv_fix(v, (enum adv_fix_id)(c.fixed - 1));

	switch (c.kind) {
	case ADV_PARSE_COMMAND:
		adv_emit(v, ADV_EV_COMMAND, c.verb, c.object, c.motion);
		break;
	case ADV_PARSE_UNKNOWN:
		adv_rspeak(v, puzzled[adv_rng_next(&g->rng) % 3]);
		adv_wait_for(v, ADV_WAIT_COMMAND);
	case ADV_PARSE_NOTICE:
		adv_rspeak(v, c.message);
		adv_wait_for(v, ADV_WAIT_COMMAND);
	case ADV_PARSE_WORDS:
		adv_list_words(v, 0);
		adv_wait_for(v, ADV_WAIT_COMMAND);
	case ADV_PARSE_GRAMMAR:
		adv_phrase(v, ADV_PHRASE_GRAMMAR, 0, NULL);
		adv_wait_for(v, ADV_WAIT_COMMAND);
	case ADV_PARSE_EMPTY:
		adv_wait_for(v, ADV_WAIT_COMMAND);
	}

	if (g->motion)
		adv_domove(v);
	else if (g->object)
		doobj(v);
	else
		adv_itverb(v);
	run(v, ADV_NEXT_TURN);
}

/* 1: sim; 0: não; -1: outra coisa */
static int yes_or_no(const char *line)
{
	struct adv_command c;

	adv_parse(line, 0, &c);
	if (!c.word2[0] && (!strcmp(c.word1, "y") || !strcmp(c.word1, "yes")))
		return 1;
	if (!c.word2[0] && (!strcmp(c.word1, "n") || !strcmp(c.word1, "no")))
		return 0;
	return -1;
}

static void on_answer(struct vm *v, const char *line)
{
	struct adv_game *g = v->g;
	int yes = line[0] != 'n' && line[0] != 'N'; /* o resto vale "sim" (P02) */
	enum adv_question q = (enum adv_question)g->question;
	enum adv_resume then = (enum adv_resume)g->resume;

	if (yes_or_no(line) != yes && adv_fix(v, ADV_FIX_P02)) {
		yes = yes_or_no(line);
		if (yes < 0) {
			adv_phrase(v, ADV_PHRASE_ANSWER, 0, NULL);
			adv_wait_for(v, ADV_WAIT_YESNO);
		}
	}
	g->question = ADV_Q_NONE;
	g->resume = ADV_NEXT_TURN;
	adv_emit(v, ADV_EV_QUESTION_ANSWERED, q, yes, 0);

	switch (q) {
	case ADV_Q_INSTRUCTIONS:
		if (yes)
			adv_rspeak(v, 1);
		g->limit = yes ? 1000 : 330;
		adv_rng_seed(&g->rng, g->seed);
		break;
	case ADV_Q_RESURRECT:
		adv_reincarnate(v, yes);
		if (then == ADV_AFTER_DWARFEND)
			adv_normend(v, ADV_END_DWARVES);
		break;
	case ADV_Q_QUIT:
		adv_rspeak(v, 54);
		g->gaveup = yes;
		if (yes)
			adv_normend(v, ADV_END_QUIT);
		break;
	case ADV_Q_DRAGON:
		if (yes)
			adv_vkill_dragon(v);
		break;
	case ADV_Q_OYSTER:
		adv_rspeak(v, yes ? 193 : 54);
		break;
	case ADV_Q_NONE:
		break;
	}
	run(v, then);
}

void adv_init(struct adv_game *g)
{
	static const int place[] = {
		0, 3, 3, 8, 10, 11, 0, 14, 13, 94, 96, 19, 17, 101, 103, 0, 106,
		0, 0, 3, 3, 0, 0, 109, 25, 23, 111, 35, 0, 97, 0, 119, 117, 117,
		0, 130, 0, 126, 140, 0, 96, 0, 0, 0, 0, 0, 0, 0, 0, 0, 18, 27,
		28, 29, 30, 0, 92, 95, 97, 100, 101, 0, 119, 127, 130
	};
	static const int fixed[] = {
		0, 0, 0, 9, 0, 0, 0, 15, 0, -1, 0, -1, 27, -1, 0, 0, 0, -1, 0, 0,
		0, 0, 0, -1, -1, 67, -1, 110, 0, -1, -1, 121, 122, 122, 0, -1, -1,
		-1, -1, 0, -1, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0,
		0, 0, 0, 0, 121, -1, 0
	};
	static const int dloc[] = { 0, 19, 27, 33, 44, 64, 114 };
	int i;

	memset(g, 0, sizeof(*g));
	for (i = 0; i <= ADV_NAMED; ++i) {
		g->place[i] = place[i];
		g->fixed[i] = fixed[i];
	}
	for (i = 0; i < ADV_DWARVES; ++i)
		g->dloc[i] = dloc[i];
	for (i = FIRST_TREASURE; i < ADV_MAXOBJ; ++i)
		g->prop[i] = -1;
	g->limit = 100; /* sobra para quem usa -r sem partida salva (B10) */
	g->tally = 15;
	g->newloc = 1;
	g->loc = g->oldloc = g->oldloc2 = 3;
	g->chloc = 114;
	g->chloc2 = 140;
	g->clock1 = 30;
	g->clock2 = 50;
	g->daltloc = 18;
	adv_rng_seed(&g->rng, 1); /* como rand() antes de srand() */
	g->fixes = ADV_RULES_LEGACY;
	g->seed = ADV_LEGACY_SEED;
}

void adv_setup(struct adv_game *g, uint32_t fixes, uint32_t seed)
{
	if (g->pending != ADV_NOT_STARTED)
		return;
	g->fixes = fixes & ADV_RULES_FIXED;
	g->seed = seed;
	if (g->fixes >> ADV_FIX_B02 & 1) {
		g->fixed[SPICES] = 0;
		g->fixed[CHAIN] = -1;
	}
}

ADV_NORETURN static void greet(struct vm *v)
{
	adv_rspeak(v, 65);
	adv_ask(v, ADV_Q_INSTRUCTIONS, ADV_NEXT_TURN);
}

static void prepare(struct vm *v, struct adv_game *g, const struct adv_out *out)
{
	v->g = g;
	v->out = out;
	v->quiet = 0;
	v->looking = 0;
	if (out->event)
		v->seen = *g;
}

void adv_start(struct adv_game *g, const struct adv_out *out, int restore)
{
	struct vm v;

	if (g->pending != ADV_NOT_STARTED)
		return;
	prepare(&v, g, out);
	if (ADV_SETJMP(v.unwind))
		return;
	if (restore) {
		g->resume = ADV_FIRST_TURN;
		adv_wait_for(&v, ADV_WAIT_LOAD);
	}
	greet(&v);
}

enum adv_pending adv_submit(struct adv_game *g, const struct adv_out *out,
			    const char *line)
{
	struct vm v;

	prepare(&v, g, out);
	if (ADV_SETJMP(v.unwind))
		return (enum adv_pending)g->pending;

	switch ((enum adv_pending)g->pending) {
	case ADV_WAIT_COMMAND:
		on_command(&v, line);
		break;
	case ADV_WAIT_YESNO:
		on_answer(&v, line);
		break;
	case ADV_WAIT_MORE:
		adv_list_words(&v, g->listed);
		adv_wait_for(&v, ADV_WAIT_COMMAND);
	case ADV_NOT_STARTED:
	case ADV_WAIT_LOAD:
	case ADV_OVER:
		break;
	}
	return (enum adv_pending)g->pending;
}

enum adv_pending adv_load_done(struct adv_game *g, const struct adv_out *out,
			       int loaded)
{
	struct vm v;
	int first = g->resume == ADV_FIRST_TURN;

	if (g->pending != ADV_WAIT_LOAD)
		return (enum adv_pending)g->pending;
	prepare(&v, g, out);
	if (ADV_SETJMP(v.unwind))
		return (enum adv_pending)g->pending;

	g->resume = ADV_NEXT_TURN;
	if (loaded) {
		adv_emit(&v, ADV_EV_GAME_LOADED, 0, 0, 0);
		adv_describe(&v);
	} else if (first && adv_fix(&v, ADV_FIX_B10)) {
		greet(&v);
	}
	if (first)
		adv_rng_seed(&g->rng, g->seed);
	run(&v, ADV_NEXT_TURN);
}
