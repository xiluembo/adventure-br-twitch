#include "advent/text.h"

#include <stdio.h>
#include <string.h>

#include "advent/world.h"

/* ---- exibição ------------------------------------------------------------ */

static void put_str(adv_put_fn put, void *ctx, const char *s)
{
	if (s && *s)
		put(ctx, s, strlen(s));
}

/* Parâmetros das frases: {palavra}, {numero} e {sino} */
static void put_phrase(const char *s, const struct adv_speech *say,
		       adv_put_fn put, void *ctx)
{
	while (*s) {
		size_t n = strcspn(s, "{");
		char num[16];

		if (n)
			put(ctx, s, n);
		s += n;
		if (!*s)
			break;
		if (strncmp(s, "{palavra}", 9) == 0) {
			put_str(put, ctx, say->word);
			s += 9;
		} else if (strncmp(s, "{numero}", 8) == 0) {
			snprintf(num, sizeof(num), "%d", say->number);
			put_str(put, ctx, num);
			s += 8;
		} else if (strncmp(s, "{sino}", 6) == 0) {
			put(ctx, "\a", 1);
			s += 6;
		} else {
			put(ctx, s++, 1);
		}
	}
}

void adv_text_render(const struct adv_text *text, const struct adv_speech *say,
		     adv_put_fn put, void *ctx)
{
	switch (say->kind) {
	case ADV_SAY_MESSAGE:
		put_str(put, ctx, text->message[say->id]);
		break;
	case ADV_SAY_PLACE_LONG: /* o "local 0" (A04) não tem texto */
		put_str(put, ctx, text->place_long[say->id]);
		break;
	case ADV_SAY_PLACE_SHORT:
		put_str(put, ctx, text->place_short[say->id]);
		break;
	case ADV_SAY_OBJECT_NAME:
		put_str(put, ctx, text->object_name[say->id]);
		break;
	case ADV_SAY_OBJECT:
		/* logo após a última situação, o original imprime a linha vazia
		 * que sobra no fim do texto do objeto */
		if (say->number == adv_object_states[say->id])
			put(ctx, "\n", 1);
		else
			put_str(put, ctx, text->object[say->id][say->number]);
		break;
	case ADV_SAY_PHRASE:
		put_phrase(text->phrase[say->id], say, put, ctx);
		break;
	case ADV_SAY_VOCAB: {
		size_t n = strlen(say->word);

		put(ctx, say->word, n);
		if (n < 12)
			put(ctx, "            ", 12 - n);
		if (say->number)
			put(ctx, "\n", 1);
		break;
	}
	}
}

/* ---- leitura ------------------------------------------------------------- */

static const char *const phrase_key[] = {
#define X(id, key) key,
	ADV_PHRASES(X)
#undef X
};

static int fail(struct adv_text_error *err, int line, const char *what,
		const char *key)
{
	err->line = line;
	snprintf(err->what, sizeof(err->what), "%s%s%.60s", what,
		 key[0] ? ": " : "", key);
	return 0;
}

/* Lê "<prefixo><número>" e avança. Devolve 0 se o número sair de 1 a max. */
static int number(const char **s, const char *prefix, int max)
{
	size_t n = strlen(prefix);
	int v = 0;

	if (strncmp(*s, prefix, n) != 0)
		return 0;
	for (*s += n; **s >= '0' && **s <= '9' && v <= max; ++*s)
		v = 10 * v + (**s - '0');
	return v <= max ? v : 0;
}

/* Onde guardar o texto de uma chave; NULL se ela não existir */
static const char **slot(struct adv_text *t, const char *key)
{
	const char *s = key;
	int n, i;

	if ((n = number(&s, "loc.", ADV_MAXLOC))) {
		if (strcmp(s, ".longa") == 0)
			return &t->place_long[n];
		if (strcmp(s, ".curta") == 0)
			return &t->place_short[n];
	} else if ((s = key, n = number(&s, "obj.", ADV_NAMED))) {
		if (adv_object_states[n] < 0 || s[0] != '.')
			return NULL;
		if (strcmp(s, ".nome") == 0)
			return &t->object_name[n];
		i = s[1] - '0';
		if (i >= 0 && i < adv_object_states[n] && !s[2])
			return &t->object[n][i];
	} else if ((s = key, n = number(&s, "msg.", ADV_MAXMSG))) {
		if (!*s)
			return &t->message[n];
	} else if (strncmp(key, "ui.", 3) == 0) {
		for (i = 0; i < ADV_PHRASE_COUNT; ++i)
			if (strcmp(key + 3, phrase_key[i]) == 0)
				return &t->phrase[i];
	}
	return NULL;
}

static int complete(const struct adv_text *t, struct adv_text_error *err)
{
	char key[48];
	int i, j;

#define NEED(field, ...)                                                      \
	do {                                                                  \
		if (!(field)) {                                               \
			snprintf(key, sizeof(key), __VA_ARGS__);              \
			return fail(err, 0, "falta a chave", key);            \
		}                                                             \
	} while (0)

	for (i = 1; i <= ADV_MAXLOC; ++i) {
		NEED(t->place_long[i], "loc.%03d.longa", i);
		NEED(t->place_short[i], "loc.%03d.curta", i);
	}
	for (i = 1; i <= ADV_NAMED; ++i) {
		if (adv_object_states[i] < 0)
			continue;
		NEED(t->object_name[i], "obj.%02d.nome", i);
		for (j = 0; j < adv_object_states[i]; ++j)
			NEED(t->object[i][j], "obj.%02d.%d", i, j);
	}
	for (i = 1; i <= ADV_MAXMSG; ++i)
		NEED(t->message[i], "msg.%03d", i);
	for (i = 0; i < ADV_PHRASE_COUNT; ++i)
		NEED(t->phrase[i], "ui.%s", phrase_key[i]);
#undef NEED
	return 1;
}

static void drop_cr(char *s)
{
	char *to = s;

	for (; *s; ++s)
		if (*s != '\r')
			*to++ = *s;
	*to = '\0';
}

int adv_text_parse(struct adv_text *text, char *buf, struct adv_text_error *err)
{
	char *p = buf, *body = NULL;
	int line = 1;

	memset(text, 0, sizeof(*text));
	drop_cr(buf);

	while (*p) {
		char *eol = strchr(p, '\n');
		char *close;
		const char **where;

		if (!eol)
			return fail(err, line, "falta a quebra no fim da linha", "");
		if (*p != '[') {
			p = eol + 1;
			++line;
			continue;
		}

		/* a linha vazia antes de uma chave só separa */
		if (body) {
			if (p == body || p[-1] != '\n' ||
			    (p - 1 != body && p[-2] != '\n'))
				return fail(err, line,
					    "falta a linha vazia antes da chave", "");
			p[-1] = '\0';
		}
		*eol = '\0';
		close = strchr(p, ']'); /* o resto da linha é comentário */
		if (!close)
			return fail(err, line, "falta fechar a chave", p);
		*close = '\0';
		where = slot(text, p + 1);
		if (!where)
			return fail(err, line, "chave desconhecida", p + 1);
		if (*where)
			return fail(err, line, "chave repetida", p + 1);
		*where = body = p = eol + 1;
		++line;
	}
	return complete(text, err);
}

static size_t letters(const char *s, const char *end)
{
	size_t n = 0;

	for (; s < end; ++s)
		n += ((unsigned char)*s & 0xc0) != 0x80;
	return n;
}

void adv_unwrap(char *text)
{
	char *line = text, *eol;

	while ((eol = strchr(line, '\n')) != NULL) {
		const char *next = eol + 1;
		size_t word = strcspn(next, " \n");

		/* a palavra seguinte cabia na linha: a quebra é de propósito */
		if (eol > line && word &&
		    letters(line, eol) + 1 + letters(next, next + word) > ADV_TEXT_WIDTH)
			*eol = ' ';
		line = eol + 1;
	}
}
