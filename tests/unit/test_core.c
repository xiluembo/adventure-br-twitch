/*
 * O que não depende do original: partidas independentes, instantâneos, arquivos
 * inválidos, leitura de textos e leitura linear.
 *
 * Uso: test_core <teste>
 */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "advent/game.h"
#include "advent/text_en.h"
#include "advent/text_pt_BR.h"
#include "advent/world.h"

static int failures;

#define CHECK(cond)                                                           \
	do {                                                                  \
		if (!(cond)) {                                                \
			printf("%s:%d: falhou: %s\n", __FILE__, __LINE__, #cond); \
			++failures;                                           \
		}                                                             \
	} while (0)

/* Uma partida e um resumo de tudo o que ela disse */
struct play {
	struct adv_game g;
	struct adv_rng  choice;
	uint64_t        heard;
	int             says;
};

static void hear(void *ctx, const char *s, size_t len)
{
	struct play *p = ctx;

	while (len--)
		p->heard = (p->heard ^ (unsigned char)*s++) * 1099511628211u;
}

static void say(void *ctx, const struct adv_speech *s)
{
	struct play *p = ctx;

	++p->says;
	adv_text_render(&adv_text_en, s, hear, p);
}

static struct adv_out listen(struct play *p)
{
	struct adv_out out = { say, NULL, NULL };

	out.ctx = p;
	return out;
}

static void begin(struct play *p, unsigned seed)
{
	struct adv_out out = listen(p);

	memset(p, 0, sizeof(*p));
	adv_rng_seed(&p->choice, seed);
	adv_init(&p->g);
	adv_start(&p->g, &out, 0);
}

static void step(struct play *p)
{
	struct adv_out out = listen(p);
	const char *a = adv_vocab[adv_rng_next(&p->choice) % adv_vocab_size].text;
	const char *b = adv_vocab[adv_rng_next(&p->choice) % adv_vocab_size].text;
	char line[80];

	if (p->g.pending == ADV_WAIT_LOAD) {
		adv_load_done(&p->g, &out, 0);
		return;
	}
	snprintf(line, sizeof(line), "%s %s", a,
		 adv_rng_next(&p->choice) % 2 ? b : "");
	adv_submit(&p->g, &out, line);
}

static int same(const struct play *a, const struct play *b)
{
	return a->heard == b->heard && a->says == b->says &&
	       memcmp(&a->g, &b->g, sizeof(a->g)) == 0;
}

/* Várias partidas ao mesmo tempo dão o mesmo que uma de cada vez. */
static void independent(void)
{
	enum { N = 8, STEPS_EACH = 300 };
	static struct play alone[N], mixed[N];
	int i, n;

	for (i = 0; i < N; ++i) {
		begin(&alone[i], (unsigned)i + 1);
		for (n = 0; n < STEPS_EACH; ++n)
			step(&alone[i]);
	}
	for (i = 0; i < N; ++i)
		begin(&mixed[i], (unsigned)i + 1);
	for (n = 0; n < STEPS_EACH; ++n)
		for (i = 0; i < N; ++i)
			step(&mixed[i]);
	for (i = 0; i < N; ++i)
		CHECK(same(&alone[i], &mixed[i]));
	CHECK(!same(&alone[0], &alone[1]));
}

/* Copiar a struct em qualquer ponto, mesmo numa pergunta, e continuar da cópia */
static void snapshot(void)
{
	static struct play p, copy;
	int asked = 0, i, n;

	for (i = 1; i <= 300; ++i) {
		begin(&p, (unsigned)i);
		for (n = 0; n < i % 60; ++n)
			step(&p);
		asked += p.g.pending == ADV_WAIT_YESNO;
		copy = p;
		for (n = 0; n < 50; ++n)
			step(&p);
		for (n = 0; n < 50; ++n)
			step(&copy);
		CHECK(same(&p, &copy));
	}
	CHECK(asked > 0);
}

/* Entradas fora de hora não mudam nada. */
static void misuse(void)
{
	static struct play p, before;
	struct adv_out out = listen(&p);
	struct adv_command c;

	memset(&p, 0, sizeof(p));
	adv_init(&p.g);
	before = p;
	CHECK(adv_submit(&p.g, &out, "n") == ADV_NOT_STARTED);
	CHECK(same(&p, &before));

	adv_start(&p.g, &out, 1);
	CHECK(p.g.pending == ADV_WAIT_LOAD);
	before = p;
	CHECK(adv_submit(&p.g, &out, "in") == ADV_WAIT_LOAD);
	adv_start(&p.g, &out, 0);
	CHECK(same(&p, &before));
	CHECK(adv_load_done(&p.g, &out, 0) == ADV_WAIT_COMMAND);
	CHECK(p.g.limit == 100);
	before = p;
	CHECK(adv_load_done(&p.g, &out, 1) == ADV_WAIT_COMMAND);
	CHECK(same(&p, &before));

	adv_submit(&p.g, &out, "quit");
	CHECK(p.g.pending == ADV_WAIT_YESNO && p.g.question == ADV_Q_QUIT);
	CHECK(adv_submit(&p.g, &out, "y") == ADV_OVER);
	CHECK(p.g.end == ADV_END_QUIT);
	before = p;
	CHECK(adv_submit(&p.g, &out, "in") == ADV_OVER);
	CHECK(same(&p, &before));

	/* bytes acima de 127 e linha longa */
	adv_parse("\xc3\xa1gua \xff\xfe", 0, &c);
	CHECK(c.kind == ADV_PARSE_UNKNOWN && strcmp(c.word1, "\xc3\xa1gua") == 0);
	adv_parse("abcdefghijklmnopqrstuvwxyz", 0, &c);
	CHECK(strcmp(c.word1, "abcdefghijklmnopqrs") == 0);
	CHECK(strcmp(c.word2, "tuvwxyz") == 0);
	adv_parse("\t get\t\vLAMP\r\n", 0, &c);
	CHECK(c.kind == ADV_PARSE_COMMAND && c.verb == TAKE && c.object == LAMP);
}

/*
 * Com a caverna fechando, o cano do prédio (local 79) não deixa sair, e "look"
 * num local de passagem se repete sem fim. No original, trava o programa.
 */
static void endless(void)
{
	static struct play p;
	struct adv_out out = listen(&p);

	begin(&p, 1);
	adv_submit(&p.g, &out, "n");
	p.g.loc = p.g.newloc = 3;
	p.g.closing = 1;
	p.g.clock1 = -1;
	CHECK(adv_submit(&p.g, &out, "stream") == ADV_WAIT_COMMAND);
	CHECK(p.g.loc == 79);
	CHECK(adv_submit(&p.g, &out, "look") == ADV_OVER);
	CHECK(p.g.end == ADV_END_ERROR && p.g.error == 44);
}

static void put32(unsigned char *p, uint32_t v)
{
	int i;

	for (i = 0; i < 4; ++i)
		p[i] = (unsigned char)(v >> (8 * i));
}

/*
 * Partidas salvas com campos trocados: ou são recusadas sem alterar nada, ou dão
 * para jogar. Com o preset "sanitize", acusa índice fora de tabela.
 */
static void corrupt(void)
{
	static const uint32_t odd[] = {
		0, 1, 2, 0xffffffffu, 0xfffffffeu, 41, 139, 140, 141, 300, 5000,
		0x7fffffffu, 0x80000000u, 1000000000u
	};
	static struct play p, before;
	static unsigned char good[ADV_LEGACY_SAVE_SIZE + 1], bad[ADV_LEGACY_SAVE_SIZE + 1];
	int i, n, taken = 0, refused = 0;

	begin(&p, 3);
	for (n = 0; n < 40 && p.g.pending != ADV_OVER; ++n)
		step(&p);
	adv_export_legacy(&p.g, good);
	CHECK(adv_import(&p.g, good, ADV_LEGACY_SAVE_SIZE) == ADV_RESTORE_OK);

	before = p;
	CHECK(adv_import(&p.g, good, 0) == ADV_RESTORE_UNKNOWN);
	CHECK(adv_import(&p.g, good, ADV_LEGACY_SAVE_SIZE - 1) != ADV_RESTORE_OK);
	CHECK(adv_import(&p.g, good, ADV_LEGACY_SAVE_SIZE + 1) != ADV_RESTORE_OK);
	CHECK(same(&p, &before));

	for (i = 0; i < 20000; ++i) {
		struct play q = p;
		struct adv_out out = listen(&q);
		int changes = 1 + adv_rng_next(&p.choice) % 3;

		memcpy(bad, good, sizeof(bad));
		while (changes--)
			put32(bad + 4 * (adv_rng_next(&p.choice) % (ADV_LEGACY_SAVE_SIZE / 4)),
			      odd[adv_rng_next(&p.choice) % 14]);
		adv_init(&q.g);
		adv_start(&q.g, &out, 1);
		before = q;
		if (adv_import(&q.g, bad, ADV_LEGACY_SAVE_SIZE) != ADV_RESTORE_OK) {
			++refused;
			CHECK(same(&q, &before));
			continue;
		}
		++taken;
		adv_load_done(&q.g, &out, 1);
		for (n = 0; n < 40; ++n)
			step(&q);
	}
	printf("%d recusadas, %d aceitas\n", refused, taken);
	CHECK(refused > 1000 && taken > 1000);
}

/* ---- textos -------------------------------------------------------------- */

static char *whole; /* o arquivo em inglês, lido uma vez */

static int parses(const char *from, const char *to, int *line, char what[96])
{
	static struct adv_text t;
	static char buf[1 << 18];
	struct adv_text_error err = { 0, "" };
	const char *at = strstr(whole, from);
	int ok;

	CHECK(at != NULL);
	if (!at)
		return 0;
	snprintf(buf, sizeof(buf), "%.*s%s%s", (int)(at - whole), whole, to,
		 at + strlen(from));
	ok = adv_text_parse(&t, buf, &err);
	*line = err.line;
	snprintf(what, 96, "%s", err.what);
	return ok;
}

static void texts(void)
{
	static struct adv_text t;
	struct adv_text_error err;
	char what[96];
	FILE *fp = fopen(TEXT_FILE, "rb");
	char *crlf, *q;
	const char *s;
	size_t n;
	int line, i;

	whole = calloc(1, 1 << 18);
	crlf = calloc(1, 1 << 18);
	CHECK(fp && whole && crlf);
	if (!fp || !whole || !crlf)
		return;
	n = fread(whole, 1, (1 << 18) - 1, fp);
	fclose(fp);
	CHECK(n > 50000);

	CHECK(parses("[loc.001.longa]", "[loc.001.longa] nota", &line, what));
	CHECK(!parses("[loc.001.longa]", "[loc.141.longa]", &line, what));
	CHECK(line == 16 && strcmp(what, "chave desconhecida: loc.141.longa") == 0);
	CHECK(!parses("[obj.01.0]", "[obj.01.1]", &line, what));
	CHECK(strcmp(what, "chave desconhecida: obj.01.1") == 0);
	CHECK(!parses("[loc.002.longa]", "[loc.001.longa]", &line, what));
	CHECK(strcmp(what, "chave repetida: loc.001.longa") == 0);
	CHECK(!parses("[ui.disse]\nOkay.\n{palavra}\n\n", "", &line, what));
	CHECK(line == 0 && strcmp(what, "falta a chave: ui.disse") == 0);
	CHECK(!parses("\n\n[loc.001.curta]", "\n[loc.001.curta]", &line, what));
	CHECK(strcmp(what, "falta a linha vazia antes da chave") == 0);
	CHECK(!parses("[loc.001.curta]", "[loc.001.curta", &line, what));

	/* quebras de linha do Windows dão os mesmos textos */
	for (s = whole, q = crlf; *s; ++s) {
		if (*s == '\n')
			*q++ = '\r';
		*q++ = *s;
	}
	CHECK(adv_text_parse(&t, crlf, &err));
	for (i = 1; i <= ADV_MAXLOC; ++i)
		CHECK(strcmp(t.place_long[i], adv_text_en.place_long[i]) == 0);
	for (i = 1; i <= ADV_MAXMSG; ++i)
		CHECK(strcmp(t.message[i], adv_text_en.message[i]) == 0);
	free(whole);
	free(crlf);
}

/* ---- leitura linear ------------------------------------------------------ */

static void unwraps(const char *text, const char *expected)
{
	char buf[4096];

	snprintf(buf, sizeof(buf), "%s", text);
	adv_unwrap(buf);
	if (strcmp(buf, expected) != 0) {
		printf("ficou:\n%s\nem vez de:\n%s\n", buf, expected);
		++failures;
	}
}

/* Só quebra vira espaço, e nada mais muda */
static void unwrap_all(const char *text)
{
	char buf[4096];
	size_t i, n = strlen(text);

	CHECK(n < sizeof(buf));
	snprintf(buf, sizeof(buf), "%s", text);
	adv_unwrap(buf);
	CHECK(strlen(buf) == n);
	for (i = 0; i < n; ++i)
		CHECK(buf[i] == text[i] || (text[i] == '\n' && buf[i] == ' '));
}

static void linear(void)
{
	const struct adv_text *all[] = { &adv_text_en, &adv_text_pt_BR };
	int k, i, j;

	unwraps("", "");
	unwraps("\n\n", "\n\n");
	unwraps("Há chaves aqui.\nHá comida aqui.\n", "Há chaves aqui.\nHá comida aqui.\n");
	unwraps("Você está no fim de uma estrada, diante de uma casinha de tijolos.\n"
		"Ao seu redor há uma floresta. Um pequeno riacho sai da casa e\n"
		"desce por uma ravina.\n\nFim.\n",
		"Você está no fim de uma estrada, diante de uma casinha de tijolos. "
		"Ao seu redor há uma floresta. Um pequeno riacho sai da casa e "
		"desce por uma ravina.\n\nFim.\n");
	/* a linha é medida em letras, não em bytes */
	unwraps("ãããããããããã ãããããããããã ãããããããããã ãããããããããã ãããã\nãããããã\n",
		"ãããããããããã ãããããããããã ãããããããããã ãããããããããã ãããã\nãããããã\n");
	for (k = 0; k < 2; ++k) {
		for (i = 1; i <= ADV_MAXLOC; ++i) {
			unwrap_all(all[k]->place_long[i]);
			unwrap_all(all[k]->place_short[i]);
		}
		for (i = 1; i <= ADV_MAXMSG; ++i)
			unwrap_all(all[k]->message[i]);
		for (i = 1; i <= ADV_NAMED; ++i)
			for (j = 0; j < ADV_MAX_STATES; ++j)
				if (all[k]->object[i][j])
					unwrap_all(all[k]->object[i][j]);
	}
}

int main(int argc, char *argv[])
{
	const char *test = argc > 1 ? argv[1] : "";

	if (strcmp(test, "independencia") == 0)
		independent();
	else if (strcmp(test, "instantaneo") == 0)
		snapshot();
	else if (strcmp(test, "uso") == 0)
		misuse();
	else if (strcmp(test, "laco") == 0)
		endless();
	else if (strcmp(test, "corrompidas") == 0)
		corrupt();
	else if (strcmp(test, "textos") == 0)
		texts();
	else if (strcmp(test, "linear") == 0)
		linear();
	else
		return 2;
	return failures != 0;
}
