/*
 * Correções dos defeitos do original. Cada uma é um bit de adv_game.fixes, e o ID
 * é o de docs/AUDITORIA.md. A semente fixa (B11) não tem bit: é adv_game.seed.
 */
#ifndef ADVENT_RULES_H
#define ADVENT_RULES_H

#include <stddef.h>
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

/* A ordem faz parte da partida salva: acrescente só no fim. */
#define ADV_FIXES(X)                                                          \
	X(A01) /* o local 140 encerra o jogo                            */    \
	X(A03) /* "back" vai ao lugar errado ou encerra o jogo          */    \
	X(A04) /* "look" com um anão ao lado leva ao "local 0"          */    \
	X(A05) /* "log" com um objeto encerra o jogo                    */    \
	X(B01) /* "fee fie foe foo" não funciona                        */    \
	X(B02) /* especiarias presas, corrente solta                    */    \
	X(B03) /* "plant" é sempre a planta vista de longe              */    \
	X(B04) /* "say" exige as chaves                                 */    \
	X(B05) /* abrir a ostra leva a pérola de volta                  */    \
	X(B06) /* o depósito não é descrito ao chegar                   */    \
	X(B07) /* o líquido na garrafa estraga a contagem de itens      */    \
	X(B08) /* zona livre do pirata deslocada                        */    \
	X(B10) /* "-r" sem partida salva dá 100 turnos de lâmpada       */    \
	X(B12) /* ">$<" na tela; anões acordados sem mensagem           */    \
	X(P02) /* qualquer resposta que não comece com "n" vale "sim"   */    \
	X(D02) /* "read", "brief", "hours" e "log" sem implementação    */    \
	X(B15) /* "downstream" anda rio acima                           */

enum adv_fix_id {
#define X(id) ADV_FIX_##id,
	ADV_FIXES(X)
#undef X
	ADV_FIX_COUNT
};

#define ADV_RULES_LEGACY 0u
#define ADV_RULES_FIXED  ((1u << ADV_FIX_COUNT) - 1u)
#define ADV_LEGACY_SEED  511u /* a mesma em toda partida do original (B11) */

const char *adv_fix_name(enum adv_fix_id id);

/*
 * "corrigido" ou "legado", seguido de ajustes: "corrigido,-A03", "legado,+B01".
 * Devolve 0, sem alterar *fixes, se não entender.
 */
int adv_rules_parse(const char *s, uint32_t *fixes);

/* Escreve na forma que adv_rules_parse() lê. */
#define ADV_RULES_TEXT 96
void adv_rules_format(uint32_t fixes, char out[ADV_RULES_TEXT]);

#ifdef __cplusplus
}
#endif
#endif
