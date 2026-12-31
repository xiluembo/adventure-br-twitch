/*
 * Joga sessões aleatórias no oráculo e resume como terminaram. Cada sessão
 * começa num local sorteado, com lâmpada e alguns objetos.
 *
 * Uso: test_sessoes <quantidade> [primeira semente]
 */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "advent.h"
#include "advdec.h"
#include "advent/rng.h"
#include "oracle.h"

#define COMMANDS 200

static struct adv_rng rng; /* separado do sorteio do jogo */
static int left, started;
static char last[2048];

static int pick(int n) { return adv_rng_next(&rng) % n; }

/* Palavra de um dos tipos do vocabulário: 0 movimento, 1 objeto, 2 ação, 3 aviso */
static const char *word(int type)
{
	for (;;) {
		const struct wac *w = &wc[pick(MAXWC)];

		if (w->acode / 1000 == type && w->acode != 2000 + SUSPEND)
			return w->aword;
	}
}

static const char *next_line(void *ctx, enum oracle_prompt prompt, const char *output)
{
	static char line[80];
	const char *first; /* sorteada antes, para não depender do compilador */

	(void)ctx;
	snprintf(last, sizeof(last), "%s", output);
	if (left-- <= 0)
		return NULL;
	if (prompt != ORACLE_COMMAND)
		return pick(4) ? "y" : "n";

	if (!started) {
		int i;

		started = 1;
		oracle_srand((unsigned)pick(1 << 30));
		/* ninguém fica parado num local de passagem forçada */
		do
			loc = 1 + pick(140);
		while (forced(loc));
		newloc = oldloc = oldloc2 = loc;
		place[LAMP] = -1;
		prop[LAMP] = 1;
		holding = 1;
		for (i = 0; i < 4; ++i) {
			const int items[] = { KEYS, CAGE, ROD, BOTTLE, FOOD, AXE, TRIDENT };
			int obj = items[pick(7)];

			if (place[obj] != -1)
				carry(obj, 0);
		}
	}

	switch (pick(10)) {
	case 0: case 1: case 2: case 3: case 4:
		snprintf(line, sizeof(line), "%s", word(0));
		break;
	case 5: case 6: case 7:
		first = word(2);
		snprintf(line, sizeof(line), "%s %s", first, word(1));
		break;
	case 8:
		snprintf(line, sizeof(line), "%s", word(2));
		break;
	default:
		first = word(pick(4));
		snprintf(line, sizeof(line), "%s %s", first, word(pick(4)));
	}
	return line;
}

int main(int argc, char *argv[])
{
	int n = argc > 1 ? atoi(argv[1]) : 100;
	int first = argc > 2 ? atoi(argv[2]) : 1;
	int i, eof = 0, over = 0, fatal = 0;
	int by_code[100] = { 0 };

	remove("./.adventure"); /* "load" não encontra partida salva */
	oracle_set_home(".");
	for (i = first; i < first + n; ++i) {
		struct oracle_result r;
		const char *out, *bug_text;

		adv_rng_seed(&rng, (uint32_t)i);
		left = COMMANDS;
		started = 0;
		r = oracle_run(NULL, next_line, NULL);
		out = oracle_output();

		if (r.exited && r.code == 0)
			++eof;
		else if (r.exited && (bug_text = strstr(out, "Fatal error number "))) {
			++fatal;
			++by_code[atoi(bug_text + 19) % 100];
		}
		else if (r.exited && strstr(out, "Score:"))
			++over;
		else {
			printf("sessão %d: fim inesperado (%d)\n%s\n", i, r.code, out);
			return 1;
		}
	}
	printf("%d sessões: %d até o limite, %d fins de jogo, %d erros fatais\n",
	       n, eof, over, fatal);
	for (i = 0; i < 100; ++i)
		if (by_code[i])
			printf("  erro fatal %d: %d vezes\n", i, by_code[i]);
	return 0;
}
