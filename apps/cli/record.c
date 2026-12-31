#include "record.h"

#include <stdlib.h>
#include <string.h>

#define HEADER "adventure-gravacao 1"

/* ---- gravar -------------------------------------------------------------- */

int record_create(struct recording *r, const char *path, const struct adv_game *g,
		  int restore)
{
	char rules[ADV_RULES_TEXT];

	memset(r, 0, sizeof(*r));
	r->fp = fopen(path, "wb"); /* as mesmas quebras em todo sistema */
	if (!r->fp)
		return 0;
	adv_rules_format(g->fixes, rules);
	fprintf(r->fp, "%s\nregras %s\nsemente %lu\ninicio %s\n", HEADER, rules,
		(unsigned long)g->seed, restore ? "salva" : "nova");
	return 1;
}

void record_line(struct recording *r, const char *line)
{
	if (r->fp)
		fprintf(r->fp, "> %s\n", line);
}

void record_load(struct recording *r, const unsigned char *data, size_t size)
{
	if (!r->fp)
		return;
	fputs("@ ", r->fp);
	if (!size)
		fputc('-', r->fp);
	while (size--)
		fprintf(r->fp, "%02x", *data++);
	fputc('\n', r->fp);
}

static void format_hash(char out[17], uint64_t h)
{
	int i;

	for (i = 15; i >= 0; --i, h >>= 4)
		out[i] = "0123456789abcdef"[h & 15];
	out[16] = '\0';
}

void record_state(struct recording *r, const struct adv_game *g)
{
	char hash[17];

	if (!r->fp)
		return;
	format_hash(hash, adv_state_hash(g));
	fprintf(r->fp, "= %s\n", hash);
	fflush(r->fp); /* se o programa cair, fica até aqui */
}

/* ---- reproduzir ---------------------------------------------------------- */

static int fail(struct recording *r, const char *what)
{
	snprintf(r->error, sizeof(r->error), "%d: %s", r->line, what);
	return 0;
}

static int read_line(struct recording *r, char *buf, size_t max)
{
	size_t n;

	if (!fgets(buf, (int)max, r->fp))
		return 0;
	++r->line;
	n = strlen(buf);
	while (n && (buf[n - 1] == '\n' || buf[n - 1] == '\r'))
		buf[--n] = '\0';
	return 1;
}

int record_open(struct recording *r, const char *path)
{
	char buf[256], *end;

	memset(r, 0, sizeof(*r));
	r->fp = fopen(path, "rb");
	if (!r->fp)
		return fail(r, "não consegui abrir o arquivo");
	if (!read_line(r, buf, sizeof(buf)) || strcmp(buf, HEADER) != 0)
		return fail(r, "não é uma gravação desta versão");
	if (!read_line(r, buf, sizeof(buf)) || strncmp(buf, "regras ", 7) != 0 ||
	    !adv_rules_parse(buf + 7, &r->fixes))
		return fail(r, "regras desconhecidas");
	if (!read_line(r, buf, sizeof(buf)) || strncmp(buf, "semente ", 8) != 0)
		return fail(r, "falta a semente");
	r->seed = (uint32_t)strtoul(buf + 8, &end, 10);
	if (end == buf + 8 || *end)
		return fail(r, "semente inválida");
	if (!read_line(r, buf, sizeof(buf)))
		return fail(r, "falta o início");
	r->restore = strcmp(buf, "inicio salva") == 0;
	if (!r->restore && strcmp(buf, "inicio nova") != 0)
		return fail(r, "início desconhecido");
	return 1;
}

static int digit(char c)
{
	const char *hex = "0123456789abcdef";
	const char *at = c ? strchr(hex, c) : NULL;

	return at ? (int)(at - hex) : -1;
}

enum record_entry record_next(struct recording *r, struct record_input *in)
{
	static char buf[2 * ADV_SAVE_MAX + 16];
	const char *s = buf + 2;

	if (!read_line(r, buf, sizeof(buf)))
		return RECORD_END;
	if (strncmp(buf, "> ", 2) == 0) {
		size_t n = strlen(s);

		if (n >= sizeof(in->line)) {
			fail(r, "linha longa demais");
			return RECORD_ERROR;
		}
		memcpy(in->line, s, n + 1);
		return RECORD_LINE;
	}
	if (strncmp(buf, "@ ", 2) == 0) {
		in->size = 0;
		if (strcmp(s, "-") == 0)
			return RECORD_LOAD;
		for (; *s; s += 2) {
			int high = digit(s[0]), low = high < 0 ? -1 : digit(s[1]);

			if (low < 0 || in->size >= sizeof(in->data)) {
				fail(r, "partida salva inválida");
				return RECORD_ERROR;
			}
			in->data[in->size++] = (unsigned char)(high << 4 | low);
		}
		return RECORD_LOAD;
	}
	fail(r, "linha desconhecida");
	return RECORD_ERROR;
}

int record_check(struct recording *r, const struct adv_game *g)
{
	char buf[256], hash[17];

	if (!read_line(r, buf, sizeof(buf)) || strncmp(buf, "= ", 2) != 0)
		return fail(r, "falta o hash do estado");
	format_hash(hash, adv_state_hash(g));
	if (strcmp(buf + 2, hash) == 0)
		return 1;
	snprintf(r->error, sizeof(r->error),
		 "%d: a partida ficou diferente da gravada (%s, e não %.20s)", r->line,
		 hash, buf + 2);
	return 0;
}

void record_close(struct recording *r)
{
	if (r->fp)
		fclose(r->fp);
	r->fp = NULL;
}
