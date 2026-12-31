/*
 * Equivalência entre o núcleo e o jogo original.
 *
 * Uso: test_differential <teste> [quantidade] [primeira semente]
 */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#ifdef _WIN32
#include <fcntl.h>
#endif

#include "advent/text_en.h"
#include "advent/world.h"
#include "duo.h"
#include "oracle.h"
#include "oracle_state.h"
#include "scenes.h"
#include "vm.h" /* interno do núcleo, para o teste "ovos" */

void itverb(void); /* original */

static struct duo d;
static int failures;

#define CHECK(cond)                                                           \
	do {                                                                  \
		if (!(cond)) {                                                \
			printf("%s:%d: falhou: %s\n", __FILE__, __LINE__, #cond); \
			++failures;                                           \
		}                                                             \
	} while (0)

/* ---- roteiros escritos --------------------------------------------------- */

struct script {
	const char *name;
	enum adv_end end; /* ADV_RUNNING: o roteiro acaba antes do jogo */
	void (*scene)(struct adv_game *g);
	const char *answers; /* para as perguntas, em ordem; a primeira é "n" ou "y" */
	const char *lines[40]; /* para os comandos; "*" recomeça a lista */
};

static void in_lit(struct adv_game *g, int loc)
{
	g->loc = g->newloc = g->oldloc = g->oldloc2 = loc;
	g->place[LAMP] = -1;
	g->prop[LAMP] = 1;
	g->holding = 1;
	g->visited[loc] = 1;
}

static void s_dark(struct adv_game *g)
{
	in_lit(g, 14);
	g->prop[LAMP] = 0;
}
static void s_dwarves(struct adv_game *g)
{
	int i;

	in_lit(g, 19);
	g->dflag = 20; /* as facas nunca erram */
	for (i = 1; i < 6; ++i) {
		g->dloc[i] = g->odloc[i] = 19;
		g->dseen[i] = 1;
	}
}
static void s_dwarves_twice(struct adv_game *g) { s_dwarves(g); g->numdie = 1; }
static void s_dwarves_last(struct adv_game *g) { s_dwarves(g); g->numdie = 2; }
static void s_dwarf(struct adv_game *g)
{
	in_lit(g, 19);
	g->place[AXE] = -1;
	++g->holding;
	g->dflag = 2;
	g->dloc[1] = g->odloc[1] = 19;
	g->dseen[1] = 1;
}
static void s_bear(struct adv_game *g)
{
	in_lit(g, 130);
	g->place[KEYS] = g->place[FOOD] = -1;
	g->holding = 3;
}
static void s_bear_axe(struct adv_game *g)
{
	in_lit(g, 130);
	g->place[AXE] = -1;
	++g->holding;
}
static void s_bear_dead(struct adv_game *g)
{
	in_lit(g, 130);
	g->prop[BEAR] = 3;
}
static void s_dragon_bird(struct adv_game *g)
{
	in_lit(g, 119);
	g->place[BIRD] = g->place[CAGE] = -1;
	g->prop[BIRD] = 1;
	g->holding = 3;
	g->place[SNAKE] = 0;
}
static void s_dragon_axe(struct adv_game *g)
{
	in_lit(g, 119);
	g->place[AXE] = -1;
	++g->holding;
}
/* Faltam tesouros, e todos se perderam */
static void s_lost(struct adv_game *g)
{
	in_lit(g, 19);
	g->tally = g->tally2 = 2;
	g->limit = 37;
}
static void s_bridge(struct adv_game *g)
{
	in_lit(g, 117);
	g->place[BEAR] = -1;
	g->fixed[BEAR] = 0;
	g->prop[BEAR] = 2;
	g->holding = 2;
	/* o troll já foi pago */
	g->place[TROLL] = g->fixed[TROLL] = 0;
	g->place[TROLL2] = 117;
	g->fixed[TROLL2] = 122;
}
static void s_bridge_spices(struct adv_game *g)
{
	s_bridge(g);
	g->prop[SPICES] = 0;
}
static void s_vase_water(struct adv_game *g)
{
	in_lit(g, 95);
	g->place[VASE] = -1;
	g->prop[VASE] = 0;
	++g->holding;
}
static void s_second_dwarf(struct adv_game *g)
{
	s_dwarf(g);
	g->dkill = 1;
}
static void s_troll(struct adv_game *g)
{
	in_lit(g, 117);
	g->place[NUGGET] = g->place[CHEST] = -1;
	g->prop[NUGGET] = g->prop[CHEST] = 0;
	g->holding = 3;
}
static void s_troll_bear(struct adv_game *g)
{
	in_lit(g, 122);
	g->place[BEAR] = -1;
	g->fixed[BEAR] = 0;
	g->prop[BEAR] = 2;
	g->holding = 2;
}
static void s_dragon(struct adv_game *g)
{
	in_lit(g, 119);
	g->oldloc = 118;
	g->place[FOOD] = 119; /* o que está dos dois lados vai parar no meio */
	g->place[KEYS] = 121;
}
static void s_plant(struct adv_game *g)
{
	in_lit(g, 25);
	g->place[BOTTLE] = g->place[WATER] = -1;
	g->holding = 2;
}
static void s_oil(struct adv_game *g)
{
	in_lit(g, 94);
	g->place[BOTTLE] = g->place[OIL] = -1;
	g->prop[BOTTLE] = 2;
	g->holding = 2;
}
static void s_pirate(struct adv_game *g)
{
	in_lit(g, 19);
	g->place[NUGGET] = g->place[COINS] = -1;
	g->prop[NUGGET] = g->prop[COINS] = 0;
	g->holding = 3;
	g->dflag = 2;
	g->dloc[6] = g->odloc[6] = 19;
	g->dseen[6] = 1;
}
static void s_pirate_chain(struct adv_game *g)
{
	s_pirate(g);
	g->place[CHAIN] = -1;
	g->fixed[CHAIN] = g->prop[CHAIN] = 0;
	g->place[NUGGET] = g->place[COINS] = 0;
	g->holding = 2;
}
static void s_pirate_chest(struct adv_game *g)
{
	in_lit(g, 19);
	g->tally = 1;
	g->dflag = 2;
	g->dloc[6] = g->odloc[6] = 19;
	g->dseen[6] = 1;
}
static void s_eggs(struct adv_game *g)
{
	in_lit(g, 92);
	g->foobar = 4; /* só o código sabe montar isto: "foe" vale 2025 (B01) */
}
static void s_closing_soon(struct adv_game *g)
{
	in_lit(g, 19);
	g->tally = 0;
	g->clock1 = 2;
	g->clock2 = 4;
}
static void s_closing(struct adv_game *g)
{
	in_lit(g, 9);
	g->closing = 1;
	g->tally = 0;
	g->clock1 = -1;
	g->clock2 = 40;
	g->place[KEYS] = -1;
	++g->holding;
}
static void s_closing_dark(struct adv_game *g)
{
	s_closing(g);
	g->loc = g->newloc = 14;
	g->prop[LAMP] = 0;
}
/* O próximo comando fecha a caverna e leva o jogador ao depósito. */
static void s_repository(struct adv_game *g)
{
	in_lit(g, 19);
	g->closing = 1;
	g->tally = 0;
	g->clock1 = -1;
	g->clock2 = 1;
}
static void s_lamp_out(struct adv_game *g) { in_lit(g, 1); g->limit = 3; }
static void s_batteries(struct adv_game *g)
{
	in_lit(g, 19);
	g->limit = 31;
	g->place[BATTERIES] = -1;
	++g->holding;
}
static void s_lamp_low(struct adv_game *g) { in_lit(g, 19); g->limit = 32; }
static void s_bird(struct adv_game *g)
{
	in_lit(g, 13);
	g->place[ROD] = -1;
	g->place[CAGE] = 13;
	++g->holding;
}
static void s_plant_oil(struct adv_game *g)
{
	in_lit(g, 25);
	g->place[BOTTLE] = g->place[OIL] = -1;
	g->prop[BOTTLE] = 2;
	g->holding = 2;
}
/* Fechada sem estar fechando: só um arquivo alterado traria isto */
static void s_closed_only(struct adv_game *g)
{
	in_lit(g, 115);
	g->closed = 1;
	g->place[MIRROR] = 115;
}
static void s_vending(struct adv_game *g)
{
	in_lit(g, 112);
	g->place[COINS] = -1;
	g->prop[COINS] = 0;
	++g->holding;
}
static void s_clam(struct adv_game *g)
{
	in_lit(g, 103);
	g->place[TRIDENT] = -1;
	g->prop[TRIDENT] = 0;
	++g->holding;
}
static void s_vase(struct adv_game *g)
{
	in_lit(g, 97);
	g->place[PILLOW] = -1;
	++g->holding;
}

static const struct script scripts[] = {
	{ "desistir", ADV_END_QUIT, NULL, "yn!", { "quit", "quit" } },
	{ "salvar", ADV_END_SAVED, NULL, "n", { "in", "suspend" } },
	{ "carregar sem arquivo", ADV_RUNNING, NULL, "n", { "load", "load keys", "e" } },
	{ "vocabulário", ADV_RUNNING, NULL, "n",
	  { "help help", "", "x", "in", "help", "help xyzzy", "xyzzy help" } },
	{ "frases", ADV_END_ERROR, NULL, "n",
	  { "", "   ", "blorb", "get blorb", "get drop", "keys lamp", "n s", "LOOK",
	    "in", "keys get", "get north", "say", "say Hello World", "keys say",
	    "grate say", "say blorb", "keys", "lamp on", "on", "brief", "hours",
	    "read", "read lamp", "log", "load lamp", "log keys" } },
	{ "início ao pássaro", ADV_END_QUIT, NULL, "ny",
	  { "in", "get keys", "get lamp", "get food", "get bottle", "inventory",
	    "look", "w", "follow stream", "d", "s", "unlock grate", "enter",
	    "light lamp", "w", "get cage", "w", "get rod", "w", "w", "drop rod",
	    "get bird", "get rod", "w", "d", "d", "drop bird", "score", "quit" } },
	{ "back fatal", ADV_END_ERROR, NULL, "n",
	  { "in", "get lamp", "get keys", "on", "out", "s", "s", "s", "unlock grate",
	    "d", "w", "e", "back" } },
	{ "poço no escuro: três mortes", ADV_END_THIRD_DEATH, s_dark, "nyyy",
	  { "e", "w", "in", "xyzzy", "w", "w", "e", "w", "e", "w", "*" } },
	{ "poço no escuro: recusa", ADV_END_NOT_RESURRECTED, s_dark, "nyn",
	  { "e", "w", "in", "xyzzy", "w", "w", "e", "w", "e", "w", "*" } },
	{ "anões: recusa", ADV_END_NOT_RESURRECTED, s_dwarves, "nn", { "e", "look", "*" } },
	{ "anões: volta e segue o turno", ADV_RUNNING, s_dwarves, "ny",
	  { "e", "look", "look", "inventory", "get lamp", "out", "get lamp" } },
	{ "anões: segunda morte", ADV_RUNNING, s_dwarves_twice, "ny",
	  { "e", "look", "look", "look" } },
	{ "anões: terceira morte", ADV_END_THIRD_DEATH, s_dwarves_last, "ny",
	  { "e", "look", "*" } },
	{ "machado", ADV_RUNNING, s_dwarf, "n",
	  { "get gold", "kill", "kill dwarf", "feed dwarf", "throw axe", "get axe",
	    "throw axe", "get axe", "throw axe", "get axe", "throw axe",
	    "get knife", "find dwarf" } },
	{ "segundo anão", ADV_RUNNING, s_second_dwarf, "n",
	  { "throw axe", "get axe", "throw axe", "get axe", "throw axe" } },
	{ "maiúsculas", ADV_RUNNING, NULL, "n",
	  { "IN", "GET KEYS", "GET BOTTLE", "POUR WATER", "XYZZY", "QUARTZ AXE" } },
	{ "encher o vaso", ADV_RUNNING, s_vase_water, "n", { "fill vase", "fill vase" } },
	{ "ponte cai, especiarias vistas", ADV_RUNNING, s_bridge_spices, "ny",
	  { "cross", "look" } },
	{ "urso", ADV_RUNNING, s_bear, "n",
	  { "get bear", "feed bear", "get bear", "unlock chain", "get chain",
	    "get bear", "inventory", "lock chain", "kill bear", "drop bear",
	    "feed bear", "w" } },
	{ "machado no urso", ADV_RUNNING, s_bear, "n",
	  { "kill", "throw food", "kill bear", "kill" } },
	{ "machado no urso feroz", ADV_RUNNING, s_bear_axe, "n",
	  { "throw axe", "get axe", "look", "feed bear" } },
	{ "urso morto", ADV_RUNNING, s_bear_dead, "n", { "feed bear", "kill bear" } },
	{ "pássaro no dragão", ADV_RUNNING, s_dragon_bird, "n", { "drop bird", "get bird" } },
	{ "machado no dragão", ADV_RUNNING, s_dragon_axe, "n", { "throw axe", "get axe" } },
	{ "tesouros perdidos", ADV_RUNNING, s_lost, "n", { "e", "w", "e" } },
	{ "resposta maiúscula", ADV_RUNNING, NULL, "NN", { "quit", "in" } },
	{ "ponte cai", ADV_RUNNING, s_bridge, "ny", { "cross", "look" } },
	{ "ponte cai e recusa", ADV_END_NOT_RESURRECTED, s_bridge, "nn", { "cross" } },
	{ "troll", ADV_RUNNING, s_troll, "n",
	  { "cross", "kill troll", "feed troll", "throw gold", "cross", "cross",
	    "throw chest", "cross", "cross" } },
	{ "troll e urso", ADV_RUNNING, s_troll_bear, "n", { "drop bear", "cross", "cross" } },
	{ "dragão", ADV_RUNNING, s_dragon, "nny",
	  { "kill dragon", "kill", "get rug", "kill dragon", "feed dragon" } },
	{ "pássaro", ADV_RUNNING, s_bird, "n",
	  { "get bird", "drop rod", "get bird", "get cage", "get bird", "drop cage",
	    "open cage", "get cage", "feed bird", "drop bird" } },
	{ "corrente", ADV_RUNNING, s_bear, "n",
	  { "feed bear", "unlock chain", "unlock chain", "lock chain", "lock chain",
	    "drop keys", "w", "open chain" } },
	{ "óleo na planta", ADV_RUNNING, s_plant_oil, "n", { "pour oil", "pour" } },
	{ "anões sem fechamento", ADV_END_DWARVES, s_closed_only, "ny", { "break mirror" } },
	{ "anões sem fechamento: recusa", ADV_END_NOT_RESURRECTED, s_closed_only, "nn",
	  { "break mirror" } },
	{ "planta", ADV_RUNNING, s_plant, "n",
	  { "pour water", "fill bottle", "climb", "d", "get plant", "get beans" } },
	{ "porta", ADV_RUNNING, s_oil, "n", { "open door", "n", "pour oil", "open", "n" } },
	{ "pirata rouba a corrente", ADV_RUNNING, s_pirate_chain, "n",
	  { "e", "w", "inventory" } },
	{ "pirata rouba", ADV_RUNNING, s_pirate, "n", { "e", "w", "inventory" } },
	{ "pirata esconde o baú", ADV_RUNNING, s_pirate_chest, "n", { "e", "w", "e" } },
	{ "ovos", ADV_RUNNING, s_eggs, "n", { "fee", "foe", "foo", "get eggs", "foe" } },
	{ "fechamento", ADV_RUNNING, s_closing_soon, "n",
	  { "e", "w", "e", "w", "e", "w", "e", "w", "look", "inventory" } },
	{ "saída bloqueada", ADV_RUNNING, s_closing, "n",
	  { "unlock grate", "xyzzy", "out", "xyzzy", "score" } },
	{ "morte ao fechar", ADV_END_CLOSING_DEATH, s_closing_dark, "n", { "e", "w", "*" } },
	{ "vitória", ADV_END_BLAST_VICTORY, s_repository, "n",
	  { "look", "look", "blast", "sw", "get rod", "ne", "drop rod", "sw", "blast" } },
	{ "lava", ADV_END_BLAST_LAVA, s_repository, "n",
	  { "look", "sw", "get rod", "drop rod", "ne", "blast" } },
	{ "explosão sobre si", ADV_END_BLAST_SELF, s_repository, "n",
	  { "look", "sw", "get rod", "blast" } },
	{ "acordar os anões", ADV_END_DWARVES, s_repository, "n", { "look", "wake dwarf" } },
	{ "atacar os anões", ADV_END_DWARVES, s_repository, "n", { "look", "kill dwarf" } },
	{ "quebrar o espelho", ADV_END_DWARVES, s_repository, "n", { "look", "break mirror" } },
	{ "soltar o pássaro", ADV_END_DWARVES, s_repository, "n",
	  { "look", "sw", "find bird", "kill bird", "get cage", "get bird", "drop bird" } },
	{ "ostra", ADV_RUNNING, s_repository, "nny",
	  { "look", "read oyster", "get oyster", "look", "read oyster",
	    "read oyster", "find lamp" } },
	{ "lâmpada acaba do lado de fora", ADV_END_LAMP_OUT, s_lamp_out, "n",
	  { "e", "w", "e", "w" } },
	{ "pilhas", ADV_RUNNING, s_batteries, "n", { "e", "w", "e" } },
	{ "lâmpada fraca", ADV_RUNNING, s_lamp_low, "n", { "e", "w", "e", "w" } },
	{ "máquina de vendas", ADV_END_ERROR, s_vending, "n",
	  { "s", "drop coins", "get batteries", "look", "n" } },
	{ "molusco", ADV_RUNNING, s_clam, "n",
	  { "lock clam", "get clam", "open clam", "drop clam", "open clam",
	    "read oyster", "open oyster", "kill oyster" } },
	{ "vaso", ADV_RUNNING, s_vase, "n",
	  { "get vase", "drop pillow", "drop vase", "get vase", "e", "drop vase",
	    "get vase", "break vase" } },
};

static const struct script *current;

static int script_line, script_answer;

static const char *script_next(struct duo *p)
{
	static char answer[2];
	const char *line;

	if (p->g.pending == ADV_WAIT_YESNO) {
		answer[0] = current->answers[script_answer];
		if (answer[0])
			++script_answer;
		return answer[0] ? answer : NULL;
	}
	line = current->lines[script_line];
	if (line && strcmp(line, "*") == 0)
		line = current->lines[script_line = 0];
	if (line)
		++script_line;
	return line;
}

static void script_setup(struct duo *p)
{
	if (current->scene) {
		current->scene(&p->g);
		duo_push(p);
	}
}

/* show: imprime cada partida, para conferir se o roteiro faz o que o nome diz */
static void run_scripts(int show)
{
	size_t i;

	d.show = show;

	for (i = 0; i < sizeof(scripts) / sizeof(scripts[0]); ++i) {
		current = &scripts[i];
		if (show)
			printf("\n======== %s\n", current->name);
		d.next = script_next;
		d.setup = script_setup;
		script_line = script_answer = 0;
		if (!duo_play(&d)) {
			printf("roteiro \"%s\": %s\n", current->name, d.why);
			++failures;
		} else if (d.g.end != (int)current->end ||
			   current->answers[script_answer]) {
			printf("roteiro \"%s\": fim %d, esperava %d, em %d linhas\n%s\n",
			       current->name, (int)d.g.end, current->end, d.count, d.out);
			++failures;
		}
	}
	printf("%d roteiros\n", (int)i);
}

/* ---- cobertura sistemática ------------------------------------------------ */

static struct {
	int  at, total;
	void (*make)(struct adv_game *g, int i, char line[80]);
} grid;

static const char *grid_next(struct duo *p)
{
	static char line[80];

	if (p->g.pending != ADV_WAIT_COMMAND)
		return pick(3) ? "y" : "n";
	if (grid.at >= grid.total || p->count > DUO_MAX_LINES - 5)
		return NULL;
	pick_seed((unsigned)grid.at);
	grid.make(&p->g, grid.at++, line);
	duo_push(p);
	return line;
}

/* Cada caso monta a situação, dá um comando e confere o resultado. */
static void run_grid(const char *name, int total,
		     void (*make)(struct adv_game *g, int i, char line[80]))
{
	int bad = 0;

	grid.at = 0;
	grid.total = total;
	grid.make = make;
	d.next = grid_next;
	d.setup = NULL;
	while (grid.at < grid.total) {
		if (!duo_play(&d) && ++bad <= 5)
			printf("%s, caso %d, \"%s\": %s\n", name, grid.at - 1,
			       d.lines[d.count - 1], d.why);
	}
	printf("%s: %d casos, %d divergências\n", name, total, bad);
	failures += bad;
}

static const char *words[2][400]; /* uma palavra por código */
static int word_count[2];

static void collect_words(int slot, int type)
{
	char seen[1000] = { 0 };
	int i;

	word_count[slot] = 0;
	for (i = 0; i < adv_vocab_size; ++i) {
		int code = adv_vocab_code(adv_vocab[i].text, 0);

		if (i == 0 || code / 1000 != type || seen[code % 1000])
			continue; /* a primeira tem espaço e não pode ser digitada */
		seen[code % 1000] = 1;
		words[slot][word_count[slot]++] = adv_vocab[i].text;
	}
}

static int places[ADV_MAXLOC], place_count;

static void make_move(struct adv_game *g, int i, char line[80])
{
	int w = i % word_count[0];
	int p = i / word_count[0] % place_count;

	scene_fixed(g, i / word_count[0] / place_count, places[p]);
	snprintf(line, 80, "%s", words[0][w]);
}

/* "back" de cada local, tendo vindo de cada um dos 140 */
static void make_back(struct adv_game *g, int i, char line[80])
{
	int scene = i / ADV_MAXLOC / place_count;

	scene_fixed(g, scene, places[i / ADV_MAXLOC % place_count]);
	g->oldloc = 1 + i % ADV_MAXLOC;
	snprintf(line, 80, "back");
}

#define ACTIONS (word_count[0] + 1) /* cada verbo, e nenhum */
#define OBJECTS (word_count[1] + 1)

static void make_action(struct adv_game *g, int i, char line[80])
{
	int verb = i % ACTIONS, obj = i / ACTIONS % OBJECTS;
	int code;

	scene_random(g);
	if (obj && pick(3)) {
		code = adv_vocab_code(words[1][obj - 1], 0) % 1000;
		if (g->place[code] == -1)
			--g->holding;
		g->place[code] = pick(2) ? -1 : g->loc;
		if (g->place[code] == -1)
			++g->holding;
	}
	snprintf(line, 80, "%s %s", verb ? words[0][verb - 1] : "",
		 obj ? words[1][obj - 1] : "");
}

static void run_moves(void)
{
	int i;

	for (i = 1; i <= ADV_MAXLOC; ++i)
		if (adv_cond[i] != 2)
			places[place_count++] = i;
	collect_words(0, WORD_MOTION);
	run_grid("movimentos", SCENE_COUNT * place_count * word_count[0], make_move);
	run_grid("back", SCENE_COUNT * place_count * ADV_MAXLOC, make_back);
}

static void run_actions(int rounds)
{
	collect_words(0, WORD_VERB);
	collect_words(1, WORD_OBJECT);
	run_grid("ações", ACTIONS * OBJECTS * rounds, make_action);
}

/* ---- sessões aleatórias --------------------------------------------------- */

struct session {
	unsigned seed;
	int left, from_scene;
};

static const char *random_next(struct duo *p)
{
	static char line[80];
	struct session *s = p->data;
	const char *first; /* sorteada antes, para não depender do compilador */

	if (s->left-- <= 0)
		return NULL;
	if (p->count == 0) {
		pick_seed(s->seed);
		return pick(2) ? "y" : "n";
	}
	if (p->g.pending != ADV_WAIT_COMMAND)
		return pick(4) ? "y" : "n";

	switch (pick(20)) {
	default:
		snprintf(line, sizeof(line), "%s", pick_word(WORD_MOTION));
		break;
	case 0: case 1: case 2: case 3: case 4: case 5:
		first = pick_word(WORD_VERB);
		snprintf(line, sizeof(line), "%s %s", first, pick_word(WORD_OBJECT));
		break;
	case 6: case 7:
		snprintf(line, sizeof(line), "%s", pick_word(WORD_VERB));
		break;
	case 8: case 9:
		first = pick_word(pick(4));
		snprintf(line, sizeof(line), "%s %s", first, pick_word(pick(4)));
		break;
	case 10:
		snprintf(line, sizeof(line), "take");
		break;
	case 11: {
		static const char *const odd[] = {
			"", "blorb", "get blorb", "help help", "LOOK", "suspend",
			"averylongwordthatgoespastnineteen letters", "back"
		};

		snprintf(line, sizeof(line), "%s", odd[pick(8)]);
		break;
	}
	}
	return line;
}

static void random_setup(struct duo *p)
{
	const struct session *s = p->data;

	if (s->from_scene) {
		pick_seed(s->seed + 1000003u);
		scene_random(&p->g);
		p->g.limit = 330;
		duo_push(p);
	}
}

static void run_random(int count, int first)
{
	int i, ends[ADV_END_ERROR + 1] = { 0 };
	long commands = 0;

	for (i = first; i < first + count && failures < 3; ++i) {
		struct session s;

		s.seed = (unsigned)i;
		s.left = 200;
		s.from_scene = i % 4 != 0; /* uma em quatro parte do início */
		d.next = random_next;
		d.setup = random_setup;
		d.data = &s;
		if (!duo_play(&d)) {
			printf("sessão %d: ", i);
			duo_report(&d);
			++failures;
		}
		commands += d.count;
		++ends[d.g.end];
	}
	printf("%d sessões, %ld linhas; fins:", i - first, commands);
	for (i = 0; i <= ADV_END_ERROR; ++i)
		printf(" %d", ends[i]);
	printf("\n");
}

/* ---- "fee fie foe foo" ---------------------------------------------------- */

static char egg_text[4096];

static void egg_put(void *ctx, const char *s, size_t len)
{
	(void)ctx;
	strncat(egg_text, s, len);
}

static void egg_say(void *ctx, const struct adv_speech *s)
{
	adv_text_render(&adv_text_en, s, egg_put, ctx);
}

/*
 * No original, nenhuma palavra digitada chega ao fim da sequência (B01). A regra
 * existe mesmo assim, e a correção vai usá-la: compara a função isolada.
 */
static void run_eggs(void)
{
	static const char *const fee[] = { "fee", "fie", "foe", "foo", "fum", "keys" };
	static const int egg_place[] = { 0, 92, 19, -1 }, where[] = { 92, 19 };
	int w, k, e, l, t, n = 0, finished = 0;

	adv_init(&d.g);
	for (w = 0; w < 6; ++w)
	for (k = -4; k <= 4; ++k)
	for (e = 0; e < 4; ++e)
	for (l = 0; l < 2; ++l)
	for (t = 0; t < 4; ++t) {
		struct adv_out out;
		struct vm v;
		char msg[2048] = "";

		scene_fixed(&d.g, SCENE_LAMP, where[l]);
		d.g.verb = FOO;
		d.g.foobar = k;
		d.g.place[EGGS] = egg_place[e];
		d.g.holding += egg_place[e] == -1;
		d.g.place[TROLL] = t & 1 ? 117 : 0;
		d.g.prop[TROLL] = t >> 1;
		snprintf(d.g.word1, sizeof(d.g.word1), "%s", fee[w]);
		duo_push(&d);
		oracle_clear();
		oracle_call(itverb);

		egg_text[0] = '\0';
		out.say = egg_say;
		out.event = NULL;
		out.ctx = NULL;
		v.g = &d.g;
		v.out = &out;
		v.quiet = 0;
		adv_itverb(&v);
		if (!oracle_state_equal(&d.g, msg, sizeof(msg)) ||
		    strcmp(egg_text, oracle_output()) != 0) {
			printf("%s, foobar %d: %s%s\n", fee[w], k, msg, egg_text);
			++failures;
		}
		finished += d.g.place[EGGS] == 92 && egg_place[e] != 92;
		++n;
	}
	CHECK(finished > 0);
	printf("%d casos, %d com os ovos de volta\n", n, finished);
}

/* ---- salvar e continuar --------------------------------------------------- */

static struct session saved_session;
static int stop_at;

static const char *saving_next(struct duo *p)
{
	if (p->g.pending == ADV_WAIT_COMMAND && p->count >= stop_at)
		return "suspend";
	return random_next(p);
}

static const char *loading_next(struct duo *p)
{
	/* "load" outra vez, no meio da partida */
	if (p->g.pending == ADV_WAIT_COMMAND && p->count == 20)
		return "load";
	if (p->count == 0)
		pick_seed(saved_session.seed + 1);
	return random_next(p);
}

static void run_saves(int count)
{
	int i, loaded = 0;

	for (i = 1; i <= count && failures < 3; ++i) {
		static unsigned char bytes[ADV_LEGACY_SAVE_SIZE], again[ADV_LEGACY_SAVE_SIZE];
		struct adv_game g;

		saved_session.seed = (unsigned)i;
		saved_session.left = 200;
		saved_session.from_scene = i % 2;
		stop_at = 5 + i % 40;
		d.next = saving_next;
		d.setup = random_setup;
		d.data = &saved_session;
		d.arg = NULL;
		d.save = NULL;
		if (!duo_play(&d)) {
			printf("salvar %d: %s\n", i, d.why);
			++failures;
			continue;
		}
		/* o local 0 (A04) é recusado; o 140 não cabe no formato */
		if (d.g.end != ADV_END_SAVED || d.g.loc == 0 || d.g.visited[ADV_MAXLOC])
			continue;

		adv_export_legacy(&d.g, bytes);
		adv_init(&g);
		if (adv_import(&g, bytes, sizeof(bytes)) != ADV_RESTORE_OK) {
			printf("salvar %d: recusou a própria partida\n", i);
			++failures;
			continue;
		}
		adv_export_legacy(&g, again);
		CHECK(memcmp(bytes, again, sizeof(bytes)) == 0);

		/* o original lê o arquivo que ele mesmo acabou de gravar */
		saved_session.left = 60;
		d.next = loading_next;
		d.setup = NULL;
		d.arg = "-r";
		d.save = bytes;
		if (!duo_play(&d)) {
			printf("carregar %d: %s\n", i, d.why);
			++failures;
		}
		++loaded;
	}
	remove("./.adventure");
	d.arg = NULL;
	d.save = NULL;
	CHECK(loaded > count / 4);

	/* "-r" sem arquivo: 100 turnos de lâmpada (B10) */
	saved_session.left = 60;
	d.next = loading_next;
	d.setup = NULL;
	d.arg = "-r";
	CHECK(duo_play(&d));
	printf("%d partidas salvas e continuadas\n", loaded);
}

/* -------------------------------------------------------------------------- */

int main(int argc, char *argv[])
{
	const char *test = argc > 1 ? argv[1] : "";
	int count = argc > 2 ? atoi(argv[2]) : 1000;
	int first = argc > 3 ? atoi(argv[3]) : 1;

#ifdef _WIN32
	_fmode = _O_BINARY; /* o original salva em modo texto, e se corrompe (A07) */
#endif
	remove("./.adventure");
	if (strcmp(test, "tabelas") == 0)
		failures = oracle_tables_diff(&adv_text_en);
	else if (strcmp(test, "roteiros") == 0)
		run_scripts(argc > 2);
	else if (strcmp(test, "movimentos") == 0)
		run_moves();
	else if (strcmp(test, "acoes") == 0)
		run_actions(count);
	else if (strcmp(test, "sessoes") == 0)
		run_random(count, first);
	else if (strcmp(test, "ovos") == 0)
		run_eggs();
	else if (strcmp(test, "salvar") == 0)
		run_saves(count);
	else
		return 2;
	remove("./.adventure");
	return failures != 0;
}
