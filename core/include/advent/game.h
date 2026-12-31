/*
 * O jogo, sem entrada, saída, relógio nem variáveis globais.
 *
 *   struct adv_game g;
 *   adv_init(&g);
 *   adv_start(&g, &out, 0);
 *   while (g.pending == ADV_WAIT_COMMAND || ...)
 *           adv_submit(&g, &out, linha);
 *
 * Cada chamada avança até o próximo pedido de entrada, ou até o fim da partida,
 * e entrega pelo caminho o que o jogo diz.
 */
#ifndef ADVENT_GAME_H
#define ADVENT_GAME_H

#include "advent/state.h"
#include "advent/text.h"

#ifdef __cplusplus
extern "C" {
#endif

/* Recebe as falas, na ordem. Não pode lançar exceções nem saltar para fora. */
struct adv_out {
	void (*say)(void *ctx, const struct adv_speech *say);
	void *ctx;
};

void adv_init(struct adv_game *g);

/* restore: começa pedindo uma partida salva, como a opção -r */
void adv_start(struct adv_game *g, const struct adv_out *out, int restore);

/*
 * Entrega uma linha ao pedido em aberto e devolve o novo valor de g->pending.
 * Sem efeito em ADV_NOT_STARTED, ADV_WAIT_LOAD e ADV_OVER.
 */
enum adv_pending adv_submit(struct adv_game *g, const struct adv_out *out,
			    const char *line);

/* Responde a ADV_WAIT_LOAD: loaded é 1 depois de um adv_import() bem-sucedido */
enum adv_pending adv_load_done(struct adv_game *g, const struct adv_out *out,
			       int loaded);

/* ---- interpretação ------------------------------------------------------- */

enum adv_parse_kind {
	ADV_PARSE_EMPTY,
	ADV_PARSE_COMMAND,
	ADV_PARSE_UNKNOWN, /* palavra desconhecida: a resposta é sorteada */
	ADV_PARSE_NOTICE,  /* resposta fixa, em message                   */
	ADV_PARSE_WORDS,   /* pediu a lista de palavras                   */
	ADV_PARSE_GRAMMAR
};

struct adv_command {
	enum adv_parse_kind kind;
	int  verb, object, motion; /* 0: não informado */
	int  message;
	char word1[ADV_WORDSIZE], word2[ADV_WORDSIZE];
};

/* Não consulta nem altera a partida. */
void adv_parse(const char *line, struct adv_command *cmd);

/* ---- partida salva, no formato do original --------------------------------*/

#define ADV_SAVE_SIZE 2516

void adv_export(const struct adv_game *g, unsigned char out[ADV_SAVE_SIZE]);

/* Devolve 0, sem alterar a partida, se os dados não forem válidos. */
int adv_import(struct adv_game *g, const unsigned char *data, size_t size);

#ifdef __cplusplus
}
#endif
#endif
