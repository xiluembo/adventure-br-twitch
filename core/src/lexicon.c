#include "advent/lexicon.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "advent/world.h"

/* ---- letras --------------------------------------------------------------- */

/* Lê um caractere. Um byte que não é UTF-8 vale por si, como em Latin-1. */
static unsigned next_char(const char **s)
{
	const unsigned char *p = (const unsigned char *)*s;
	unsigned c = *p;
	int more = c >= 0xf0 && c < 0xf5 ? 3 : c >= 0xe0 ? 2 : 1, i;

	++*s;
	if (c < 0xc2 || c >= 0xf5)
		return c;
	c &= 0x3fu >> more;
	for (i = 1; i <= more; ++i) {
		if ((p[i] & 0xc0) != 0x80)
			return *p;
		c = c << 6 | (p[i] & 0x3f);
	}
	*s += more;
	return c;
}

static int put_char(char *out, unsigned c)
{
	int n = c < 0x80 ? 0 : c < 0x800 ? 1 : c < 0x10000 ? 2 : 3, i;

	if (!n) {
		out[0] = (char)c;
		return 1;
	}
	for (i = n; i > 0; --i, c >>= 6)
		out[i] = (char)(0x80 | (c & 0x3f));
	out[0] = (char)((0xff00 >> (n + 1) & 0xff) | c);
	return n + 1;
}

/* Sem acento e em minúscula; 0 para o acento que vem separado da letra */
static unsigned plain(unsigned c)
{
	/* de À (U+00C0) a ß, e o mesmo para as minúsculas */
	static const char latin[] = "aaaaaa*ceeeeiiii*nooooo*ouuuuy**";

	if (c >= 'A' && c <= 'Z')
		return c - 'A' + 'a';
	if (c >= 0x300 && c <= 0x36f)
		return 0;
	if (c >= 0xc0 && c <= 0xff && latin[(c - 0xc0) % 32] != '*')
		return (unsigned char)latin[(c - 0xc0) % 32];
	return c;
}

void adv_fold(char *out, size_t size, const char *s)
{
	size_t n = 0;

	while (*s && n + 4 < size) {
		unsigned c = plain(next_char(&s));

		if (c)
			n += (size_t)put_char(out + n, c);
	}
	out[n] = '\0';
}

/* ---- leitura do arquivo --------------------------------------------------- */

static int fail(struct adv_text_error *err, int line, const char *what, const char *word)
{
	err->line = line;
	snprintf(err->what, sizeof(err->what), "%s%s%.40s", what, word[0] ? ": " : "",
		 word);
	return 0;
}

static char *trim(char *s)
{
	char *end;

	while (*s == ' ' || *s == '\t' || *s == '\r')
		++s;
	end = s + strlen(s);
	while (end > s && (end[-1] == ' ' || end[-1] == '\t' || end[-1] == '\r'))
		*--end = '\0';
	return s;
}

static int known(const char *english)
{
	int i;

	for (i = 0; i < adv_vocab_size; ++i)
		if (strcmp(adv_vocab[i].text, english) == 0)
			return 1;
	return 0;
}

/* Uma palavra do original, ou duas */
static int valid_english(const char *s)
{
	char first[ADV_WORDSIZE];
	const char *space = strchr(s, ' ');

	if (known(s))
		return 1;
	if (!space || (size_t)(space - s) >= sizeof(first))
		return 0;
	memcpy(first, s, (size_t)(space - s));
	first[space - s] = '\0';
	return known(first) && known(space + 1);
}

/* Palavras mágicas, novas e gastas, e a marca Y2 */
static int is_magic(const char *english)
{
	int code = adv_vocab_code(english, 0);

	return code == 62 || code == 65 || code == 71 || code == 55 ||
	       code == 2000 + FOO || (code > 3000 && code <= 3005) || code == 3050;
}

static int by_key(const void *a, const void *b)
{
	return strcmp(((const struct adv_form *)a)->key,
		      ((const struct adv_form *)b)->key);
}

struct keys {
	char  *next;
	size_t left;
};

static const char *new_key(struct keys *k, const char *show)
{
	char *key = k->next;
	size_t n;

	if (k->left < 4 * strlen(show) + 8)
		return NULL;
	adv_fold(key, k->left, show);
	n = strlen(key) + 1;
	k->next += n;
	k->left -= n;
	return key;
}

static int read_list(const char **list, int max, char *s, struct keys *keys)
{
	int n = 0;

	for (s = strtok(s, ","); s; s = strtok(NULL, ","))
		if (n >= max - 1 || !(list[n++] = new_key(keys, trim(s))))
			return 0;
	return n > 0;
}

/* "forma/variação:f" */
static int read_group(struct adv_lexicon *lex, char *s, const char *english, int first,
		      struct keys *keys, struct adv_text_error *err, int line)
{
	char *sign = strchr(s, ':'), *next;
	char gender = 0, plural = 0, head = first ? 2 : 1;

	if (sign) {
		*sign++ = '\0';
		gender = *sign;
		plural = sign[0] && sign[1] == 'p' && !sign[2];
		if ((gender != 'm' && gender != 'f') || (sign[1] && !plural))
			return fail(err, line, "sinal desconhecido", sign);
	}
	for (; s; s = next, head = 0) {
		struct adv_form *f;

		next = strchr(s, '/');
		if (next)
			*next++ = '\0';
		s = trim(s);
		if (!*s)
			return fail(err, line, "forma vazia", english);
		if (head == 2 && strchr(s, ' '))
			return fail(err, line, "a forma principal tem duas palavras", s);
		if (lex->count == ADV_MAX_FORMS)
			return fail(err, line, "formas demais", s);
		f = &lex->form[lex->count++];
		f->show = s;
		f->english = english;
		f->gender = gender;
		f->plural = plural;
		f->head = head;
		f->magic = (char)is_magic(english);
		f->key = new_key(keys, s);
		if (!f->key)
			return fail(err, line, "falta espaço", s);
	}
	return 1;
}

static int read_line(struct adv_lexicon *lex, char *s, struct keys *keys,
		     struct adv_text_error *err, int line)
{
	char *equals = strchr(s, '='), *english, *next;
	int first, i;

	if (!equals)
		return fail(err, line, "falta o sinal =", s);
	*equals = '\0';
	english = trim(s);
	s = equals + 1;

	if (*english == '@') {
		int ok = strcmp(english, "@ignorar") == 0 ?
				 read_list(lex->ignored, ADV_MAX_IGNORED, s, keys) :
			 strcmp(english, "@sim") == 0 ? read_list(lex->yes, 8, s, keys) :
			 strcmp(english, "@nao") == 0 ? read_list(lex->no, 8, s, keys) : 0;

		return ok ? 1 : fail(err, line, "lista inválida", english);
	}
	if (!valid_english(english))
		return fail(err, line, "palavra que o original não tem", english);
	for (i = 0; i < lex->count; ++i)
		if (strcmp(lex->form[i].english, english) == 0)
			return fail(err, line, "palavra repetida", english);
	/* só a palavra inteira do original precisa de uma forma simples */
	first = known(english);
	for (; s; s = next, first = 0) {
		next = strchr(s, ',');
		if (next)
			*next++ = '\0';
		if (!read_group(lex, s, english, first, keys, err, line))
			return 0;
	}
	return 1;
}

/* Nenhuma forma repetida, e nenhum conceito do original de fora */
static int complete(const struct adv_lexicon *lex, struct adv_text_error *err)
{
	int i, j;

	for (i = 1; i < lex->count; ++i)
		if (strcmp(lex->form[i - 1].key, lex->form[i].key) == 0)
			return fail(err, 0, "forma repetida", lex->form[i].show);
	for (i = 0; i < adv_vocab_size; ++i) {
		int code = adv_vocab_code(adv_vocab[i].text, 0);
		int found = code < 0; /* fora de ordem: nem o original a acha */

		for (j = 0; j < lex->count && !found; ++j)
			found = known(lex->form[j].english) &&
				adv_vocab_code(lex->form[j].english, 0) == code;
		if (!found)
			return fail(err, 0, "falta traduzir", adv_vocab[i].text);
	}
	if (!lex->yes[0] || !lex->no[0] || !lex->ignored[0])
		return fail(err, 0, "falta @sim, @nao ou @ignorar", "");
	return 1;
}

int adv_lexicon_parse(struct adv_lexicon *lex, char *buf, char *keys, size_t size,
		      struct adv_text_error *err)
{
	struct keys k;
	char *s, *next;
	int line = 0;

	memset(lex, 0, sizeof(*lex));
	k.next = keys;
	k.left = size;
	for (s = buf; s; s = next) {
		++line;
		next = strchr(s, '\n');
		if (next)
			*next++ = '\0';
		s = trim(s);
		if (*s && *s != '#' && !read_line(lex, s, &k, err, line))
			return 0;
	}
	qsort(lex->form, (size_t)lex->count, sizeof(lex->form[0]), by_key);
	return complete(lex, err);
}

const struct adv_form *adv_lexicon_main(const struct adv_lexicon *lex,
					const char *english)
{
	const struct adv_form *same = NULL;
	int code = adv_vocab_code(english, 0), i;

	for (i = 0; i < lex->count; ++i) {
		const struct adv_form *f = &lex->form[i];

		if (f->head != 2)
			continue;
		if (strcmp(f->english, english) == 0)
			return f;
		if (code >= 0 && adv_vocab_code(f->english, 0) == code)
			same = f;
	}
	return same;
}

/* ---- entrada -------------------------------------------------------------- */

#define MAX_TOKENS 32

struct tokens {
	char key[MAX_TOKENS][64];
	char raw[MAX_TOKENS][64];
	int  count;
};

static int separates(unsigned c)
{
	/* espaços, pontuação ASCII, espaço rígido, aspas e travessões */
	return c <= ' ' || (c < 0x80 && strchr(".,;:!\"'()[]{}-_/\\*", (int)c)) ||
	       c == 0x7f || c == 0xa0 || c == 0xa1 || c == 0xbf || c == 0xab ||
	       c == 0xbb || (c >= 0x2000 && c <= 0x206f);
}

static void words(const char *s, struct tokens *t)
{
	size_t n = 0;

	t->count = 0;
	for (;;) {
		unsigned c = *s ? next_char(&s) : 0;

		if (c && !separates(c)) {
			if (n + 5 < sizeof(t->raw[0]))
				n += (size_t)put_char(t->raw[t->count] + n, c);
			continue;
		}
		while (n > 1 && t->raw[t->count][n - 1] == '?')
			--n;
		t->raw[t->count][n] = '\0';
		if (n) {
			adv_fold(t->key[t->count], sizeof(t->key[0]), t->raw[t->count]);
			if (t->key[t->count][0] && ++t->count == MAX_TOKENS)
				return;
		}
		n = 0;
		if (!c)
			return;
	}
}

/* "?" só é palavra (ajuda) quando não há outra */
static void split(const char *s, struct tokens *t)
{
	int i, n = 0;

	words(s, t);
	for (i = 0; i < t->count; ++i) {
		if (strcmp(t->key[i], "?") == 0)
			continue;
		if (n != i) {
			strcpy(t->key[n], t->key[i]);
			strcpy(t->raw[n], t->raw[i]);
		}
		++n;
	}
	if (n)
		t->count = n;
}

static int listed(const char *const *list, const char *key)
{
	for (; *list; ++list)
		if (strcmp(*list, key) == 0)
			return 1;
	return 0;
}

/* Quantas palavras da linha a forma ocupa a partir de i; 0 se não for ela */
static int match(const struct adv_lexicon *lex, const char *form,
		 const struct tokens *t, int i)
{
	int start = i;

	for (;;) {
		char word[64];
		size_t n = strcspn(form, " ");

		snprintf(word, sizeof(word), "%.*s", (int)n, form);
		if (i < t->count && strcmp(t->key[i], word) == 0) {
			++i;
			if (!form[n])
				return i - start;
			form += n + 1;
		} else if (i > start && i < t->count && listed(lex->ignored, t->key[i])) {
			++i; /* no meio, "de", "na"... podem sobrar ou faltar */
		} else if (i > start && form[n] && listed(lex->ignored, word)) {
			form += n + 1;
		} else {
			return 0;
		}
	}
}

/* A primeira forma a partir de key, na ordem. As que começam com key vêm em seguida. */
static int seek(const struct adv_lexicon *lex, const char *key)
{
	int lo = 0, hi = lex->count;

	while (lo < hi) {
		int mid = (lo + hi) / 2;

		if (strcmp(lex->form[mid].key, key) < 0)
			lo = mid + 1;
		else
			hi = mid;
	}
	return lo;
}

/* A forma mais comprida que começa em i */
static const struct adv_form *longest(const struct adv_lexicon *lex,
				      const struct tokens *t, int i, int *used)
{
	const struct adv_form *best = NULL;
	size_t len = strlen(t->key[i]);
	int j;

	*used = 0;
	for (j = seek(lex, t->key[i]); j < lex->count; ++j) {
		if (strncmp(lex->form[j].key, t->key[i], len) != 0)
			break;

		int n = match(lex, lex->form[j].key, t, i);

		if (n > *used) {
			*used = n;
			best = &lex->form[j];
		}
	}
	return best;
}

static int same_meaning(const char *a, const char *b)
{
	int code = adv_vocab_code(a, 0);

	return strcmp(a, b) == 0 || (code >= 0 && code == adv_vocab_code(b, 0));
}

/* Uma palavra incompleta, com quatro letras ou mais, que só pode ser uma coisa */
static const struct adv_form *completed(const struct adv_lexicon *lex, const char *key)
{
	const struct adv_form *found = NULL;
	size_t n = strlen(key);
	int j;

	if (n < 4)
		return NULL;
	for (j = seek(lex, key); j < lex->count; ++j) {
		const struct adv_form *f = &lex->form[j];

		if (strncmp(f->key, key, n) != 0)
			break;
		if (f->magic || strchr(f->key, ' '))
			continue;
		if (found && !same_meaning(found->english, f->english))
			return NULL;
		if (!found || f->head > found->head)
			found = f;
	}
	return found;
}

/* A próxima palavra que conta. Devolve quantas consumiu, 0 no fim da linha. */
static int next_word(const struct adv_lexicon *lex, const struct tokens *t, int i,
		     const struct adv_form **form, int *at)
{
	int start = i, used;

	for (;; ++i) {
		if (i >= t->count)
			return 0;
		*form = longest(lex, t, i, &used);
		*at = i;
		/* "o", "no", "se" e "so" são direções no fim da linha */
		if (listed(lex->ignored, t->key[i]) && used < 2) {
			if (i + 1 < t->count || !*form)
				continue;
		}
		if (!*form) {
			used = 1;
			*form = completed(lex, t->key[i]);
		}
		return i + used - start;
	}
}

/* Palavra que o original não conhece. Não pode vir a ser conhecida por acaso. */
#define UNKNOWN "-"

static void copy(char *to, size_t size, const char *from)
{
	size_t n = strlen(from);

	if (n >= size) {
		n = size - 1;
		while (n && (from[n] & 0xc0) == 0x80) /* não parte uma letra */
			--n;
	}
	memcpy(to, from, n);
	to[n] = '\0';
}

static void set_word(struct adv_heard *h, int i, const char *english, const char *show,
		     const struct adv_form *f)
{
	copy(h->word[i].english, sizeof(h->word[i].english), english);
	copy(h->word[i].show, sizeof(h->word[i].show), show);
	h->word[i].gender = f ? f->gender : 0;
	h->word[i].plural = f ? f->plural : 0;
}

/*
 * O que se diz não precisa fazer sentido, e é repetido como foi digitado. Uma palavra
 * do inglês não pode fazer efeito aqui: o hífen evita que o motor a reconheça.
 */
static void set_said(struct adv_heard *h, const struct adv_form *f, const char *raw)
{
	char low[2 * ADV_WORDSIZE] = "-";
	size_t n;

	if (f && !strchr(f->english, ' ')) {
		set_word(h, 1, f->english, raw, NULL);
		return;
	}
	copy(low + 1, sizeof(low) - 1, raw);
	for (n = 1; low[n]; ++n) /* como o motor faz */
		if (low[n] >= 'A' && low[n] <= 'Z')
			low[n] = (char)(low[n] - 'A' + 'a');
	set_word(h, 1, known(low + 1) ? low : low + 1, raw, NULL);
}

static void hear_answer(const struct adv_lexicon *lex, const struct tokens *t,
			struct adv_heard *h)
{
	const char *key = t->count ? t->key[0] : "";
	int yes = t->count == 1 && listed(lex->yes, key);
	int no = t->count == 1 && listed(lex->no, key);

	/* sem ser sim nem não, só a primeira letra importa, e só no legado (P02) */
	h->whole = (char)(yes || no);
	strcpy(h->line, yes ? "y" : no ? "n" : key[0] == 'n' ? "n-" : key[0] ? "-" : "");
}

void adv_hear(const struct adv_lexicon *lex, enum adv_pending pending,
	      const char *line, struct adv_heard *h)
{
	struct tokens t;
	const struct adv_form *f = NULL;
	const char *space;
	int i = 0, at = 0, word, used;

	memset(h, 0, sizeof(*h));
	split(line, &t);
	h->whole = 1;
	if (pending == ADV_WAIT_YESNO) {
		hear_answer(lex, &t, h);
		return;
	}

	for (word = 0; word < 2; ++word, i += used) {
		int says = word && strcmp(h->word[0].english, "say") == 0;

		used = next_word(lex, &t, i, &f, &at);
		if (!used)
			break;
		if (!f)
			h->whole = 0;
		if (says)
			set_said(h, f, f && !strchr(f->english, ' ') &&
				       strchr(f->show, ' ') ? f->show : t.raw[at]);
		else if (!f)
			set_word(h, word, UNKNOWN, t.raw[at], NULL);
		else if ((space = strchr(f->english, ' ')) == NULL)
			set_word(h, word, f->english, f->show, f);
		else { /* vale por duas palavras do original */
			set_word(h, word, f->english, "", NULL);
			h->word[word].english[space - f->english] = '\0';
			if (word == 0) {
				set_word(h, 1, space + 1, "", NULL);
				i += used;
				break;
			}
		}
	}
	/* o resto não muda o comando: "jogar machado no anão" */
	for (; (used = next_word(lex, &t, i, &f, &at)) != 0; i += used)
		if (!f)
			h->whole = 0;
	if (!h->word[0].english[0])
		h->whole = 0;
	if (t.count && !h->word[0].english[0]) /* só "a", "de"... */
		set_word(h, 0, UNKNOWN, t.raw[0], NULL);
	snprintf(h->line, sizeof(h->line), "%s%s%s", h->word[0].english,
		 h->word[1].english[0] ? " " : "", h->word[1].english);
}

/* ---- saída ---------------------------------------------------------------- */

struct shown {
	const char *text;
	char gender, plural;
};

/* Como o jogador disse; se a palavra não veio dele, a forma principal */
static struct shown show_word(const struct adv_language *lang,
			      const struct adv_heard *heard, const char *english)
{
	struct shown s = { "", 0, 0 };
	const struct adv_form *f;
	int i;

	if (!english)
		return s;
	s.text = english;
	for (i = 0; heard && i < 2; ++i) {
		if (heard->word[i].show[0] &&
		    strcmp(heard->word[i].english, english) == 0) {
			s.text = heard->word[i].show;
			s.gender = heard->word[i].gender;
			s.plural = heard->word[i].plural;
			return s;
		}
	}
	if (*english == '-') /* set_said(), em uma partida gravada */
		s.text = english + 1;
	f = adv_lexicon_main(lang->lexicon, english);
	if (f) {
		s.text = f->show;
		s.gender = f->gender;
		s.plural = f->plural;
	}
	return s;
}

static void put_str(adv_put_fn put, void *ctx, const char *s)
{
	if (*s)
		put(ctx, s, strlen(s));
}

static void put_phrase(const struct adv_language *lang, const struct adv_heard *heard,
		       const struct adv_speech *say, adv_put_fn put, void *ctx)
{
	/* o caminho de um arquivo e a opção digitada não são do vocabulário */
	int word = say->id < ADV_PHRASE_MORE;
	struct shown w = { "", 0, 0 };
	const char *s = lang->text->phrase[say->id];
	char num[16];

	if (word)
		w = show_word(lang, heard, say->word);
	else if (say->word)
		w.text = say->word;
	if (word && !*w.text)
		w.text = "isso";
	snprintf(num, sizeof(num), "%d", say->number);

	while (*s) {
		size_t n = strcspn(s, "{"), len;

		if (n)
			put(ctx, s, n);
		s += n;
		if (!*s)
			break;
		len = strcspn(s, "}") + 1;
		if (strncmp(s, "{palavra}", len) == 0)
			put_str(put, ctx, w.text);
		else if (strncmp(s, "{numero}", len) == 0)
			put_str(put, ctx, num);
		else if (strncmp(s, "{sino}", len) == 0)
			put_str(put, ctx, "\a");
		else if (strncmp(s, "{o}", len) == 0)
			put_str(put, ctx, w.gender == 'm' ? w.plural ? "os " : "o " :
					  w.gender == 'f' ? w.plural ? "as " : "a " : "");
		else if (strncmp(s, "{nenhum}", len) == 0)
			put_str(put, ctx, w.plural ? "" : w.gender == 'm' ? "nenhum " :
					  w.gender == 'f' ? "nenhuma " : "");
		else
			put(ctx, s, len);
		s += len;
	}
}

/* Só palavras simples, para caber nas colunas */
static int in_list(const struct adv_form *f)
{
	int code = adv_vocab_code(f->english, 0);

	return f->head && !strchr(f->show, ' ') && code >= 0 && (code / 1000 == WORD_MOTION || code / 1000 == WORD_VERB);
}

/*
 * A lista de palavras. O motor manda uma por vez, na ordem do inglês, e para a cada
 * vinte linhas. Aqui cada uma delas dá lugar à sua parte da lista do idioma.
 */
static void put_vocab(const struct adv_lexicon *lex, const struct adv_speech *say,
		      adv_put_fn put, void *ctx)
{
	int total = 0, before = 0, forms = 0, rows, i, from, to, at = 0;

	for (i = 0; i < adv_vocab_size; ++i) {
		int type = adv_vocab[i].code / 1000;

		if (type != WORD_MOTION && type != WORD_VERB)
			continue;
		++total;
		before += i < say->id;
	}
	for (i = 0; i < lex->count; ++i)
		forms += in_list(&lex->form[i]);
	rows = (forms + 4) / 5; /* sempre linhas inteiras, por causa das pausas */
	from = before * rows / total * 5;
	to = (before + 1) * rows / total * 5;

	for (i = 0; i < lex->count; ++i) {
		const char *s = lex->form[i].show;
		int width = 0;

		if (!in_list(&lex->form[i]))
			continue;
		if (at >= from && at < to) {
			put_str(put, ctx, s);
			for (; *s; ++s)
				width += (*s & 0xc0) != 0x80;
			if (at % 5 == 4 || at == forms - 1)
				put(ctx, "\n", 1);
			else
				put(ctx, "               ",
				    width < 15 ? (size_t)(15 - width) : 1);
		}
		++at;
	}
}

void adv_language_render(const struct adv_language *lang, const struct adv_heard *heard,
			 const struct adv_speech *say, adv_put_fn put, void *ctx)
{
	if (lang->lexicon && say->kind == ADV_SAY_PHRASE)
		put_phrase(lang, heard, say, put, ctx);
	else if (lang->lexicon && say->kind == ADV_SAY_VOCAB)
		put_vocab(lang->lexicon, say, put, ctx);
	else
		adv_text_render(lang->text, say, put, ctx);
}
