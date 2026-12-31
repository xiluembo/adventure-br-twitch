/*
 * Reproduz no jogo original cada item de docs/AUDITORIA.md. Um teste que passa
 * significa que o defeito ou a peculiaridade EXISTE no original.
 *
 * Uso: test_auditoria <ID>
 */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "advent.h"
#include "advdec.h"
#include "advent/rng.h"
#include "oracle.h"

/* ---- apoio ------------------------------------------------------------- */

static int failures;

#define CHECK(cond)                                                       \
	do {                                                              \
		if (!(cond)) {                                            \
			printf("%s:%d: falhou: %s\n", __FILE__, __LINE__, #cond); \
			++failures;                                       \
		}                                                         \
	} while (0)
#define SAYS(out, text) (strstr((out), (text)) != NULL)

#define MAXSTEP 64

/* Uma partida por roteiro. setup() roda antes do primeiro comando. */
struct play {
	const char *const *lines;
	void (*setup)(void);
	int   pos;
	int   started;
	char *out[MAXSTEP]; /* out[i]: texto impresso logo após a linha i */
	/* estado no pedido de entrada que segue a linha i */
	int   at[MAXSTEP], lamp[MAXSTEP], held[MAXSTEP], turn[MAXSTEP];
	unsigned long draws[MAXSTEP];
	struct oracle_result res;
};

static struct play g;

static void keep(int i, const char *output)
{
	size_t n = strlen(output) + 1;

	free(g.out[i]);
	g.out[i] = malloc(n);
	if (!g.out[i])
		abort();
	memcpy(g.out[i], output, n);
	g.at[i] = loc;
	g.lamp[i] = limit;
	g.held[i] = holding;
	g.turn[i] = turns;
	g.draws[i] = oracle_draws();
}

static const char *next_line(void *ctx, enum oracle_prompt prompt, const char *output)
{
	(void)ctx;
	if (g.pos > 0)
		keep(g.pos - 1, output);
	if (prompt == ORACLE_COMMAND && !g.started) {
		g.started = 1;
		if (g.setup)
			g.setup();
	}
	if (!g.lines[g.pos] || g.pos >= MAXSTEP - 1)
		return NULL;
	return g.lines[g.pos++];
}

/* A linha 0 responde "Would you like instructions?". */
static void play(const char *arg, void (*setup)(void), const char *const *lines)
{
	int i;

	for (i = 0; i < MAXSTEP; ++i) {
		free(g.out[i]);
		g.out[i] = NULL;
	}
	g.lines = lines;
	g.setup = setup;
	g.pos = g.started = 0;
	g.res = oracle_run(arg, next_line, NULL);
	if (g.pos > 0 && !g.out[g.pos - 1]) /* a última linha encerrou o jogo */
		keep(g.pos - 1, oracle_output());
}
#define PLAY(setup, ...) \
	play(NULL, (setup), (const char *const[]){ __VA_ARGS__, NULL })

static void teleport(int where)
{
	loc = newloc = oldloc = oldloc2 = where;
}

static void with_lamp(int where)
{
	teleport(where);
	place[LAMP] = -1;
	prop[LAMP] = 1;
	holding = 1;
}

static int fatal(int n)
{
	char msg[40];

	snprintf(msg, sizeof(msg), "Fatal error number %d", n);
	return g.res.exited && g.res.code == -1 && SAYS(oracle_output(), msg);
}

/* ---- A: falhas fatais e memória ---------------------------------------- */

static void at_112(void) { with_lamp(112); }

static void A01(void)
{
	PLAY(at_112, "n", "s", "n");
	CHECK(g.at[1] == 140);
	CHECK(SAYS(g.out[1], "massive vending machine"));
	CHECK(fatal(42));

	/* o mesmo, jogando desde o início */
	PLAY(NULL, "n", "in", "get lamp", "on", "xyzzy", "get rod", "w", "w", "w",
	     "d", "w", "wave rod", "over", "w", "w", "w", "s", "s", "e", "s", "n");
	CHECK(g.at[19] == 140);
	CHECK(fatal(42));
}

static void A02(void)
{
	/* o original reserva 140 posições (0 a 139) e usa a de número 140 */
	PLAY(at_112, "n", "s");
	CHECK(loc == 140);
	CHECK(visited[140] == 1);
	CHECK(cavesz == 140);
}

static void A03(void)
{
	int a, b, i, j, ok = 0, wrong = 0, crash = 0, other = 0;

	oracle_srand(511);
	initplay();
	for (a = 1; a <= 140; ++a) {
		char seen[141] = { 0 };
		struct trav out[MAXTRAV];

		if (forced(a) || a == 140)
			continue;
		gettrav(a);
		memcpy(out, travel, sizeof(out));
		for (i = 0; out[i].tdest != -1; ++i) {
			struct oracle_result r;

			b = out[i].tdest;
			if (b <= 0 || b >= 140 || b == a || forced(b) || seen[b])
				continue;
			seen[b] = 1;

			for (j = 0; j < MAXTRAV; ++j)
				travel[j].tdest = -1;
			oracle_clear();
			loc = newloc = b;
			oldloc = oldloc2 = a;
			motion = BACK;
			verb = object = 0;
			r = oracle_call(domove);
			if (r.exited)
				++crash;
			else if (newloc == a)
				++ok;
			else if (newloc != b)
				++wrong;
			else
				++other;
		}
	}
	printf("back: %d certas, %d lugar errado, %d fatais, %d sem sair do lugar\n",
	       ok, wrong, crash, other);

	/* entrar pela grade, ir a oeste, voltar a leste e digitar "back" encerra o jogo */
	PLAY(NULL, "n", "in", "get lamp", "get keys", "on", "out", "s", "s", "s",
	     "unlock grate", "d", "w", "e", "back");
	CHECK(fatal(42));

	CHECK(ok == 237 && wrong == 87 && crash == 47 && other == 49);
}

static void dwarf_beside(void)
{
	with_lamp(15);
	dflag = 2;
	dloc[1] = odloc[1] = 15;
	dseen[1] = 1;
}

static void A04(void)
{
	PLAY(dwarf_beside, "n", "look", "e");
	CHECK(SAYS(g.out[1], "blocks your way"));
	CHECK(g.at[1] == 0);
	CHECK(fatal(42));
}

static void A05(void)
{
	PLAY(NULL, "n", "in", "log keys");
	CHECK(fatal(39));
}

static void write_save(const int *v, size_t n)
{
	FILE *fp = fopen("./.adventure", "wb");

	if (!fp)
		abort();
	fwrite(v, sizeof(int), n, fp);
	fclose(fp);
}

static void A06(void)
{
	static int save[2000]; /* tudo zero: loc = 0 não existe */
	const int partial[] = { 777, 3, 3 };

	write_save(save, 2000);
	PLAY(NULL, "n", "load", "n");
	CHECK(SAYS(g.out[1], "Game restored"));
	CHECK(g.at[1] == 0);
	CHECK(fatal(42));

	/* arquivo incompleto: avisa da falha, mas já alterou o estado */
	write_save(partial, 3);
	PLAY(NULL, "n", "load");
	CHECK(SAYS(g.out[1], "Failed reading"));
	CHECK(turns == 778); /* 777 do arquivo, e uma mudança de local */
	remove("./.adventure");
}

static long slurp(char *buf, size_t max)
{
	FILE *fp = fopen("./.adventure", "rb");
	size_t n;

	if (!fp)
		return -1;
	n = fread(buf, 1, max, fp);
	fclose(fp);
	return (long)n;
}

static void A07(void)
{
	static char one[8192], two[8192];
	long n1, n2;
	unsigned long d1;

	/* palavra desconhecida avança o sorteio, e o arquivo sai igual */
	PLAY(NULL, "n", "in", "save");
	d1 = oracle_draws();
	n1 = slurp(one, sizeof(one));
	PLAY(NULL, "n", "in", "blorb", "save");
	n2 = slurp(two, sizeof(two));
	CHECK(oracle_draws() == d1 + 1);
	CHECK(n1 > 0 && n1 == n2);
	CHECK(memcmp(one, two, (size_t)n1) == 0);
	remove("./.adventure");
}

static void A08(void)
{
	initplay();
	/* actspk() guarda a mensagem num char */
	CHECK(actmsg[BRIEF] == 155 && actmsg[READ] == 195);
	CHECK((signed char)actmsg[READ] < 0);
}

/* ---- B: defeitos que afetam o jogo -------------------------------------- */

static void B01(void)
{
	PLAY(NULL, "n", "fee", "fie", "foe", "foo", "fum");
	CHECK(SAYS(g.out[1], "Somewhere nearby is Colossal Cave"));
	CHECK(SAYS(g.out[2], "little dwarf with a big knife blocks your way"));
	CHECK(SAYS(g.out[3], "Nothing happens"));
	CHECK(SAYS(g.out[4], "threatening little dwarf in the room"));
	CHECK(SAYS(g.out[5], "nasty knife is thrown at you"));
	CHECK(foobar == 0);
}

static void at_spices(void) { with_lamp(127); }
static void at_bear(void) { with_lamp(130); }

static void B02(void)
{
	initplay();
	CHECK(fixed[SPICES] == -1 && fixed[CHAIN] == 0);
	PLAY(at_spices, "n", "take spices");
	CHECK(SAYS(g.out[1], "You can't be serious"));
	/* a corrente sai na mão com o urso feroz ainda preso nela */
	PLAY(at_bear, "n", "take chain");
	CHECK(SAYS(g.out[1], "OK"));
	CHECK(toting(CHAIN) && prop[BEAR] == 0);
}

static void at_west_pit(void) { with_lamp(25); }

static void B03(void)
{
	PLAY(at_west_pit, "n", "take plant", "take beans");
	CHECK(SAYS(g.out[1], "I see no plant here"));
	CHECK(SAYS(g.out[2], "exceptionally deep roots"));
}

static void B04(void)
{
	PLAY(NULL, "n", "say hello", "in", "say hello");
	CHECK(SAYS(g.out[1], "I see no hello here"));
	CHECK(SAYS(g.out[3], "Okay.\nhello"));
}

static void pearl_stored(void)
{
	teleport(3);
	place[TRIDENT] = -1;
	prop[TRIDENT] = 0;
	place[CLAM] = 0;
	place[OYSTER] = place[PEARL] = 3;
	prop[PEARL] = 0;
}

static void B05(void)
{
	PLAY(pearl_stored, "n", "open oyster");
	CHECK(SAYS(g.out[1], "oyster creaks open"));
	CHECK(place[PEARL] == 105);
}

static void about_to_close(void)
{
	with_lamp(33);
	tally = 0;
	clock1 = -1;
	clock2 = 1;
	closing = 1;
	place[BOTTLE] = place[WATER] = -1;
	prop[BOTTLE] = 0;
	holding = 2;
}

static void B06(void)
{
	PLAY(about_to_close, "n", "inventory");
	CHECK(SAYS(g.out[1], "you look around and find..."));
	CHECK(!SAYS(g.out[1], "repository"));
	CHECK(loc == 115 && closed);
}

static void B07(void)
{
	PLAY(about_to_close, "n", "inventory");
	CHECK(holding == -1);
}

static void B08(void)
{
	initplay();
	CHECK(cond[53] & NOPIRAT);
	CHECK(cond[55] & NOPIRAT);
	CHECK(cond[57] & NOPIRAT);
	CHECK(!(cond[54] & NOPIRAT) && !(cond[56] & NOPIRAT) && !(cond[58] & NOPIRAT));
}

static void at_small_pit(void) { with_lamp(14); }

static void B09(void)
{
	PLAY(at_small_pit, "n", "steps");
	CHECK(SAYS(g.out[1], "What do you want to do with the steps?"));
	CHECK(loc == 14);
	gettrav(14);
	CHECK(travel[7].tdest == 20 && travel[7].tverb == 34); /* passagem inalcançável */
}

static void B10(void)
{
	remove("./.adventure");
	play("-r", NULL, (const char *const[]){ "n", NULL });
	CHECK(limit == 100);
}

static void B11(void)
{
	PLAY(NULL, "n");
	CHECK(oracle_seed() == 511);
	PLAY(NULL, "y");
	CHECK(oracle_seed() == 511);
}

static void repository(void)
{
	with_lamp(116);
	dflag = 1;
	closing = closed = 1;
	clock1 = clock2 = -1;
	place[MIRROR] = 115;
	fixed[MIRROR] = 116;
}

static void B12(void)
{
	PLAY(at_west_pit, "n", "climb");
	CHECK(SAYS(g.out[1], ">$<"));
	PLAY(repository, "n", "break mirror");
	CHECK(g.res.exited && g.res.code == -1);
	CHECK(SAYS(oracle_output(), "It looks as though you're dead"));
	CHECK(!SAYS(oracle_output(), "awakened the Dwarves"));
}

static void dark_debris(void)
{
	with_lamp(11);
	prop[LAMP] = 0;
	wzdark = 1; /* turn() já o calculou para o local anterior */
}

static void B13(void)
{
	PLAY(dark_debris, "n", "on", "look");
	CHECK(SAYS(g.out[1], "debris room"));
	CHECK(!SAYS(g.out[1], "black rod"));
	CHECK(SAYS(g.out[2], "black rod"));
}

static void holding_emerald(void)
{
	with_lamp(100);
	place[EMERALD] = -1;
	prop[EMERALD] = 0;
	holding = 2;
}

static void B14(void)
{
	PLAY(holding_emerald, "n", "plover");
	CHECK(strcmp(g.out[1], "> ") == 0); /* nenhum aviso */
	CHECK(place[EMERALD] == 100 && loc == 100);
}

static void in_valley(void)
{
	with_lamp(4);
}

static void B15(void)
{
	PLAY(in_valley, "n", "downstream");
	CHECK(loc == 1);
	PLAY(in_valley, "n", "upstream");
	CHECK(loc == 1);
}

/* ---- P: peculiaridades preservadas -------------------------------------- */

static void P01(void) /* instruções mudam a duração da lâmpada */
{
	PLAY(NULL, "y");
	CHECK(limit == 1000);
	PLAY(NULL, "n");
	CHECK(limit == 330);
}

static void P02(void) /* tudo que não começa com n é sim */
{
	PLAY(NULL, "");
	CHECK(limit == 1000);
	PLAY(NULL, "quit");
	CHECK(limit == 1000);
}

static void lamp_on_outside(void)
{
	with_lamp(1);
}

static void P03(void) /* desconhecida: sorteia, sem gastar turno */
{
	PLAY(lamp_on_outside, "n", "blorb", "score", "inventory", "help");
	CHECK(g.draws[1] == 1);
	CHECK(g.lamp[1] == 330);
	CHECK(g.lamp[2] == 329);
	CHECK(g.lamp[3] == 328);
	CHECK(g.lamp[4] == 328);
}

static void P04(void) /* turns conta mudanças de local */
{
	PLAY(NULL, "n", "in", "inventory", "inventory", "out");
	CHECK(g.turn[0] == 1 && g.turn[1] == 2);
	CHECK(g.turn[2] == 2 && g.turn[3] == 2);
	CHECK(g.turn[4] == 3);
}

static void P05(void) /* anões agem sem que o jogador ande */
{
	PLAY(dwarf_beside, "n", "score");
	CHECK(loc == 15);
	CHECK(SAYS(g.out[1], "threatening little dwarf"));
	CHECK(SAYS(g.out[1], "knife is thrown at you"));
}

static void P06(void) /* objeto ausente vira anão */
{
	PLAY(dwarf_beside, "n", "take gold");
	CHECK(SAYS(g.out[1], "You can't be serious"));
	PLAY(NULL, "n", "take gold");
	CHECK(SAYS(g.out[1], "I see no gold here"));
}

static void P07(void) /* o pirata leva o que ficou no local anterior */
{
	oracle_srand(511);
	initplay();
	loc = 27;
	newloc = 41;
	place[NUGGET] = -1;
	prop[NUGGET] = 0;
	oracle_clear();
	(void)oracle_call(dopirate);
	CHECK(SAYS(oracle_output(), "bearded pirate"));
	CHECK(place[NUGGET] == 114);
	CHECK(place[51] == 114); /* diamantes, que estavam em 27 */
}

static void P08(void) /* drop não confirma */
{
	PLAY(NULL, "n", "in", "get keys", "drop keys");
	CHECK(SAYS(g.out[2], "OK"));
	CHECK(strcmp(g.out[3], "> ") == 0);
}

static void P09(void) /* sinônimos inesperados */
{
	CHECK(vocab("examine", 0) == LOOK && vocab("touch", 0) == LOOK);
	CHECK(vocab("turn", 0) == 2000 + WALK);
	CHECK(vocab("free", 0) == 2000 + DROP);
}

static void P10(void) /* help help lista as palavras mágicas */
{
	int i, all = 0;

	PLAY(NULL, "n", "help help", "", "", "", "", "");
	for (i = 1; i < MAXSTEP && g.out[i]; ++i)
		all |= SAYS(g.out[i], "xyzzy") ? 1 : 0;
	CHECK(all);
}

static void P11(void) /* linha longa vira dois comandos; palavra é cortada em 19 */
{
	char line[100];

	memset(line, ' ', sizeof(line));
	memcpy(line, "in", 2);
	memcpy(line + 85, "out", 4);
	PLAY(NULL, "n", line);
	CHECK(loc == 1);
	CHECK(turns == 3);
	PLAY(NULL, "n", "in", "say abcdefghijklmnopqrstuvwxyz");
	CHECK(SAYS(g.out[2], "Okay.\nabcdefghijklmnopqrs\n"));
}

static void closed_oyster(void)
{
	repository();
	place[OYSTER] = -1;
	prop[OYSTER] = 0;
	holding = 2;
}

static void P12(void) /* a dica da ostra não desconta pontos */
{
	PLAY(closed_oyster, "n", "score", "read oyster", "y", "score");
	CHECK(SAYS(g.out[2], "cost you 10"));
	CHECK(SAYS(g.out[3], "something strange about this place"));
	CHECK(strcmp(strstr(g.out[1], "Score:"), strstr(g.out[4], "Score:")) == 0);
}

static void P13(void) /* códigos de saída */
{
	PLAY(NULL, "n", "quit", "y");
	CHECK(g.res.exited && g.res.code == -1);
	PLAY(NULL, "n");
	CHECK(g.res.exited && g.res.code == 0);
}

static void P14(void) /* fechada, a grade como destino não responde fora da área */
{
	PLAY(NULL, "n", "in", "grate");
	CHECK(strcmp(g.out[2], "> ") == 0);
	CHECK(loc == 3);
}

/* ---- D: documentação x implementação ------------------------------------ */

static void D01(void) /* "only the first five letters" */
{
	CHECK(vocab("inventory", 0) == 2000 + INVENTORY);
	CHECK(vocab("inven", 0) == -1);
	CHECK(vocab("northeast", 0) == -1);
}

static void D02(void) /* brief, hours, read e "take inventory" */
{
	PLAY(NULL, "n", "brief", "hours", "read", "take inventory");
	CHECK(SAYS(g.out[1], "not implemented yet"));
	CHECK(SAYS(g.out[2], "not implemented yet"));
	CHECK(SAYS(g.out[3], "not implemented yet"));
	CHECK(SAYS(g.out[4], "bad grammar..."));
}

static void D03(void) /* o aviso sobre dicas não tem código por trás */
{
	int i, hint = 0;

	PLAY(NULL, "n", "info");
	CHECK(SAYS(g.out[1], "I may occasionally offer hints"));
	for (i = 0; i <= 140; ++i)
		hint |= cond[i] & HINT;
	CHECK(hint == HINT); /* marcadores existem no mapa e ninguém os lê */
}

static void GERADOR(void)
{
	struct adv_rng r;
	/* primeiras saídas de rand() da glibc com srand(1) */
	const int one[] = { 1804289383, 846930886, 1681692777, 1714636915, 1957747793 };
	int i;

	adv_rng_seed(&r, 1);
	for (i = 0; i < 5; ++i)
		CHECK(adv_rng_next(&r) == one[i]);
#ifdef __GLIBC__
	{
		const unsigned seeds[] = { 0, 1, 511, 123456789, 4000000000u };
		size_t s;

		for (s = 0; s < sizeof(seeds) / sizeof(seeds[0]); ++s) {
			int same = 1;

			srand(seeds[s]);
			adv_rng_seed(&r, seeds[s]);
			for (i = 0; i < 10000; ++i)
				same &= rand() == adv_rng_next(&r);
			CHECK(same);
		}
	}
#endif
}

/* ------------------------------------------------------------------------- */

#define T(id) { #id, id }
static const struct {
	const char *id;
	void (*fn)(void);
} tests[] = {
	T(A01), T(A02), T(A03), T(A04), T(A05), T(A06), T(A07), T(A08),
	T(B01), T(B02), T(B03), T(B04), T(B05), T(B06), T(B07), T(B08),
	T(B09), T(B10), T(B11), T(B12), T(B13), T(B14), T(B15),
	T(P01), T(P02), T(P03), T(P04), T(P05), T(P06), T(P07), T(P08),
	T(P09), T(P10), T(P11), T(P12), T(P13), T(P14),
	T(D01), T(D02), T(D03), T(GERADOR),
};

int main(int argc, char *argv[])
{
	size_t i;

	oracle_set_home(".");
	for (i = 0; argc == 2 && i < sizeof(tests) / sizeof(tests[0]); ++i) {
		if (strcmp(argv[1], tests[i].id) == 0) {
			tests[i].fn();
			return failures ? 1 : 0;
		}
	}
	fprintf(stderr, "uso: test_auditoria <ID>\n");
	return 2;
}
