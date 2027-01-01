/*
 * O jogo no terminal. Lê linhas, imprime falas e cuida dos arquivos: as regras
 * ficam todas no núcleo.
 */
#include <errno.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>

#include "advent/game.h"
#include "advent/lexicon.h"
#include "advent/world.h"
#include "record.h"
#include "console.h"
#ifndef ADVENT_TEXT_DIR
#include "advent/text_en.h"
#include "advent/text_pt_BR.h"
#endif

static struct adv_language language;
static struct adv_heard heard; /* a última linha, se o idioma não é o do motor */
static const char *program = "advent";
static struct recording tape; /* fp é NULL quando não grava */

/* ---- saída --------------------------------------------------------------- */

/* Com --linear, o texto espera aqui até o próximo pedido, para juntar as linhas */
static struct {
	int    on;
	char  *s;
	size_t len, size;
} held;

static void release(void)
{
	if (!held.len)
		return;
	adv_unwrap(held.s);
	fwrite(held.s, 1, held.len, stdout);
	held.len = 0;
}

static void put(void *ctx, const char *s, size_t len)
{
	if (held.on && held.len + len >= held.size) {
		size_t size = 2 * (held.len + len) + 4096;
		char *more = realloc(held.s, size);

		if (!more) { /* sem memória, melhor com as quebras que sem o texto */
			release();
			held.on = 0;
		} else {
			held.s = more;
			held.size = size;
		}
	}
	if (!held.on) {
		fwrite(s, 1, len, ctx);
		return;
	}
	memcpy(held.s + held.len, s, len);
	held.len += len;
	held.s[held.len] = '\0';
}

static void say(void *ctx, const struct adv_speech *s)
{
	adv_language_render(&language, &heard, s, put, ctx);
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
	adv_language_render(&language, &heard, &s, put_line, l);
	if (l->len && l->s[l->len - 1] == '\n')
		l->s[--l->len] = '\0';
}

/* Aviso em stderr, com o motivo do sistema */
static void complain(enum adv_phrase id, const char *path, int error)
{
	struct line l;

	phrase_line(&l, id, path);
	release();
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
#ifdef _WIN32
	if (!home)
		home = getenv("USERPROFILE");
#endif
	snprintf(path, len, "%s/.adventure", home ? home : ".");
#else
	char name[32];
	struct line l;

	phrase_line(&l, saving ? ADV_PHRASE_SAVE_NAME : ADV_PHRASE_LOAD_NAME, NULL);
	release();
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

/*
 * Com as regras do original, usa também o formato dele. O novo guarda as regras e o
 * sorteio.
 */
static size_t pack(const struct adv_game *g, unsigned char data[ADV_SAVE_MAX])
{
	if (g->fixes == ADV_RULES_LEGACY && g->seed == ADV_LEGACY_SEED) {
		adv_export_legacy(g, data);
		return ADV_LEGACY_SAVE_SIZE;
	}
	adv_snapshot(g, data);
	return ADV_SNAPSHOT_SIZE;
}

static int save(const struct adv_game *g)
{
	unsigned char data[ADV_SAVE_MAX];
	size_t size = pack(g, data);
	char path[4096];
	FILE *fp;
	int ok;

	save_path(1, path, sizeof(path));
	errno = 0;
	fp = fopen(path, "wb");
	ok = fp && fwrite(data, 1, size, fp) == size;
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
	unsigned char data[ADV_SAVE_MAX + 1]; /* +1: percebe arquivo maior */
	char path[4096];
	enum adv_restore_result result;
	size_t n;
	FILE *fp;

	save_path(0, path, sizeof(path));
	fp = fopen(path, "rb");
	if (!fp) {
		complain(ADV_PHRASE_NO_SAVE, path, errno);
		record_load(&tape, NULL, 0);
		return 0;
	}
	n = fread(data, 1, sizeof(data), fp);
	fclose(fp);
	result = adv_import(g, data, n);
	if (result != ADV_RESTORE_OK) {
		complain(result == ADV_RESTORE_NEWER ? ADV_PHRASE_NEWER_SAVE
						     : ADV_PHRASE_BAD_SAVE, path, 0);
		record_load(&tape, NULL, 0);
		return 0;
	}
	record_load(&tape, data, n);
	tell(ADV_PHRASE_LOADED, path);
	return 1;
}

/* ---- textos e opções ----------------------------------------------------- */

#ifdef ADVENT_TEXT_DIR
/* Lê um arquivo do idioma. O conteúdo fica na memória até o fim do programa. */
static char *read_file(const char *lang, const char *name, char *path, size_t len)
{
	const size_t max = 1 << 18;
	char *buf = malloc(max);
	size_t n;
	FILE *fp;

	snprintf(path, len, "%s/%s/%s", ADVENT_TEXT_DIR, lang, name);
	fp = fopen(path, "rb");
	if (!fp || !buf) {
		fprintf(stderr, "%s: %s: %s\n", program, path, strerror(errno));
		return NULL;
	}
	n = fread(buf, 1, max, fp);
	fclose(fp);
	if (n == max) {
		fprintf(stderr, "%s: %s: arquivo grande demais\n", program, path);
		return NULL;
	}
	buf[n] = '\0';
	return buf;
}

static int open_files(const char *lang)
{
	static struct adv_text text;
	static struct adv_lexicon lexicon;
	static char keys[1 << 18];
	struct adv_text_error err;
	char path[4096], *buf;
	int ok;

	buf = read_file(lang, "textos.txt", path, sizeof(path));
	if (!buf)
		return 0;
	ok = adv_text_parse(&text, buf, &err);
	language.text = &text;
	if (ok && strcmp(lang, "en") != 0) {
		buf = read_file(lang, "lexico.txt", path, sizeof(path));
		if (!buf)
			return 0;
		ok = adv_lexicon_parse(&lexicon, buf, keys, sizeof(keys), &err);
		language.lexicon = &lexicon;
	}
	if (!ok)
		fprintf(stderr, "%s: %s:%d: %s\n", program, path, err.line, err.what);
	return ok;
}
#endif

/* 0: idioma desconhecido, ou arquivos ausentes ou com erro */
static int open_language(const char *lang)
{
	int english = strcmp(lang, "en") == 0;

	if (!english && strcmp(lang, "pt_BR") != 0) {
		fprintf(stderr, "%s: --lang pt_BR|en\n", program);
		return 0;
	}
	language.id = lang;
#ifdef ADVENT_TEXT_DIR
	return open_files(lang);
#else
	language.text = english ? &adv_text_en : &adv_text_pt_BR;
	language.lexicon = english ? NULL : &adv_lexicon_pt_BR;
	return 1;
#endif
}

/*
 * Lê uma linha e a devolve como o motor entende, ou NULL no fim da entrada. Em
 * inglês, o resto de uma linha com mais de 79 letras é outro comando (P11).
 */
static const char *read_line(const struct adv_game *g)
{
	static char line[1024];

	if (!language.lexicon) {
		if (!console_gets(line, 80))
			return NULL;
		line[strcspn(line, "\r\n")] = '\0';
		return line;
	}
	if (!console_gets(line, sizeof(line)))
		return NULL;
	if (!strchr(line, '\n')) { /* descarta o resto */
		char rest[256];

		while (console_gets(rest, sizeof(rest)) && !strchr(rest, '\n'))
			;
	}
	line[strcspn(line, "\r\n")] = '\0';
	adv_hear(language.lexicon, (enum adv_pending)g->pending, line, &heard);
	return heard.line;
}

static void trace(const struct adv_game *g, const char *line)
{
	struct adv_command c;

	adv_parse(line, g->fixes, &c);
	if (g->pending == ADV_WAIT_COMMAND && c.kind == ADV_PARSE_COMMAND)
		printf("loc = %d, verb = %d, object = %d, motion = %d\n",
		       (int)g->loc, c.verb, c.object, c.motion);
}

/* ---- reprodução ---------------------------------------------------------- */

/* Mostra uma partida gravada, conferindo o estado a cada entrada */
static int replay(const char *path)
{
	static struct adv_game g;
	static struct record_input in;
	struct recording r;
	enum record_entry e;
	int ok, count = 0;

	ok = record_open(&r, path);
	if (ok) {
		adv_init(&g);
		adv_setup(&g, r.fixes, r.seed);
		adv_start(&g, out(), r.restore);
		ok = record_check(&r, &g);
	}
	while (ok && (e = record_next(&r, &in)) != RECORD_END) {
		if (e == RECORD_ERROR) {
			ok = 0;
			break;
		}
		if (e == RECORD_LINE) {
			release();
			printf("> %s\n", in.line);
			adv_submit(&g, out(), in.line);
		} else {
			adv_load_done(&g, out(), in.size && adv_import(&g, in.data,
						in.size) == ADV_RESTORE_OK);
		}
		ok = record_check(&r, &g);
		++count;
	}
	release();
	fflush(stdout);
	if (ok)
		fprintf(stderr, "%s: %d entradas, tudo igual\n", path, count);
	else
		fprintf(stderr, "%s:%s\n", path, r.error);
	record_close(&r);
	return !ok;
}

/* Valor de "--nome valor" ou "--nome=valor"; NULL se a opção for outra */
static const char *long_option(const char *name, int *argc, char ***argv)
{
	const char *arg = **argv;
	size_t n = strlen(name);

	if (strncmp(arg, name, n) != 0)
		return NULL;
	if (arg[n] == '=')
		return arg + n + 1;
	if (arg[n])
		return NULL;
	if (*argc < 2) {
		fprintf(stderr, "%s: %s: falta o valor\n", program, name);
		exit(2);
	}
	--*argc;
	return *++*argv;
}

/* Muda a cada partida. Só precisa variar: quem joga não a escolhe. */
static uint32_t any_seed(void)
{
	int here;

	return (uint32_t)time(NULL) * 2654435761u ^ (uint32_t)clock() ^
	       (uint32_t)((size_t)&here >> 4);
}

int main(int argc, char *argv[])
{
	static struct adv_game g;
	int restore = 0, debug = 0;
	uint32_t fixes = ADV_RULES_FIXED, seed = 0;
	int seeded = 0;
	const char *value, *record = NULL, *play = NULL, *lang = "pt_BR";
	char unknown[16];
	int unknowns = 0, i;

	if (argc > 0 && argv[0]) {
		const char *s;

		program = argv[0];
		for (s = program; *s; ++s)
			if ((*s == '/' || *s == '\\') && s[1])
				program = s + 1;
	}
	while (--argc > 0 && **++argv == '-') {
		char flag[2] = { 0, 0 };

		if ((value = long_option("--rules", &argc, &argv)) != NULL) {
			if (!adv_rules_parse(value, &fixes)) {
				fprintf(stderr, "%s: --rules corrigido|legado[,+ID|,-ID]...\n",
					program);
				return 2;
			}
			continue;
		}
		if ((value = long_option("--seed", &argc, &argv)) != NULL) {
			char *end;

			seed = (uint32_t)strtoul(value, &end, 10);
			seeded = 1;
			if (*end || end == value) {
				fprintf(stderr, "%s: --seed <0-4294967295>\n", program);
				return 2;
			}
			continue;
		}
		if ((value = long_option("--record", &argc, &argv)) != NULL) {
			record = value;
			continue;
		}
		if ((value = long_option("--replay", &argc, &argv)) != NULL) {
			play = value;
			continue;
		}
		if ((value = long_option("--lang", &argc, &argv)) != NULL) {
			lang = value;
			continue;
		}
		if (strcmp(*argv, "--linear") == 0) {
			held.on = 1;
			continue;
		}
		flag[0] = argv[0][1];
		if (flag[0] == 'r' || flag[0] == 'R')
			restore = 1;
		else if (flag[0] == 'd' || flag[0] == 'D')
			++debug; /* liga com -d -d, como no original */
		else if (unknowns < (int)sizeof(unknown))
			unknown[unknowns++] = flag[0];
	}
	if (!open_language(lang))
		return 2;
	console_open();
	atexit(release); /* o que se disse antes de sair */
	for (i = 0; i < unknowns; ++i) {
		char flag[2] = { 0, 0 };

		flag[0] = unknown[i];
		tell(ADV_PHRASE_BAD_FLAG, flag);
	}
	if (play)
		return replay(play);

	if (!seeded) /* o original usa sempre a mesma (B11) */
		seed = fixes == ADV_RULES_LEGACY ? ADV_LEGACY_SEED : any_seed();
	adv_init(&g);
	adv_setup(&g, fixes, seed);
	if (record && !record_create(&tape, record, &g, restore)) {
		fprintf(stderr, "%s: %s: %s\n", program, record, strerror(errno));
		return 2;
	}
	adv_start(&g, out(), restore);
	record_state(&tape, &g);
	while (g.pending != ADV_OVER) {
		const char *line;

		if (g.pending == ADV_WAIT_LOAD) {
			int loaded = load(&g);

			adv_load_done(&g, out(), loaded);
			record_state(&tape, &g);
			continue;
		}
		if (g.pending == ADV_WAIT_MORE)
			tell(ADV_PHRASE_MORE, NULL);
		else
			put(stdout, "> ", 2);
		release();
		fflush(stdout);
		line = read_line(&g);
		if (!line)
			return 0;
		if (debug > 1)
			trace(&g, line);
		record_line(&tape, line);
		adv_submit(&g, out(), line);
		record_state(&tape, &g);
	}
	record_close(&tape);
	return g.end == ADV_END_SAVED ? save(&g) : -1;
}
