/*
 * O português: a troca de palavras, os textos e a equivalência com o inglês.
 */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "advent/text_en.h"
#include "advent/text_pt_BR.h"
#include "advent/world.h"
#include "duo.h"
#include "scenes.h"

static int failures;

#define CHECK(cond)                                                           \
	do {                                                                  \
		if (!(cond)) {                                                \
			printf("%s:%d: %s\n", __FILE__, __LINE__, #cond);     \
			++failures;                                           \
		}                                                             \
	} while (0)

static const struct adv_lexicon *const lex = &adv_lexicon_pt_BR;
static const struct adv_language portuguese = { "pt_BR", &adv_text_pt_BR,
						&adv_lexicon_pt_BR };

struct buffer {
	char   s[1 << 14];
	size_t len;
};

static void put(void *ctx, const char *s, size_t len)
{
	struct buffer *b = ctx;

	if (len > sizeof(b->s) - 1 - b->len)
		len = sizeof(b->s) - 1 - b->len;
	memcpy(b->s + b->len, s, len);
	b->len += len;
	b->s[b->len] = '\0';
}

static int is_ignored(const char *key)
{
	int i;

	for (i = 0; lex->ignored[i]; ++i)
		if (strcmp(lex->ignored[i], key) == 0)
			return 1;
	return 0;
}

static int hears(enum adv_pending pending, const char *line, const char *expected)
{
	struct adv_heard h;

	adv_hear(lex, pending, line, &h);
	if (strcmp(h.line, expected) == 0)
		return 1;
	printf("\"%s\": \"%s\", e não \"%s\"\n", line, h.line, expected);
	++failures;
	return 0;
}

/* ---- vocabulário ---------------------------------------------------------- */

/* As mesmas letras em outra codificação: 1, Latin-1; 2, acento separado da letra */
static void recode(char *out, const char *s, int how)
{
	static const char *const marks[] = { "\xcc\x80", "\xcc\x81", "\xcc\x82",
					     "\xcc\x83", "\xcc\x88", "\xcc\xa7" };
	/* à á â ã ç é ê í ó ô õ ú ü, sem o byte 0xc3 */
	static const struct { unsigned char c; char base, mark; } letters[] = {
		{ 0xa0, 'a', 0 }, { 0xa1, 'a', 1 }, { 0xa2, 'a', 2 }, { 0xa3, 'a', 3 },
		{ 0xa7, 'c', 5 }, { 0xa9, 'e', 1 }, { 0xaa, 'e', 2 }, { 0xad, 'i', 1 },
		{ 0xb3, 'o', 1 }, { 0xb4, 'o', 2 }, { 0xb5, 'o', 3 }, { 0xba, 'u', 1 },
		{ 0xbc, 'u', 4 }
	};
	size_t i, n = sizeof(letters) / sizeof(letters[0]);

	for (; *s; ++s) {
		if ((unsigned char)*s != 0xc3) {
			*out++ = *s;
			continue;
		}
		++s;
		if (how == 1) {
			*out++ = (char)((unsigned char)*s + 0x40);
			continue;
		}
		for (i = 0; i < n && letters[i].c != (unsigned char)*s; ++i)
			;
		if (i == n) {
			printf("letra sem par na tabela do teste: %s\n", s - 1);
			++failures;
			continue;
		}
		*out++ = letters[i].base;
		memcpy(out, marks[(int)letters[i].mark], 2);
		out += 2;
	}
	*out = '\0';
}

static void upper(char *s)
{
	for (; *s; ++s) {
		if (*s >= 'a' && *s <= 'z')
			*s -= 32;
		else if ((unsigned char)*s == 0xc3 && (unsigned char)s[1] >= 0xa0)
			*++s -= 32;
	}
}

/* Cada forma, escrita de todo jeito, é a palavra que o léxico diz */
static void run_forms(void)
{
	int i, how;

	for (i = 0; i < lex->count; ++i) {
		const struct adv_form *f = &lex->form[i];
		char line[256], other[256], key[128];

		CHECK(strlen(f->show) < sizeof(((struct adv_heard *)0)->word[0].show));
		adv_fold(key, sizeof(key), f->show);
		CHECK(strcmp(key, f->key) == 0);
		CHECK(i == 0 || strcmp(lex->form[i - 1].key, f->key) < 0);

		hears(ADV_WAIT_COMMAND, f->show, f->english);
		hears(ADV_WAIT_COMMAND, f->key, f->english);
		for (how = 1; how <= 2; ++how) {
			recode(other, f->show, how);
			hears(ADV_WAIT_COMMAND, other, f->english);
		}
		snprintf(line, sizeof(line), "%s", f->show);
		upper(line);
		hears(ADV_WAIT_COMMAND, line, f->english);
		if (strcmp(f->show, "?") == 0)
			continue;
		snprintf(line, sizeof(line), "  Para o \"%s\"!?", f->show);
		hears(ADV_WAIT_COMMAND, line, f->english);
		if (f->gender) {
			CHECK(adv_vocab_code(f->english, 0) / 1000 == WORD_OBJECT);
			snprintf(line, sizeof(line), "pegue as %s", f->show);
			snprintf(other, sizeof(other), "take %s", f->english);
			hears(ADV_WAIT_COMMAND, line, other);
		} else {
			CHECK(adv_vocab_code(f->english, 0) / 1000 != WORD_OBJECT);
		}
	}
	printf("%d formas\n", lex->count);
}

/* Palavras incompletas nunca enganam nem revelam palavras mágicas */
static void run_prefixes(void)
{
	int i, j, completed = 0;

	for (i = 0; i < lex->count; ++i) {
		const struct adv_form *f = &lex->form[i];
		size_t n = strlen(f->key), k;

		if (strchr(f->english, ' '))
			continue; /* ver run_cases() */

		for (k = 1; k < n; ++k) {
			char part[64];
			struct adv_heard h;
			int exact = 0, others = 0, code;

			memcpy(part, f->key, k);
			part[k] = '\0';
			if (strchr(part, ' '))
				break;
			for (j = 0; j < lex->count; ++j) {
				const struct adv_form *o = &lex->form[j];

				exact |= strcmp(o->key, part) == 0;
				others |= !o->magic && !strchr(o->key, ' ') &&
					  strncmp(o->key, part, k) == 0 &&
					  adv_vocab_code(o->english, 0) !=
						  adv_vocab_code(f->english, 0);
			}
			if (exact)
				continue;
			adv_hear(lex, ADV_WAIT_COMMAND, part, &h);
			code = adv_vocab_code(h.word[0].english, 0);
			if (f->magic) {
				if (code == adv_vocab_code(f->english, 0)) {
					printf("\"%s\" revela %s\n", part, f->show);
					++failures;
				}
			} else if (k >= 4 && !others && !strchr(f->key, ' ')) {
				if (code != adv_vocab_code(f->english, 0)) {
					printf("\"%s\" não é %s\n", part, f->show);
					++failures;
				}
				++completed;
			} else if (!strchr(f->key, ' ')) {
				CHECK(code < 0 || k >= 4);
			}
		}
	}
	printf("%d completadas\n", completed);
	CHECK(completed > 200);
}

static void run_fold(void)
{
	static const char *const cases[][2] = {
		{ "ÀÅàå", "aaaa" }, { "Ý\xc3\xbf", "y\xc3\xbf" }, { "çÇñÑ", "ccnn" },
		{ "Æ×Øß", "Æ×oß" }, { "a\xcc\x80" "b\xcd\xaf" "c\xcd\xb0", "abc\xcd\xb0" },
		{ "AZ[az{@", "az[az{@" }, { "\xc0" "\xff.", "a\xc3\xbf." }
	};
	char out[64];
	size_t i;

	for (i = 0; i < sizeof(cases) / sizeof(cases[0]); ++i) {
		adv_fold(out, sizeof(out), cases[i][0]);
		if (strcmp(out, cases[i][1]) != 0) {
			printf("%s: %s\n", cases[i][0], out);
			++failures;
		}
	}
}

static void run_cases(void)
{
	static const char *const cases[][2] = {
		/* direções que também são artigos e preposições */
		{ "o", "west" }, { "O", "west" }, { "no", "nw" }, { "se", "se" },
		{ "so", "sw" }, { "só", "sw" }, { "l", "east" }, { "ir para o o", "walk west" },
		{ "vá para o oeste", "walk west" }, { "ir no no", "walk nw" },
		{ "pegar o baú", "take chest" }, { "ache-o", "find west" },
		{ "a", "-" }, { "de", "-" }, { "ir a", "walk" }, { "n", "north" },
		{ "s", "south" }, { "c", "up" }, { "b", "down" },
		/* palavras com dois sentidos */
		{ "colcha de retalhos", "bedquilt" }, { "colcha retalhos", "bedquilt" },
		{ "ovos ouro", "eggs" }, { "ovos do ouro", "eggs" }, { "ovos de", "eggs" },
		{ "subir planta", "climb" }, { "subir de", "up" },
		{ "subir", "up" }, { "subir na planta", "climb" },
		{ "suba pela planta", "climb" }, { "escalar planta", "climb plant" },
		{ "sair", "out" }, { "nada", "nothing" }, { "nadar", "swim" },
		{ "nade", "swim" }, { "carregar lâmpada", "take lamp" },
		{ "retomar", "load" }, { "ouro", "nugget" }, { "corrente de ouro", "chain" },
		{ "ovos de ouro", "eggs" }, { "pegar os ovos de ouro", "take eggs" },
		{ "ovo", "eggs" }, { "planta", "plant" }, { "pé de feijão", "beans" },
		{ "barras de prata", "silver" }, { "tapete", "rug" }, { "carpete", "carpet" },
		{ "concha", "shell" }, { "rachadura", "crack" }, { "fissura", "fissure" },
		{ "fresta", "slit" }, { "abismo", "chasm" }, { "para", "stop" },
		{ "pare", "stop" }, { "sobre", "over" }, { "passar por cima", "over" },
		{ "pular sobre o abismo", "jump chasm" }, { "por cima", "over" },
		{ "cima", "up" }, { "de baixo", "down" },
		/* rio acima e rio abaixo são opostos */
		{ "correnteza", "downstream" }, { "rio abaixo", "downstream" },
		{ "nascente", "upstream" }, { "rio acima", "upstream" },
		{ "seguir a correnteza", "walk downstream" }, { "corrente", "chain" },
		{ "seguir riacho", "walk stream" },
		/* expressões */
		{ "jogar fora a gaiola", "drop cage" }, { "jogar gaiola", "throw cage" },
		{ "regar a planta", "pour water" }, { "regar", "pour" },
		{ "passar óleo na porta", "pour oil" }, { "lubrif", "pour oil" }, { "fazer o inventário", "inventory" },
		{ "dar comida ao urso", "feed bear" }, { "lugar nenhum", "nowhere" },
		{ "abre-te sésamo", "open abracadabra" }, { "abra", "open" },
		{ "abra a porta com as chaves", "open door" },
		/* mágicas */
		{ "xazzu", "xyzzy" }, { "Pluft!", "plugh" }, { "tarambola", "plover" },
		{ "fi", "fee" }, { "fa", "fie" }, { "fo", "foe" }, { "fu", "foo" },
		{ "fum", "fum" }, { "xyzzy", "abracadabra" }, { "plugh", "abracadabra" },
		{ "plover", "abracadabra" }, { "xazz", "-" }, { "taram", "-" },
		{ "dizer xazzu", "say xyzzy" }, { "diga fi", "say fee" },
		/* o que se diz sai como foi digitado, sem efeito em inglês */
		{ "dizer Olá", "say ol\xc3\xa1" }, { "dizer FEE", "say -fee" },
		{ "dizer lamp", "say lamp" }, { "dizer regar planta", "say regar" },
		{ "dizer keys", "say -keys" },
		/* o inglês não passa */
		{ "lamp", "lamp" }, { "keys", "-" }, { "take", "-" }, { "get", "-" },
		{ "north", "-" }, { "west", "-" }, { "quit", "-" }, { "foo", "-" },
		/* só duas palavras contam */
		{ "pegar lâmpada chaves", "take lamp" }, { "blorb lâmpada", "- lamp" },
		{ "", "" }, { "   ", "" }, { "...", "" }, { "?", "help" }, { "??", "help" },
		{ "ajuda?", "help" }, { "casa ?", "building" }, { "? casa", "building" }, { "ajuda ajuda", "help help" }, { "? ?", "help help" },
	};
	static const char *const answers[][2] = {
		{ "s", "y" }, { "sim", "y" }, { "SIM!", "y" }, { "n", "n" }, { "não", "n" },
		{ "Nao.", "n" }, { "N\xc3O", "n" }, { "", "" }, { "talvez", "-" }, { "y", "-" },
		{ "yes", "-" }, { "nunca", "n-" }, { "no", "n-" }, { "sim sim", "-" },
		{ "norte", "n-" }, { "\xc3\xb1", "n" }
	};
	size_t i;

	for (i = 0; i < sizeof(cases) / sizeof(cases[0]); ++i)
		hears(ADV_WAIT_COMMAND, cases[i][0], cases[i][1]);
	for (i = 0; i < sizeof(answers) / sizeof(answers[0]); ++i)
		hears(ADV_WAIT_YESNO, answers[i][0], answers[i][1]);
}

/* O que o léxico recusa, com o motivo */
static void run_refused(void)
{
	static const char *const cases[][2] = {
		{ "lamp = luz\nlamp = lume", "2: palavra repetida: lamp" },
		{ "lamp = luz\nkeys = Lúz", "0: forma repetida" },
		{ "lamp = luz, lâmpada de mão", "0: falta traduzir" },
		{ "lamp = lâmpada de mão", "1: a forma principal tem duas palavras" },
		{ "pour blorb = luz", "1: palavra que o original não tem: pour blorb" },
		{ "blorb water = luz", "1: palavra que o original não tem: blorb water" },
		{ "lampp = luz", "1: palavra que o original não tem: lampp" },
		{ "lamp = luz:x", "1: sinal desconhecido: x" },
		{ "lamp = luz:fq", "1: sinal desconhecido" },
		{ "lamp luz", "1: falta o sinal" }, { "lamp =", "1: forma vazia" },
		{ "lamp = luz,,lume", "1: forma vazia" }, { "@outra = a", "1: lista inválida" },
	};
	static struct adv_lexicon l;
	size_t i;

	for (i = 0; i < sizeof(cases) / sizeof(cases[0]); ++i) {
		struct adv_text_error err;
		char buf[256], keys[2048], got[160];

		strcpy(buf, cases[i][0]);
		CHECK(!adv_lexicon_parse(&l, buf, keys, sizeof(keys), &err));
		snprintf(got, sizeof(got), "%d: %s", err.line, err.what);
		if (strncmp(got, cases[i][1], strlen(cases[i][1])) != 0) {
			printf("\"%s\": %s\n", cases[i][0], got);
			++failures;
		}
	}
}

/* O arquivo lido na hora é igual ao embutido */
static void run_file(void)
{
	static struct adv_lexicon l;
	static char buf[1 << 18], keys[1 << 18];
	struct adv_text_error err;
	FILE *fp = fopen(LEXICON_FILE, "rb");
	int i;

	CHECK(fp != NULL);
	if (!fp)
		return;
	buf[fread(buf, 1, sizeof(buf) - 1, fp)] = '\0';
	fclose(fp);
	CHECK(adv_lexicon_parse(&l, buf, keys, sizeof(keys), &err));
	CHECK(l.count == lex->count);
	for (i = 0; i < l.count && i < lex->count; ++i) {
		const struct adv_form *a = &l.form[i], *b = &lex->form[i];

		CHECK(!strcmp(a->key, b->key) && !strcmp(a->show, b->show) &&
		      !strcmp(a->english, b->english) && a->gender == b->gender &&
		      a->plural == b->plural && a->head == b->head &&
		      a->magic == b->magic);
	}
	for (i = 0; l.ignored[i] || lex->ignored[i]; ++i)
		CHECK(l.ignored[i] && lex->ignored[i] &&
		      !strcmp(l.ignored[i], lex->ignored[i]));
}

/* O arquivo verdadeiro, com uma linha trocada */
static void run_changed(void)
{
	static const struct { const char *line, *other, *error; } cases[] = {
		{ "@sim", "# sim", "falta @sim, @nao ou @ignorar" },
		{ "@nao", "# nao", "falta @sim, @nao ou @ignorar" },
		{ "@ignorar", "# ignorar", "falta @sim, @nao ou @ignorar" },
		{ "@sim", "@sim = ", "lista inválida: @sim" },
		{ "@sim", "@sim = a,b,c,d,e,f,g", NULL },
		{ "@sim", "@sim = a,b,c,d,e,f,g,h", "lista inválida: @sim" },
		{ "drink ", "# drink", "falta traduzir: drink" },
		{ "drink ", " \tdrink=beber \t\r", NULL },
		{ "drink ", "drink = beber, pegar", "forma repetida: pegar" },
	};
	static struct adv_lexicon l;
	static char file[1 << 18], buf[1 << 18], keys[1 << 18];
	FILE *fp = fopen(LEXICON_FILE, "rb");
	size_t i;

	if (!fp)
		return;
	file[0] = '\n'; /* para achar também a primeira linha */
	file[1 + fread(file + 1, 1, sizeof(file) - 2, fp)] = '\0';
	fclose(fp);
	for (i = 0; i < sizeof(cases) / sizeof(cases[0]); ++i) {
		struct adv_text_error err = { 0, "" };
		char start[32];
		const char *at;
		int ok;

		snprintf(start, sizeof(start), "\n%s", cases[i].line);
		at = strstr(file, start);
		CHECK(at != NULL);
		if (!at)
			continue;
		snprintf(buf, sizeof(buf), "%.*s\n%s%s", (int)(at - file), file,
			 cases[i].other, strchr(at + 1, '\n'));
		ok = adv_lexicon_parse(&l, buf, keys, sizeof(keys), &err);
		if (ok != !cases[i].error || (!ok && strcmp(err.what, cases[i].error))) {
			printf("\"%s\": %s\n", cases[i].other, err.what);
			++failures;
		}
	}
	/* a memória para as chaves acaba no meio */
	for (i = 0; i < 12000; i += 997) {
		struct adv_text_error err;

		snprintf(buf, sizeof(buf), "%s", file);
		if (adv_lexicon_parse(&l, buf, keys, i, &err))
			break;
	}
	CHECK(i > 1000);
}

/* ---- textos --------------------------------------------------------------- */

struct entry {
	const char *en, *pt;
	char        name[24];
};

static struct entry entries[1000];
static int          entry_count;

static void add(const char *en, const char *pt, const char *kind, int id, int state)
{
	struct entry *e = &entries[entry_count];

	if ((en == NULL) != (pt == NULL) || (en && !*en != !*pt)) {
		printf("%s.%d.%d: só um idioma tem texto\n", kind, id, state);
		++failures;
	}
	if (!en || !pt || !*en || !*pt)
		return;
	e->en = en;
	e->pt = pt;
	snprintf(e->name, sizeof(e->name), "%s.%d.%d", kind, id, state);
	++entry_count;
}

static void collect(void)
{
	const struct adv_text *en = &adv_text_en, *pt = &adv_text_pt_BR;
	int i, j;

	for (i = 1; i <= ADV_MAXLOC; ++i) {
		add(en->place_long[i], pt->place_long[i], "longa", i, 0);
		add(en->place_short[i], pt->place_short[i], "curta", i, 0);
	}
	for (i = 1; i <= ADV_NAMED; ++i) {
		add(en->object_name[i], pt->object_name[i], "nome", i, 0);
		for (j = 0; j < ADV_MAX_STATES; ++j)
			add(en->object[i][j], pt->object[i][j], "obj", i, j);
	}
	for (i = 1; i <= ADV_MAXMSG; ++i)
		add(en->message[i], pt->message[i], "msg", i, 0);
	for (i = 0; i < ADV_PHRASE_COUNT; ++i)
		add(en->phrase[i], pt->phrase[i], "ui", i, 0);
	CHECK(entry_count > 550);
}

/* Compara sem contar quebras de linha */
static int same_words(const char *a, const char *b)
{
	for (;;) {
		a += strspn(a, " \n");
		b += strspn(b, " \n");
		if (!*a || !*b)
			return *a == *b;
		while (*a && *a != ' ' && *a != '\n')
			if (*a++ != *b++)
				return 0;
		if (*b && *b != ' ' && *b != '\n')
			return 0;
	}
}

/* Diferenças que são descuidos do original: valem como iguais */
static int same_in_english(const char *a, const char *b)
{
	static const char *const slips[][2] = {
		{ "Dead end", "Dead end." },
		{ "You have crawled through a very low wide passage parallel to and north "
		  "of the hall of mists.",
		  "You have crawled through a very low wide passage paralled to and north "
		  "of the hall of mists." },
	};
	int i;

	if (same_words(a, b))
		return 1;
	for (i = 0; i < 2; ++i)
		if ((same_words(a, slips[i][0]) && same_words(b, slips[i][1])) ||
		    (same_words(b, slips[i][0]) && same_words(a, slips[i][1])))
			return 1;
	return 0;
}

/* Iguais em inglês, e só eles, são iguais em português */
static void run_classes(void)
{
	int i, j, same = 0;

	collect();
	for (i = 0; i < entry_count; ++i) {
		for (j = 0; j < i; ++j) {
			int en = same_in_english(entries[i].en, entries[j].en);

			same += en;
			if (en == same_words(entries[i].pt, entries[j].pt))
				continue;
			printf("%s e %s: %s em inglês\n", entries[j].name,
			       entries[i].name, en ? "iguais só" : "diferentes só");
			++failures;
		}
	}
	printf("%d textos, %d pares iguais\n", entry_count, same);
	CHECK(same > 200);
}

/* Há a palavra em s, inteira e em qualquer caixa? */
static int has_word(const char *s, const char *word)
{
	static char low[1 << 13];
	size_t n = strlen(word);
	const char *p = low;

	adv_fold(low, sizeof(low), s);
	while ((p = strstr(p, word)) != NULL) {
		int before = p == low || !strchr("abcdefghijklmnopqrstuvwxyz", p[-1]);
		int after = !p[n] || !strchr("abcdefghijklmnopqrstuvwxyz", p[n]);

		if (before && after)
			return 1;
		++p;
	}
	return 0;
}

static void run_texts(void)
{
	/* restos do inglês, medidas do original e palavras trocadas */
	static const char *const banned[] = {
		"the", "you", "and", "is", "are", "of", "with", "there", "polegada",
		"polegadas", "pes de altura", "jarda", "jardas", "milha", "milhas", "libra",
		"libras", "xyzzy", "plugh", "plover", "fee", "fie", "foe", "foo", "lamp"
	};
	static const struct { const char *name, *measure[3]; } measures[] = {
		{ "longa.7.0", { "5 cm" } }, { "longa.8.0", { "6 m" } },
		{ "longa.9.0", { "1 m x 1 m" } }, { "longa.13.0", { "9 m" } },
		{ "longa.25.0", { "8 m" } }, { "longa.35.0", { "15 m", "8 m" } },
		{ "longa.41.0", { "2 m" } }, { "longa.57.0", { "9 m" } },
		{ "longa.60.0", { "60 cm" } }, { "longa.74.0", { "5 m" } },
		{ "longa.77.0", { "1 m" } }, { "curta.77.0", { "1 m" } },
		{ "longa.79.0", { "30 cm" } }, { "curta.79.0", { "30 cm" } },
		{ "longa.105.0", { "2,5 m" } }, { "curta.105.0", { "2,5 m" } },
		{ "longa.109.0", { "8 m", "30 m", "15 m" } },
		{ "longa.110.0", { "15 m", "8 m" } }, { "longa.113.0", { "3 m" } },
		{ "obj.5.0", { "1 m" } }, { "obj.6.0", { "1 m" } }, { "obj.24.2", { "4 m" } },
		{ "obj.25.1", { "4 m" } }, { "obj.60.0", { "20 cm" } },
		{ "msg.95.0", { "5 cm" } }, { "msg.118.0", { "1,5 m" } },
		{ "msg.119.0", { "1,5 m" } }, { "msg.133.0", { "6 m" } },
		{ "msg.134.0", { "6 m" } }
	};
	static char flat[1 << 13];
	size_t k, m;
	int i;

	collect();
	for (i = 0; i < entry_count; ++i) {
		const struct entry *e = &entries[i];
		const char *s;
		int width = 0, expected = 0, found = 0;

		for (s = e->pt; *s; ++s) {
			if (*s == '\n')
				width = 0;
			else if ((*s & 0xc0) != 0x80 && ++width == 73) {
				printf("%s: linha larga demais\n", e->name);
				++failures;
			}
		}
		for (k = 0; k < sizeof(banned) / sizeof(banned[0]); ++k) {
			if (!has_word(e->pt, banned[k]))
				continue;
			printf("%s: contém \"%s\"\n", e->name, banned[k]);
			++failures;
		}
		/* os mesmos dados nas frases */
		for (k = 0; k < 3; ++k) {
			static const char *const fields[] = { "{palavra}", "{numero}",
							      "{sino}" };

			CHECK(!strstr(e->en, fields[k]) == !strstr(e->pt, fields[k]));
		}
		CHECK(strncmp(e->name, "ui.", 3) == 0 || !strchr(e->pt, '{') ||
		      strstr(e->pt, "{sic}"));

		snprintf(flat, sizeof(flat), "%s", e->pt);
		for (k = 0; flat[k]; ++k)
			if (flat[k] == '\n')
				flat[k] = ' ';
		for (k = 0; k < sizeof(measures) / sizeof(measures[0]); ++k) {
			if (strcmp(measures[k].name, e->name) != 0)
				continue;
			for (m = 0; m < 3 && measures[k].measure[m]; ++m) {
				CHECK(strstr(flat, measures[k].measure[m]) != NULL);
				++expected;
			}
		}
		/* e nenhuma medida fora da tabela */
		for (s = flat; *s; ++s)
			if (*s >= '0' && *s <= '9' && (s == flat || s[-1] != ',') &&
			    !(s > flat && s[-1] >= '0' && s[-1] <= '9')) {
				const char *u = s + strspn(s, "0123456789,");

				found += strncmp(u, " m", 2) == 0 &&
					 !strchr("abcdefghijklmnopqrstuvwxyz", u[2] ? u[2] : ' ');
				found += strncmp(u, " cm", 3) == 0;
			}
		if (strcmp(e->name, "longa.9.0") == 0)
			--found; /* 1 m x 1 m */
		if (found != expected) {
			printf("%s: %d medidas, e não %d\n", e->name, found, expected);
			++failures;
		}
	}
}

/* ---- frases com a palavra do jogador --------------------------------------- */

static void says(enum adv_phrase id, const char *line, const char *word,
		 const char *expected)
{
	struct adv_speech s = { ADV_SAY_PHRASE, 0, 7, NULL };
	struct adv_heard h;
	struct buffer b;

	b.len = 0;
	b.s[0] = '\0';
	s.id = id;
	s.word = word;
	if (line)
		adv_hear(lex, ADV_WAIT_COMMAND, line, &h);
	if (line && id == ADV_PHRASE_SAID) { /* o motor devolve o que recebeu */
		CHECK(strcmp(h.word[1].english, word) == 0);
		CHECK(strcmp(h.word[1].show, strchr(expected, '\n') + 1) < 0);
	}
	adv_language_render(&portuguese, line ? &h : NULL, &s, put, &b);
	if (strcmp(b.s, expected) != 0) {
		printf("%s: %s", line ? line : "(nada)", b.s);
		++failures;
	}
}

static void run_phrases(void)
{
	says(ADV_PHRASE_NOT_HERE, "pegar a LANTERNA", "lamp", "Não vejo nenhuma lanterna aqui.\n");
	says(ADV_PHRASE_NOT_HERE, "pegar bau", "chest", "Não vejo nenhum baú aqui.\n");
	says(ADV_PHRASE_NOT_HERE, "chaves", "keys", "Não vejo chaves aqui.\n");
	says(ADV_PHRASE_NOT_HERE, "corrente de ouro", "chain",
	     "Não vejo nenhuma corrente de ouro aqui.\n");
	says(ADV_PHRASE_NOT_HERE, NULL, "rod", "Não vejo nenhuma vara aqui.\n");
	says(ADV_PHRASE_NOT_HERE, "pegar", "", "Não vejo isso aqui.\n");
	says(ADV_PHRASE_DO_WHAT, "ovos", "eggs", "O que você quer fazer com os ovos?\n");
	says(ADV_PHRASE_DO_WHAT, "moedas", "coins", "O que você quer fazer com as moedas?\n");
	says(ADV_PHRASE_DO_WHAT, "urso", "bear", "O que você quer fazer com o urso?\n");
	says(ADV_PHRASE_WHAT, "pegue", "take", "pegue o quê?\n");
	says(ADV_PHRASE_SAID, "diga Olá", "ol\xc3\xa1", "Certo.\nOlá\n");
	/* duas, três e quatro letras por caractere, e bytes soltos */
	says(ADV_PHRASE_SAID, "dizer \xc2\xa9\xe0\xa0\x80\xe2\x82\xac", "\xc2\xa9\xe0\xa0\x80\xe2\x82\xac",
	     "Certo.\n\xc2\xa9\xe0\xa0\x80\xe2\x82\xac\n");
	says(ADV_PHRASE_SAID, "dizer \xf0\x90\x80\x80\xf0\x9f\x98\x80", "\xf0\x90\x80\x80\xf0\x9f\x98\x80",
	     "Certo.\n\xf0\x90\x80\x80\xf0\x9f\x98\x80\n");
	says(ADV_PHRASE_SAID, "dizer \xf5" "a\xe9", "\xc3\xb5" "a\xc3\xa9", "Certo.\nõaé\n");
	says(ADV_PHRASE_SAID, "dizer FEE", "-fee", "Certo.\nFEE\n");
	says(ADV_PHRASE_SAID, NULL, "-fee", "Certo.\nfee\n");
	/* sinônimos do inglês, em partidas gravadas */
	says(ADV_PHRASE_WHAT, NULL, "get", "pegar o quê?\n");
	says(ADV_PHRASE_NOT_HERE, NULL, "lantern", "Não vejo nenhuma lâmpada aqui.\n");
	says(ADV_PHRASE_NOT_HERE, NULL, "blorb", "Não vejo blorb aqui.\n");
	says(ADV_PHRASE_DWARVES, NULL, NULL,
	     "Há 7 anõezinhos ameaçadores na sala com você!\n");
	says(ADV_PHRASE_SAVED, "pegar lamp", "lamp", "Partida salva em lamp -- até mais!\n");
}

/* ---- a lista de palavras --------------------------------------------------- */

static void list_say(void *ctx, const struct adv_speech *s)
{
	adv_language_render(&portuguese, NULL, s, put, ctx);
}

static void run_list(void)
{
	static struct adv_game g;
	static struct buffer b;
	struct adv_out out = { list_say, NULL, NULL };
	int i, pages = 0;

	out.ctx = &b;
	adv_init(&g);
	adv_setup(&g, ADV_RULES_FIXED, 1);
	adv_start(&g, &out, 0);
	adv_submit(&g, &out, "n");
	b.len = 0;
	adv_submit(&g, &out, "help help");
	while (g.pending == ADV_WAIT_MORE) {
		++pages;
		adv_submit(&g, &out, "");
	}
	CHECK(pages >= 1);
	for (i = 0; i < lex->count; ++i) {
		const struct adv_form *f = &lex->form[i];
		int type = adv_vocab_code(f->english, 0) / 1000, count = 0;
		size_t n = strlen(f->show);
		const char *p = b.s;

		while ((p = strstr(p, f->show)) != NULL) {
			/* na coluna, há dois espaços ou o fim da linha depois */
			int column = (p == b.s || p[-1] == '\n' || p[-1] == ' ') &&
				     (p[n] == '\n' || p[n] == ' ');

			if (column && (p == b.s || p[-1] == '\n' || p[-2] == ' ') &&
			    (p[n] == '\n' || p[n + 1] == ' ' || n >= 14))
				++count;
			p += n;
		}
		if (adv_vocab_code(f->english, 0) < 0)
			continue; /* vale por duas palavras */
		if (count != (f->head && !strchr(f->show, ' ') && (type == WORD_MOTION || type == WORD_VERB))) {
			printf("%s aparece %d vezes na lista\n", f->show, count);
			++failures;
		}
	}
}

/* ---- as mesmas partidas nos dois idiomas ----------------------------------- */

static struct duo d;

struct session {
	unsigned seed;
	int      left, from_scene;
	char     portuguese[256];
	struct adv_heard heard;
	long     merged, lines;
};

/* Uma forma em português da palavra; last: a última da linha */
static const char *pick_form(const char *english, int last)
{
	int start = pick(lex->count), i;

	for (i = 0; i < lex->count; ++i) {
		const struct adv_form *f = &lex->form[(start + i) % lex->count];

		if (strcmp(f->english, english) == 0 &&
		    f->key[0] != '?' && (last || !is_ignored(f->key)))
			return pick(2) ? f->show : f->key;
	}
	return "";
}

/* A palavra que o léxico usa para o mesmo código */
static const char *canonical(const char *english)
{
	static const char *known[4096]; /* já procuradas, pelo código */
	int code = adv_vocab_code(english, 0);
	const struct adv_form *f;

	if (known[code] && adv_vocab_code(known[code], 0) == code)
		return known[code];
	f = adv_lexicon_main(lex, english);
	return known[code] = f ? f->english : english;
}

/* Um comando em inglês e o mesmo em português, com enfeites */
static void pick_command(char *en, char *pt, size_t size)
{
	static const char *const odd[] = { "blorb", "ñandú", "quit", "\xff\xfe", "xyz" };
	const char *w[2] = { NULL, NULL };
	int i, n = 1;

	switch (pick(10)) {
	case 0: case 1: case 2:
		w[0] = pick_word(WORD_MOTION);
		break;
	case 3: case 4: case 5: case 6:
		w[0] = pick_word(WORD_VERB);
		w[1] = pick_word(WORD_OBJECT);
		n = 1 + (pick(5) > 0);
		break;
	case 7:
		w[0] = w[1] = "help";
		n = 1 + pick(2);
		break;
	default:
		w[0] = pick_word(pick(4));
		w[1] = pick_word(pick(4));
		n = 1 + pick(2);
		break;
	}
	en[0] = pt[0] = '\0';
	for (i = 0; i < n; ++i) {
		int unknown = pick(30) == 0 || adv_vocab_code(w[i], 0) < 0;
		const char *word = unknown ? "-" : canonical(w[i]);
		int say = i && strcmp(en, "say ") == 0;
		size_t len;

		if (unknown && say)
			word = "blorb";
		strcat(en, word);
		if (i + 1 < n)
			strcat(en, " ");
		while (pick(3) == 0) {
			strcat(pt, lex->ignored[pick(20)]);
			strcat(pt, " ");
		}
		len = strlen(pt);
		snprintf(pt + len, size - len, "%s%s",
			 unknown ? odd[say ? 0 : pick(5)] : pick_form(word, i + 1 == n),
			 i + 1 < n ? pick(4) ? " " : "  -- " : pick(4) ? "" : " !");
	}
	if (pick(4) == 0)
		upper(pt);
}

/* Duas palavras seguidas podem formar uma expressão, como "subir planta" */
static int is_expression(const char *pt)
{
	struct adv_heard h;
	char rest[256];
	int i;

	adv_fold(rest, sizeof(rest), pt);
	adv_hear(lex, ADV_WAIT_COMMAND, rest, &h);
	for (i = 0; i < lex->count; ++i) {
		const char *space = strchr(lex->form[i].key, ' ');
		char first[64];

		if (!space)
			continue;
		snprintf(first, sizeof(first), "%.*s", (int)(space - lex->form[i].key),
			 lex->form[i].key);
		if (has_word(rest, first) && has_word(rest, strrchr(space, ' ') + 1))
			return 1;
	}
	return 0;
}

static const char *both_next(struct duo *p)
{
	static const char *const answers[][2] = {
		{ "s", "y" }, { "sim", "y" }, { "não", "n" }, { "n", "n" }, { "NAO", "n" },
		{ "", "" }, { "talvez", "-" }, { "nunca", "n-" }
	};
	struct session *s = p->data;
	char en[256];

	if (s->left-- <= 0)
		return NULL;
	if (p->count == 0)
		pick_seed(s->seed);
	if (p->g.pending == ADV_WAIT_YESNO) {
		int i = pick(5) ? pick(5) : pick(8);

		strcpy(s->portuguese, answers[i][0]);
		strcpy(en, answers[i][1]);
	} else {
		pick_command(en, s->portuguese, sizeof(s->portuguese));
	}
	adv_hear(lex, (enum adv_pending)p->g.pending, s->portuguese, &s->heard);
	++s->lines;
	if (strcmp(s->heard.line, en) != 0 && p->g.pending != ADV_WAIT_MORE) {
		if (!is_expression(s->portuguese)) {
			printf("\"%s\": \"%s\", e não \"%s\"\n", s->portuguese,
			       s->heard.line, en);
			++failures;
		}
		++s->merged;
	}
	return s->heard.line;
}

/* Cada fala em português: tem texto se a inglesa tem, e sem sobras */
static void both_speech(struct duo *p, const struct adv_speech *say)
{
	static struct buffer en, pt;
	struct session *s = p->data;

	if (say->kind == ADV_SAY_VOCAB)
		return; /* a lista tem outro tamanho: ver run_list() */
	en.len = pt.len = 0;
	en.s[0] = pt.s[0] = '\0';
	adv_text_render(&adv_text_en, say, put, &en);
	adv_language_render(&portuguese, &s->heard, say, put, &pt);
	if (!en.len != !pt.len || (strchr(pt.s, '{') && !strstr(pt.s, "{sic}"))) {
		printf("\"%s\": %s", s->portuguese, pt.s);
		++failures;
	}
	if (say->kind == ADV_SAY_PHRASE && say->id < ADV_PHRASE_MORE && say->word &&
	    strstr(pt.s, "  "))
		CHECK(say->id >= ADV_PHRASE_SCORE_TREASURES);
}

static void both_setup(struct duo *p)
{
	const struct session *s = p->data;

	if (s->from_scene) {
		pick_seed(s->seed + 1000003u);
		scene_random(&p->g);
		p->g.limit = 330;
		duo_push(p);
	}
}

static void run_both(int count, int first)
{
	long merged = 0, lines = 0;
	int i;

	for (i = first; i < first + count && failures < 5; ++i) {
		static struct session s;

		memset(&s, 0, sizeof(s));
		s.seed = (unsigned)i;
		s.left = 200;
		s.from_scene = i % 4 != 0;
		d.next = both_next;
		d.setup = both_setup;
		d.speech = both_speech;
		d.data = &s;
		if (!duo_play(&d)) {
			printf("sessão %d: %s\n", i, d.why);
			++failures;
		}
		merged += s.merged;
		lines += s.lines;
	}
	printf("%d sessões, %ld linhas, %ld com expressões\n", i - first, lines, merged);
	CHECK(merged * 50 < lines);
}

/* ---- lixo ----------------------------------------------------------------- */

static int valid_utf8(const char *s)
{
	const unsigned char *p = (const unsigned char *)s;

	while (*p) {
		int n = *p < 0x80 ? 0 : *p >= 0xc2 && *p < 0xe0 ? 1 :
			*p >= 0xe0 && *p < 0xf0 ? 2 : *p >= 0xf0 && *p < 0xf5 ? 3 : -1;

		if (n < 0)
			return 0;
		for (++p; n > 0; --n, ++p)
			if ((*p & 0xc0) != 0x80)
				return 0;
	}
	return 1;
}

static void run_garbage(int count)
{
	int i, j;

	for (i = 0; i < count && failures < 5; ++i) {
		struct adv_heard h;
		struct adv_command c;
		char line[1200], low[64];
		int n = pick(20) ? pick(60) : pick(1199);

		pick_seed((unsigned)i + 1);
		for (j = 0; j < n; ++j) {
			if (pick(3) == 0) {
				const char *s = lex->form[pick(lex->count)].show;

				while (*s && j < n)
					line[j++] = *s++;
				if (j < n)
					line[j] = ' ';
				else
					--j;
			} else {
				line[j] = (char)(pick(2) ? 1 + pick(255) :
						 "\xc3\xe2\x80\xcc -?\xf0"[pick(8)]);
			}
		}
		line[n] = '\0';
		adv_hear(lex, pick(4) ? ADV_WAIT_COMMAND : ADV_WAIT_YESNO, line, &h);
		CHECK(strlen(h.line) < sizeof(h.line) - 1);
		CHECK(valid_utf8(h.word[0].show) && valid_utf8(h.word[1].show));
		adv_parse(h.line, 0, &c);
		CHECK(strcmp(c.word2, h.word[1].english) == 0 || !h.word[0].english[0]);
		adv_fold(low, 1 + (size_t)pick(63), line);
	}
	printf("%d linhas\n", count);
}

int main(int argc, char *argv[])
{
	const char *test = argc > 1 ? argv[1] : "";
	int n = argc > 2 ? atoi(argv[2]) : 1000;
	int first = argc > 3 ? atoi(argv[3]) : 1;

	if (strcmp(test, "vocabulario") == 0) {
		run_fold();
		run_forms();
		run_cases();
	} else if (strcmp(test, "incompletas") == 0)
		run_prefixes();
	else if (strcmp(test, "lexico") == 0) {
		run_refused();
		run_file();
		run_changed();
	} else if (strcmp(test, "classes") == 0)
		run_classes();
	else if (strcmp(test, "textos") == 0)
		run_texts();
	else if (strcmp(test, "frases") == 0) {
		run_phrases();
		run_list();
	} else if (strcmp(test, "partidas") == 0)
		run_both(n, first);
	else if (strcmp(test, "lixo") == 0)
		run_garbage(n);
	else {
		printf("teste desconhecido: %s\n", test);
		return 2;
	}
	return failures != 0;
}
