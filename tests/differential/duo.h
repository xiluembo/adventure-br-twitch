/* Joga a mesma partida no original e no núcleo, comparando tudo a cada pedido
 * de entrada: texto, variáveis, sorteio e tipo de pergunta. */
#ifndef DUO_H
#define DUO_H

#include <stddef.h>

#include "advent/game.h"

#define DUO_MAX_LINES 400

struct duo {
	/* escolhidos pelo teste */
	const char *(*next)(struct duo *d); /* NULL: fim da entrada       */
	void (*setup)(struct duo *d);       /* antes do primeiro comando  */
	const char *arg;                    /* "-r" ou NULL               */
	const unsigned char *save;          /* partida para "load", ou NULL */
	void (*speech)(struct duo *d, const struct adv_speech *s); /* ou NULL */
	void *data;
	int   show;                         /* imprime a partida          */

	/* andamento */
	struct adv_game g;
	int  commands; /* pedidos de comando até aqui */
	int  left;     /* o teste parou de responder  */
	char out[1 << 16];
	size_t len;

	char lines[DUO_MAX_LINES][80];
	int  count;

	/* resultado */
	int  failed;
	char why[8192];
};

/* Devolve 1 se as duas partidas foram iguais do começo ao fim. */
int duo_play(struct duo *d);

/* Repassa ao original as mudanças feitas em d->g. */
void duo_push(struct duo *d);

/*
 * Depois de uma falha com next próprio: repete as linhas gravadas, tira as que
 * não são necessárias e imprime o menor roteiro encontrado.
 */
void duo_report(struct duo *d);

#endif
