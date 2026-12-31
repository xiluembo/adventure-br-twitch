/*
 * O jogo no terminal. Lê linhas, imprime falas e cuida dos arquivos: as regras
 * ficam todas no núcleo.
 */
#include <errno.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "advent/game.h"
#include "advent/world.h"
#ifndef ADVENT_TEXT_FILE
#include "advent/text_en.h"
#endif

static const struct adv_text *text;
static const char *program = "advent";

/* ---- saída --------------------------------------------------------------- */

static void put(void *ctx, const char *s, size_t len)
{
	fwrite(s, 1, len, ctx);
}

static void say(void *ctx, const struct adv_speech *s)
{
	adv_text_render(text, s, put, ctx);
}

static const struct adv_out *out(void)
{
	static struct adv_out o;

	o.say = say;
	o.ctx = stdout;
	return &o;
}

static void tell(enum adv_phrase id, const char *word)
{
	struct adv_speech s = { ADV_SAY_PHRASE, 0, 0, NULL };

	s.id = id;
	s.word = word;
	say(stdout, &s);
}

struct line {
	char   s[4096 + 128];
	size_t len;
};

static void put_line(void *ctx, const char *s, size_t len)
{
	struct line *l = ctx;

	if (len > sizeof(l->s) - 1 - l->len)
		len = sizeof(l->s) - 1 - l->len;
	memcpy(l->s + l->len, s, len);
	l->len += len;
	l->s[l->len] = '\0';
}

/* Uma frase sem a quebra final, para perguntas e avisos */
static void phrase_line(struct line *l, enum adv_phrase id, const char *word)
{
	struct adv_speech s = { ADV_SAY_PHRASE, 0, 0, NULL };

	s.id = id;
	s.word = word;
	l->len = 0;
	l->s[0] = '\0';
	adv_text_render(text, &s, put_line, l);
	if (l->len && l->s[l->len - 1] == '\n')
		l->s[--l->len] = '\0';
}

/* Aviso em stderr, com o motivo do sistema */
static void complain(enum adv_phrase id, const char *path, int error)
{
	struct line l;

	phrase_line(&l, id, path);
	fflush(stdout);
	if (error)
		fprintf(stderr, "%s: %s: %s\n", program, l.s, strerror(error));
	else
		fprintf(stderr, "%s: %s\n", program, l.s);
}

/* ---- partidas salvas ----------------------------------------------------- */

static void save_path(int saving, char *path, size_t len)
{
#ifndef ADVENT_SAVEDIR
	const char *home = getenv("HOME");

	(void)saving;
	snprintf(path, len, "%s/.adventure", home ? home : ".");
#else
	char name[32];
	struct line l;

	phrase_line(&l, saving ? ADV_PHRASE_SAVE_NAME : ADV_PHRASE_LOAD_NAME, NULL);
	printf("%s ", l.s);
	fflush(stdout);
	if (!fgets(name, sizeof(name), stdin)) {
		const char *user = getenv("LOGNAME");

		if (!user)
			exit(0);
		snprintf(name, sizeof(name), "%s", user);
	} else {
		name[strcspn(name, "\n\r.")] = '\0'; /* tira também a extensão */
	}
	snprintf(path, len, "%s/%.8s.adv", ADVENT_SAVEDIR, name);
#endif
}

static int save(const struct adv_game *g)
{
	unsigned char data[ADV_SAVE_SIZE];
	char path[4096];
	FILE *fp;
	int ok;

	save_path(1, path, sizeof(path));
	adv_export(g, data);
	errno = 0;
	fp = fopen(path, "wb");
	ok = fp && fwrite(data, 1, sizeof(data), fp) == sizeof(data);
	if (fp && fclose(fp) != 0)
		ok = 0;
	if (!ok) {
		complain(ADV_PHRASE_SAVE_FAILED, path, errno);
		return 1;
	}
	tell(ADV_PHRASE_SAVED, path);
	return 0;
}

static int load(struct adv_game *g)
{
	unsigned char data[ADV_SAVE_SIZE + 1]; /* +1: percebe arquivo maior */
	char path[4096];
	size_t n;
	FILE *fp;

	save_path(0, path, sizeof(path));
	fp = fopen(path, "rb");
	if (!fp) {
		complain(ADV_PHRASE_NO_SAVE, path, errno);
		return 0;
	}
	n = fread(data, 1, sizeof(data), fp);
	fclose(fp);
	if (!adv_import(g, data, n)) {
		complain(ADV_PHRASE_BAD_SAVE, path, 0);
		return 0;
	}
	tell(ADV_PHRASE_LOADED, path);
	return 1;
}

/* ---- textos e opções ----------------------------------------------------- */

static int open_text(void)
{
#ifdef ADVENT_TEXT_FILE
	static struct adv_text t;
	static char buf[1 << 18];
	struct adv_text_error err;
	FILE *fp = fopen(ADVENT_TEXT_FILE, "rb");
	size_t n;

	if (!fp) {
		printf("Sorry, I cannot open %s...\n", ADVENT_TEXT_FILE);
		return 0;
	}
	n = fread(buf, 1, sizeof(buf), fp);
	fclose(fp);
	if (n == sizeof(buf)) {
		printf("%s: arquivo grande demais\n", ADVENT_TEXT_FILE);
		return 0;
	}
	buf[n] = '\0';
	if (!adv_text_parse(&t, buf, &err)) {
		printf("%s:%d: %s\n", ADVENT_TEXT_FILE, err.line, err.what);
		return 0;
	}
	text = &t;
#else
	text = &adv_text_en;
#endif
	return 1;
}

static void trace(const struct adv_game *g, const char *line)
{
	struct adv_command c;

	adv_parse(line, &c);
	if (g->pending == ADV_WAIT_COMMAND && c.kind == ADV_PARSE_COMMAND)
		printf("loc = %d, verb = %d, object = %d, motion = %d\n",
		       (int)g->loc, c.verb, c.object, c.motion);
}

int main(int argc, char *argv[])
{
	static struct adv_game g;
	int restore = 0, debug = 0;

	if (argc > 0 && argv[0]) {
		const char *s;

		program = argv[0];
		for (s = program; *s; ++s)
			if ((*s == '/' || *s == '\\') && s[1])
				program = s + 1;
	}
	if (!open_text())
		return -1;
	while (--argc > 0 && **++argv == '-') {
		char flag[2] = { 0, 0 };

		flag[0] = argv[0][1];
		if (flag[0] == 'r' || flag[0] == 'R')
			restore = 1;
		else if (flag[0] == 'd' || flag[0] == 'D')
			++debug; /* liga com -d -d, como no original */
		else
			tell(ADV_PHRASE_BAD_FLAG, flag);
	}

	adv_init(&g);
	adv_start(&g, out(), restore);
	while (g.pending != ADV_OVER) {
		char line[80]; /* o resto de uma linha maior é outro comando (P11) */

		if (g.pending == ADV_WAIT_LOAD) {
			int loaded = load(&g);

			adv_load_done(&g, out(), loaded);
			continue;
		}
		if (g.pending == ADV_WAIT_MORE)
			tell(ADV_PHRASE_MORE, NULL);
		else
			fputs("> ", stdout);
		fflush(stdout);
		if (!fgets(line, sizeof(line), stdin))
			return 0;
		if (debug > 1)
			trace(&g, line);
		adv_submit(&g, out(), line);
	}
	return g.end == ADV_END_SAVED ? save(&g) : -1;
}
