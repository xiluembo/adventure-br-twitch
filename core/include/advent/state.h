/*
 * Estado completo de uma partida. Não tem ponteiros: copiar a struct é tirar um
 * instantâneo. Os nomes dos campos são os das variáveis globais do original
 * (legacy/advdef.h), para que as duas versões possam ser lidas lado a lado.
 */
#ifndef ADVENT_STATE_H
#define ADVENT_STATE_H

#include <stdint.h>

#include "advent/rng.h"
#include "advent/rules.h"

#ifdef __cplusplus
extern "C" {
#endif

#define ADV_MAXLOC   140 /* locais, de 1 a 140                    */
#define ADV_MAXOBJ   100 /* objetos, de 1 a 99                    */
#define ADV_NAMED    64  /* último objeto que tem textos          */
#define ADV_MAXMSG   201
#define ADV_MAXTRAV  17  /* saídas de um local, com o terminador  */
#define ADV_DWARVES  7   /* posições 1 a 5; a 6 é o pirata        */
#define ADV_MAXDIE   3
#define ADV_WORDSIZE 20

struct adv_trav {
	int32_t dest; /* -1 termina a lista */
	int32_t verb;
	int32_t cond;
};

/*
 * Lista única das variáveis do jogo. A struct, a partida salva e a comparação
 * com o original saem daqui, então um campo novo não fica esquecido.
 */
#define ADV_SCALARS(X)                                                        \
	X(verb) X(object) X(motion)     /* último comando                  */ \
	X(turns)                        /* mudanças de local               */ \
	X(loc) X(oldloc) X(oldloc2) X(newloc)                                 \
	X(tally) X(tally2)              /* tesouros por ver; perdidos      */ \
	X(limit) X(lmwarn)              /* lâmpada: turnos, aviso dado     */ \
	X(wzdark) X(closing) X(closed)                                        \
	X(holding)                      /* itens carregados                */ \
	X(detail)                       /* quantas vezes usou "look"       */ \
	X(knfloc)                       /* local da faca                   */ \
	X(clock1) X(clock2) X(panic)    /* fechamento da caverna           */ \
	X(dflag)                        /* 0: anões inativos               */ \
	X(daltloc) X(dkill)                                                   \
	X(chloc) X(chloc2)              /* esconderijo do pirata           */ \
	X(bonus) X(numdie)                                                    \
	X(object1)                      /* verbo sem objeto: há mais de um */ \
	X(gaveup) X(foobar)

#define ADV_ARRAYS(X)                                                         \
	X(place, ADV_MAXOBJ)            /* -1: carregado                   */ \
	X(fixed, ADV_MAXOBJ)            /* segundo local; -1: preso        */ \
	X(visited, ADV_MAXLOC + 1)                                            \
	X(prop, ADV_MAXOBJ)             /* situação do objeto              */ \
	X(dloc, ADV_DWARVES) X(dseen, ADV_DWARVES) X(odloc, ADV_DWARVES)

/* O que a partida espera agora */
enum adv_pending {
	ADV_NOT_STARTED,
	ADV_WAIT_COMMAND,
	ADV_WAIT_YESNO, /* o campo question diz qual é a pergunta       */
	ADV_WAIT_MORE,  /* pausa da lista de palavras: qualquer entrada */
	ADV_WAIT_LOAD,  /* adv_import() e adv_load_done()               */
	ADV_OVER        /* o campo end diz o motivo                     */
};

enum adv_question {
	ADV_Q_NONE,
	ADV_Q_INSTRUCTIONS,
	ADV_Q_RESURRECT,
	ADV_Q_QUIT,
	ADV_Q_DRAGON,
	ADV_Q_OYSTER
};

enum adv_end {
	ADV_RUNNING,
	ADV_END_SAVED,          /* pediu para salvar; quem chama grava        */
	ADV_END_QUIT,           /* desistiu                                   */
	ADV_END_NOT_RESURRECTED,
	ADV_END_THIRD_DEATH,
	ADV_END_CLOSING_DEATH,  /* morreu com a caverna fechando              */
	ADV_END_DWARVES,        /* acordou os anões no depósito               */
	ADV_END_LAMP_OUT,       /* do lado de fora, sem lâmpada               */
	ADV_END_BLAST_VICTORY,
	ADV_END_BLAST_LAVA,
	ADV_END_BLAST_SELF,
	ADV_END_ERROR           /* "Fatal error"; o número fica em error      */
};

/* De onde continuar depois de uma pergunta feita no meio do turno */
enum adv_resume {
	ADV_NEXT_TURN,
	ADV_AFTER_DWARVES,
	ADV_AFTER_DWARFEND,
	ADV_FIRST_TURN /* "-r": a semente ainda não foi definida */
};

struct adv_game {
#define X(name) int32_t name;
	ADV_SCALARS(X)
#undef X
#define X(name, count) int32_t name[count];
	ADV_ARRAYS(X)
#undef X
	/* Sobra de um comando para o outro, e "back" depende disso (A03) */
	struct adv_trav travel[ADV_MAXTRAV];
	char word1[ADV_WORDSIZE], word2[ADV_WORDSIZE];
	struct adv_rng rng;

	int32_t pending;  /* enum adv_pending  */
	int32_t question; /* enum adv_question */
	int32_t resume;   /* enum adv_resume   */
	int32_t listed;   /* próxima palavra da lista em ADV_WAIT_MORE */
	int32_t end;      /* enum adv_end      */
	int32_t error;

	/* Regras da partida, que não mudam depois do começo */
	uint32_t fixes; /* 1 << enum adv_fix_id */
	uint32_t seed;
};

#ifdef __cplusplus
}
#endif
#endif
