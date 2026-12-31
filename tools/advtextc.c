/*
 * Confere um arquivo de textos ou de vocabulário e o converte em C, para embutir no
 * executável.
 *
 * Uso: advtextc <textos.txt> [<saída.c> <símbolo>]
 *      advtextc --lexico <lexico.txt> [<saída.c> <símbolo>]
 *      advtextc --vocabulario <lexico.txt> <saída.md>
 */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "advent/lexicon.h"
#include "advent/world.h"

static char *slurp(const char *path)
{
	FILE *fp = fopen(path, "rb");
	char *buf = NULL;
	long n;

	if (!fp)
		return NULL;
	if (fseek(fp, 0, SEEK_END) == 0 && (n = ftell(fp)) >= 0 &&
	    fseek(fp, 0, SEEK_SET) == 0 && (buf = malloc((size_t)n + 1))) {
		buf[fread(buf, 1, (size_t)n, fp)] = '\0';
	}
	fclose(fp);
	return buf;
}

static void literal(FILE *out, const char *s)
{
	if (!s) {
		fputs("\t0,\n", out);
		return;
	}
	fputs("\t\"", out);
	for (; *s; ++s) {
		unsigned char c = (unsigned char)*s;

		if (c == '\n')
			fputs(s[1] ? "\\n\"\n\t\"" : "\\n", out);
		else if (c == '"' || c == '\\' || c == '?')
			fprintf(out, "\\%c", c);
		else if (c < 32 || c > 126)
			fprintf(out, "\\%03o", c);
		else
			fputc(c, out);
	}
	fputs("\",\n", out);
}

static void list(FILE *out, const char *name, const char *const *v, int n)
{
	int i;

	fprintf(out, ".%s = {\n", name);
	for (i = 0; i < n; ++i)
		literal(out, v[i]);
	fputs("},\n", out);
}

static FILE *create(const char *path)
{
	FILE *out = fopen(path, "wb");

	if (!out)
		fprintf(stderr, "%s: não consegui gravar\n", path);
	return out;
}

static int finish(FILE *out)
{
	int bad = ferror(out);

	return fclose(out) != 0 || bad;
}

/* ---- textos --------------------------------------------------------------- */

static int texts(const char *in, char *buf, const char *to, const char *symbol)
{
	static struct adv_text t;
	struct adv_text_error err;
	FILE *out;
	int i;

	if (!adv_text_parse(&t, buf, &err)) {
		fprintf(stderr, "%s:%d: %s\n", in, err.line, err.what);
		return 1;
	}
	if (!to)
		return 0;
	out = create(to);
	if (!out)
		return 1;
	fprintf(out, "/* Gerado por advtextc. Não edite. */\n"
		     "#include \"advent/text.h\"\n\n"
		     "extern const struct adv_text %s;\n"
		     "const struct adv_text %s = {\n", symbol, symbol);
	list(out, "place_long", t.place_long, ADV_MAXLOC + 1);
	list(out, "place_short", t.place_short, ADV_MAXLOC + 1);
	list(out, "object_name", t.object_name, ADV_NAMED + 1);
	fputs(".object = {\n", out);
	for (i = 0; i <= ADV_NAMED; ++i) {
		int j;

		fputs("{\n", out);
		for (j = 0; j < ADV_MAX_STATES; ++j)
			literal(out, t.object[i][j]);
		fputs("},\n", out);
	}
	fputs("},\n", out);
	list(out, "message", t.message, ADV_MAXMSG + 1);
	list(out, "phrase", t.phrase, ADV_PHRASE_COUNT);
	fputs("};\n", out);
	return finish(out);
}

/* ---- vocabulário ---------------------------------------------------------- */

static int used(const char *const *v, int max)
{
	int n = 0;

	while (n < max && v[n])
		++n;
	return n;
}

static int lexicon_c(const struct adv_lexicon *lex, const char *to, const char *symbol)
{
	FILE *out = create(to);
	int i;

	if (!out)
		return 1;
	fprintf(out, "/* Gerado por advtextc. Não edite. */\n"
		     "#include \"advent/lexicon.h\"\n\n"
		     "extern const struct adv_lexicon %s;\n"
		     "const struct adv_lexicon %s = {\n.count = %d,\n.form = {\n",
		symbol, symbol, lex->count);
	for (i = 0; i < lex->count; ++i) {
		const struct adv_form *f = &lex->form[i];

		fputs("{\n", out);
		literal(out, f->key);
		literal(out, f->show);
		literal(out, f->english);
		fprintf(out, "\t%d, %d, %d, %d },\n", f->gender, f->plural, f->head,
			f->magic);
	}
	fputs("},\n", out);
	list(out, "ignored", lex->ignored, used(lex->ignored, ADV_MAX_IGNORED));
	list(out, "yes", lex->yes, used(lex->yes, 8));
	list(out, "no", lex->no, used(lex->no, 8));
	fputs("};\n", out);
	return finish(out);
}

/* Todas as formas de um conceito, a principal primeiro */
static void forms(FILE *out, const struct adv_lexicon *lex, const char *english)
{
	int head, i, first = 1;

	for (head = 2; head >= 0; --head) {
		for (i = 0; i < lex->count; ++i) {
			const struct adv_form *f = &lex->form[i];

			if (f->head != head || strcmp(f->english, english) != 0)
				continue;
			fprintf(out, "%s%s%s%s", first ? "" : ", ", head == 2 ? "**" : "",
				f->show, head == 2 ? "**" : "");
			first = 0;
		}
	}
}

static int lexicon_md(const struct adv_lexicon *lex, const char *to)
{
	static const char *const titles[] = { "Movimentos e lugares", "Objetos", "Ações",
					      "Respostas prontas" };
	FILE *out = create(to);
	int type, i, j;

	if (!out)
		return 1;
	fputs("# Vocabulário\n\n"
	      "<!-- Gerado de data/lang/pt_BR/lexico.txt. Não edite: veja \"Vocabulário\" em"
	      " ARQUITETURA.md -->\n\n"
	      "Tudo o que o jogo entende em português. **Contém revelações.** Acentos e\n"
	      "maiúsculas não fazem diferença. A primeira palavra é a principal. Palavras\n"
	      "incompletas, com 4 letras ou mais, valem se só puderem ser uma coisa.\n", out);
	for (type = 0; type < 4; ++type) {
		fprintf(out, "\n## %s\n\n| Original | Português |\n|---|---|\n",
			titles[type]);
		for (i = 0; i < adv_vocab_size; ++i) {
			const char *word = adv_vocab[i].text;
			int code = adv_vocab_code(word, 0), found = 0;

			for (j = 0; j < lex->count; ++j)
				found |= strcmp(lex->form[j].english, word) == 0;
			if (!found || code / 1000 != type ||
			    (i && strcmp(adv_vocab[i - 1].text, word) == 0))
				continue;
			fprintf(out, "| %s | ", word);
			forms(out, lex, word);
			fputs(" |\n", out);
		}
	}
	fputs("\n## Expressões que valem por duas palavras do original\n\n"
	      "| Original | Português |\n|---|---|\n", out);
	for (i = 0; i < lex->count; ++i) {
		const char *word = lex->form[i].english;
		int seen = 0;

		if (!strchr(word, ' '))
			continue;
		for (j = 0; j < i; ++j)
			seen |= strcmp(lex->form[j].english, word) == 0;
		if (seen)
			continue;
		fprintf(out, "| %s | ", word);
		forms(out, lex, word);
		fputs(" |\n", out);
	}
	fputs("\n## Ignoradas\n\nQuando há outra palavra depois:", out);
	for (i = 0; lex->ignored[i]; ++i)
		fprintf(out, "%s%s", i ? ", " : " ", lex->ignored[i]);
	fputs(".\n", out);
	return finish(out);
}

int main(int argc, char *argv[])
{
	static struct adv_lexicon lex;
	struct adv_text_error err;
	const char *in;
	char *buf, *keys;
	size_t size;
	int lexico, doc, bad;

	lexico = argc > 1 && strcmp(argv[1], "--lexico") == 0;
	doc = argc > 1 && strcmp(argv[1], "--vocabulario") == 0;
	argc -= lexico || doc;
	argv += lexico || doc;
	if (doc ? argc != 3 : argc != 2 && argc != 4) {
		fprintf(stderr, "uso: advtextc [--lexico] <arquivo> [<saída.c> <símbolo>]\n"
				"     advtextc --vocabulario <lexico.txt> <saída.md>\n");
		return 2;
	}
	in = argv[1];
	buf = slurp(in);
	if (!buf) {
		fprintf(stderr, "%s: não consegui ler\n", in);
		return 1;
	}
	if (!lexico && !doc) {
		bad = texts(in, buf, argc == 4 ? argv[2] : NULL, argv[3 * (argc == 4)]);
		free(buf);
		return bad;
	}

	size = 4 * strlen(buf) + 256;
	keys = malloc(size);
	bad = !keys;
	if (keys && !adv_lexicon_parse(&lex, buf, keys, size, &err)) {
		fprintf(stderr, "%s:%d: %s\n", in, err.line, err.what);
		bad = 1;
	}
	if (!bad && doc)
		bad = lexicon_md(&lex, argv[2]);
	else if (!bad && argc == 4)
		bad = lexicon_c(&lex, argv[2], argv[3]);
	free(keys);
	free(buf);
	return bad;
}
