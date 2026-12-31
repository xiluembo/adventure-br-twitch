/* Leitura e escrita das variáveis globais do original num struct adv_game. */
#ifndef ORACLE_STATE_H
#define ORACLE_STATE_H

#include <stddef.h>

#include "advent/state.h"
#include "advent/text.h"

void oracle_state_set(const struct adv_game *g);

/* Zera o que initplay() não inicia: travel, object1 e o último comando. */
void oracle_state_clean(void);

/* Compara todas as variáveis. Devolve 0 e descreve as diferenças em msg. */
int oracle_state_equal(const struct adv_game *g, char *msg, size_t size);

/* Compara mapa, vocabulário, textos e demais tabelas. Devolve quantas diferem. */
int oracle_tables_diff(const struct adv_text *text);

#endif
