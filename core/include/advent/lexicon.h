/*
 * Outros idiomas. O motor só conhece as palavras do original; o léxico troca cada
 * linha digitada pela equivalente do original, e lembra como o jogador falou, para
 * responder com as palavras dele.
 */
#ifndef ADVENT_LEXICON_H
#define ADVENT_LEXICON_H

#include "advent/text.h"

#ifdef __cplusplus
extern "C" {
#endif

struct adv_form {
	const char *key;     /* sem acento, em minúsculas                     */
	const char *show;    /* como se escreve                               */
	const char *english; /* palavra do original; duas, em "pour water"    */
	char gender;         /* 'm', 'f', ou 0 se não for objeto              */
	char plural;
	char head;           /* 1: a que representa as suas variações;
			      * 2: também a principal da palavra do original  */
	char magic;          /* não se completa nem se sugere                 */
};

#define ADV_MAX_FORMS   1024
#define ADV_MAX_IGNORED 96

struct adv_lexicon {
	int             count;
	struct adv_form form[ADV_MAX_FORMS]; /* em ordem de key */
	const char     *ignored[ADV_MAX_IGNORED]; /* estas listas acabam em NULL */
	const char     *yes[8], *no[8];
};

/*
 * Lê um arquivo de léxico já carregado em buf. Altera buf e usa keys, com espaço para
 * size bytes; o léxico aponta para dentro dos dois. Devolve 1, ou 0 com o erro.
 */
int adv_lexicon_parse(struct adv_lexicon *lex, char *buf, char *keys, size_t size,
		      struct adv_text_error *err);

/* Sem acentos, em minúsculas. Aceita UTF-8, e Latin-1 onde o UTF-8 for inválido. */
void adv_fold(char *out, size_t size, const char *s);

/* ---- entrada -------------------------------------------------------------- */

struct adv_heard {
	char line[2 * ADV_WORDSIZE]; /* para adv_submit()            */
	struct {
		char english[ADV_WORDSIZE];
		char show[64];       /* "" se não veio do jogador    */
		char gender, plural;
	} word[2];
	/* 1: conhece todas as palavras, inclusive as que passam das duas usadas.
	 * Separa um comando de uma conversa; no terminal, vale a regra do original. */
	char whole;
};

/* Entende uma linha. pending: o pedido em aberto, que muda o sentido de "n" e "s". */
void adv_hear(const struct adv_lexicon *lex, enum adv_pending pending,
	      const char *line, struct adv_heard *heard);

/* A forma principal de uma palavra do original, ou NULL */
const struct adv_form *adv_lexicon_main(const struct adv_lexicon *lex,
					const char *english);

/* ---- saída ---------------------------------------------------------------- */

struct adv_language {
	const char               *id;
	const struct adv_text    *text;
	const struct adv_lexicon *lexicon; /* NULL: inglês, sem tradução */
};

/* Como adv_text_render(), no idioma. heard: a última linha entendida, ou NULL. */
void adv_language_render(const struct adv_language *lang, const struct adv_heard *heard,
			 const struct adv_speech *say, adv_put_fn put, void *ctx);

#ifdef __cplusplus
}
#endif
#endif
