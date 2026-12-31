/*
 * Confere um arquivo de textos e o converte em C, para embutir no executável.
 *
 * Uso: advtextc <textos.txt> [<saída.c> <símbolo>]
 */
#include <stdio.h>
#include <stdlib.h>

#include "advent/text.h"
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

int main(int argc, char *argv[])
{
	static struct adv_text t;
	struct adv_text_error err;
	char *buf;
	FILE *out;
	int i, bad;

	if (argc != 2 && argc != 4) {
		fprintf(stderr, "uso: advtextc <textos.txt> [<saída.c> <símbolo>]\n");
		return 2;
	}
	buf = slurp(argv[1]);
	if (!buf) {
		fprintf(stderr, "%s: não consegui ler\n", argv[1]);
		return 1;
	}
	if (!adv_text_parse(&t, buf, &err)) {
		fprintf(stderr, "%s:%d: %s\n", argv[1], err.line, err.what);
		return 1;
	}
	if (argc == 2)
		return 0;

	out = fopen(argv[2], "wb");
	if (!out) {
		fprintf(stderr, "%s: não consegui gravar\n", argv[2]);
		return 1;
	}
	fprintf(out, "/* Gerado por advtextc. Não edite. */\n"
		     "#include \"advent/text.h\"\n\n"
		     "extern const struct adv_text %s;\n"
		     "const struct adv_text %s = {\n", argv[3], argv[3]);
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
	bad = ferror(out);
	bad |= fclose(out) != 0;
	free(buf);
	return bad ? 1 : 0;
}
