/*
 * Gravação de uma partida: regras, semente, cada entrada e o hash do estado depois
 * dela. Repetir as entradas dá a mesma partida em qualquer sistema.
 *
 *   adventure-gravacao 1
 *   regras corrigido
 *   semente 12345
 *   inicio nova            ou "salva", com a opção -r
 *   = 0123456789abcdef     hash do estado
 *   > get lamp             uma linha digitada
 *   = ...
 *   @ 4144564e...          partida carregada, em hexadecimal; "@ -": não carregou
 *   = ...
 */
#ifndef RECORD_H
#define RECORD_H

#include <stdint.h>
#include <stdio.h>

#include "advent/game.h"

struct recording {
	FILE    *fp;
	int      line;
	uint32_t fixes, seed;
	int      restore;
	char     error[160];
};

/* ---- gravar -------------------------------------------------------------- */

int  record_create(struct recording *r, const char *path, const struct adv_game *g,
		   int restore);
void record_line(struct recording *r, const char *line);
void record_load(struct recording *r, const unsigned char *data, size_t size);
void record_state(struct recording *r, const struct adv_game *g);

/* ---- reproduzir ---------------------------------------------------------- */

enum record_entry { RECORD_END, RECORD_LINE, RECORD_LOAD, RECORD_ERROR };

struct record_input {
	char          line[256];
	unsigned char data[ADV_SAVE_MAX + 1];
	size_t        size;
};

int record_open(struct recording *r, const char *path);
enum record_entry record_next(struct recording *r, struct record_input *in);

/* Lê o próximo hash e compara. Devolve 0, com error preenchido, se for outro. */
int record_check(struct recording *r, const struct adv_game *g);

void record_close(struct recording *r);

#endif
