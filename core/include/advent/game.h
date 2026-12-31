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

#include "advent/event.h"
#include "advent/state.h"
#include "advent/text.h"

#ifdef __cplusplus
extern "C" {
#endif

/*
 * Recebe as falas e os eventos, na ordem. As funções não podem lançar exceções nem
 * saltar para fora. event pode ser NULL.
 */
struct adv_out {
	void (*say)(void *ctx, const struct adv_speech *say);
	void (*event)(void *ctx, const struct adv_event *event);
	void *ctx;
};

/* Uma partida nova com as regras do original: perfil "legado", semente 511 */
void adv_init(struct adv_game *g);

/* Entre adv_init() e adv_start(): escolhe as correções e a semente */
void adv_setup(struct adv_game *g, uint32_t fixes, uint32_t seed);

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
	int  fixed; /* 1 + enum adv_fix_id da correção que mudou a leitura, ou 0 */
	char word1[ADV_WORDSIZE], word2[ADV_WORDSIZE];
};

/* fixes: as correções em vigor. Não consulta nem altera a partida. */
void adv_parse(const char *line, uint32_t fixes, struct adv_command *cmd);

/* ---- instantâneos e partidas salvas --------------------------------------- */

/*
 * Tudo o que define a partida: regras, semente, sorteio e pedido em aberto, com
 * versão e soma de verificação. Os bytes são os mesmos em qualquer sistema.
 */
#define X(f) + 4
#define Y(f, n) + 4 * (n)
enum {
	ADV_SNAPSHOT_SIZE = 8 + 4 + 4 + 4                 /* cabeçalho */
		ADV_SCALARS(X) ADV_ARRAYS(Y)
		+ 12 * ADV_MAXTRAV + 2 * ADV_WORDSIZE     /* sobras    */
		+ 4 * 31 + 4 + 4                          /* sorteio   */
		+ 6 * 4                                   /* pedido    */
		+ 8                                       /* soma      */
};
#undef X
#undef Y

enum adv_restore_result {
	ADV_RESTORE_OK,
	ADV_RESTORE_UNKNOWN, /* não é um instantâneo                 */
	ADV_RESTORE_NEWER,   /* de uma versão mais nova do jogo      */
	ADV_RESTORE_DAMAGED
};

void adv_snapshot(const struct adv_game *g, unsigned char out[ADV_SNAPSHOT_SIZE]);

/* Volta exatamente ao instantâneo. Em caso de erro, não altera a partida. */
enum adv_restore_result adv_restore(struct adv_game *g, const unsigned char *data,
				    size_t size);

/* A pontuação de agora, sem gastar o turno de "pontos" */
int adv_points(const struct adv_game *g);

/* Igual em qualquer sistema para partidas iguais, inclusive no sorteio. */
uint64_t adv_state_hash(const struct adv_game *g);

/* Formato do original: não guarda as regras nem o sorteio. */
#define ADV_LEGACY_SAVE_SIZE 2516
#define ADV_SAVE_MAX         2516 /* o maior dos dois formatos */

void adv_export_legacy(const struct adv_game *g,
		       unsigned char out[ADV_LEGACY_SAVE_SIZE]);

/*
 * Lê uma partida salva, nos dois formatos, em ADV_WAIT_LOAD. A partida continua com
 * as regras do arquivo; o formato antigo não as traz, e valem as que já estavam em
 * g. Em caso de erro, não altera a partida.
 */
enum adv_restore_result adv_import(struct adv_game *g, const unsigned char *data,
				   size_t size);

#ifdef __cplusplus
}
#endif
#endif
