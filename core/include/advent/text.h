/*
 * Falas e textos. O motor não produz texto: emite falas, que um pacote de
 * textos transforma no idioma escolhido.
 */
#ifndef ADVENT_TEXT_H
#define ADVENT_TEXT_H

#include <stddef.h>

#include "advent/state.h"

#ifdef __cplusplus
extern "C" {
#endif

/* Frases com chave [ui.<nome>] no arquivo de textos */
#define ADV_PHRASES(X)                                                        \
	/* do jogo */                                                         \
	X(NOT_HERE, "objeto_ausente") X(DO_WHAT, "fazer_o_que")               \
	X(WHAT, "acao_com_que") X(SAID, "disse") X(GRAMMAR, "frase_invalida") \
	X(NO_VERB, "acao_sem_uso") X(NO_IVERB, "acao_sozinha_sem_uso")        \
	X(DWARVES, "anoes_presentes") X(KNIVES, "anoes_atiram")               \
	X(KNIVES_HIT, "anoes_acertam")                                        \
	X(SCORE_TREASURES, "pontos_tesouros") X(SCORE_SURVIVAL, "pontos_vida") \
	X(SCORE_DWARVES, "pontos_anoes") X(SCORE_CLOSING, "pontos_fechamento") \
	X(SCORE_BONUS, "pontos_bonus") X(SCORE_TOTAL, "pontos_total")         \
	X(FATAL, "erro_fatal")                                                \
	X(ANSWER, "responda_sim_ou_nao") X(HOURS, "horario")                  \
	/* do terminal */                                                     \
	X(MORE, "continuar") X(BAD_FLAG, "opcao_desconhecida")                \
	X(SAVE_NAME, "nome_para_salvar") X(LOAD_NAME, "nome_para_carregar")   \
	X(SAVED, "salvo") X(LOADED, "carregado") X(SAVE_FAILED, "erro_salvar") \
	X(NO_SAVE, "erro_sem_arquivo") X(BAD_SAVE, "erro_arquivo_invalido") \
	X(NEWER_SAVE, "erro_arquivo_mais_novo")

enum adv_phrase {
#define X(id, key) ADV_PHRASE_##id,
	ADV_PHRASES(X)
#undef X
	ADV_PHRASE_COUNT
};

enum adv_speech_kind {
	ADV_SAY_MESSAGE,     /* id: mensagem                                */
	ADV_SAY_PLACE_LONG,  /* id: local                                   */
	ADV_SAY_PLACE_SHORT, /* id: local                                   */
	ADV_SAY_OBJECT_NAME, /* id: objeto, como no inventário              */
	ADV_SAY_OBJECT,      /* id: objeto; number: situação                */
	ADV_SAY_PHRASE,      /* id: enum adv_phrase; word e number          */
	ADV_SAY_VOCAB        /* word: item da lista; number: 1 no fim da linha */
};

struct adv_speech {
	enum adv_speech_kind kind;
	int         id;
	int         number;
	const char *word; /* válida só durante a chamada */
};

#define ADV_MAX_STATES 6

struct adv_text {
	const char *place_long[ADV_MAXLOC + 1];
	const char *place_short[ADV_MAXLOC + 1];
	const char *object_name[ADV_NAMED + 1];
	const char *object[ADV_NAMED + 1][ADV_MAX_STATES];
	const char *message[ADV_MAXMSG + 1];
	const char *phrase[ADV_PHRASE_COUNT];
};

/* Entrega um trecho de texto, que não termina em '\0' */
typedef void (*adv_put_fn)(void *ctx, const char *s, size_t len);

void adv_text_render(const struct adv_text *text, const struct adv_speech *say,
		     adv_put_fn put, void *ctx);

struct adv_text_error {
	int  line; /* 0 quando falta uma chave */
	char what[96];
};

/*
 * Lê um arquivo de textos já carregado em buf, terminado em '\0'. Altera buf, e
 * os textos apontam para dentro dele. Devolve 1, ou 0 com o erro preenchido.
 */
int adv_text_parse(struct adv_text *text, char *buf, struct adv_text_error *err);

/*
 * Os textos já vêm quebrados em linhas de até ADV_TEXT_WIDTH letras. Junta as linhas que só
 * quebraram por falta de espaço, para leitores de tela lerem frases inteiras. As listas e
 * os letreiros ficam como estão.
 */
#define ADV_TEXT_WIDTH 66
void adv_unwrap(char *text);

#ifdef __cplusplus
}
#endif
#endif
