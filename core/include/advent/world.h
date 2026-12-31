/* Dados fixos do mundo: mapa, vocabulário, códigos de objetos e verbos. */
#ifndef ADVENT_WORLD_H
#define ADVENT_WORLD_H

#include <stddef.h>

#include "advent/state.h"

#ifdef __cplusplus
extern "C" {
#endif

/* Objetos */
enum {
	KEYS = 1, LAMP = 2, GRATE = 3, CAGE = 4, ROD = 5, ROD2 = 6, STEPS = 7,
	BIRD = 8, DOOR = 9, PILLOW = 10, SNAKE = 11, FISSURE = 12, TABLET = 13,
	CLAM = 14, OYSTER = 15, MAGAZINE = 16, DWARF = 17, KNIFE = 18, FOOD = 19,
	BOTTLE = 20, WATER = 21, OIL = 22, MIRROR = 23, PLANT = 24, PLANT2 = 25,
	AXE = 28, DRAGON = 31, CHASM = 32, TROLL = 33, TROLL2 = 34, BEAR = 35,
	MESSAGE = 36, VEND = 38, BATTERIES = 39,
	/* tesouros */
	NUGGET = 50, COINS = 54, CHEST = 55, EGGS = 56, TRIDENT = 57, VASE = 58,
	EMERALD = 59, PYRAMID = 60, PEARL = 61, RUG = 62, SPICES = 63, CHAIN = 64,
	FIRST_TREASURE = NUGGET, LAST_TREASURE = 79
};

/* Movimentos com regra própria */
enum { NULLX = 21, BACK = 8, LOOK = 57, CAVE = 67, ENTRANCE = 64, DEPRESSION = 63 };

/* Ações */
enum {
	TAKE = 1, DROP, SAY, OPEN, NOTHING, LOCK, ON, OFF, WAVE, CALM, WALK,
	KILL, POUR, EAT, DRINK, RUB, THROW, QUIT, FIND, INVENTORY, FEED, FILL,
	BLAST, SCORE, FOO, BRIEF, READ, BREAK, WAKE, SUSPEND, HOURS, LOG, LOAD
};

/* Bits de adv_cond */
enum { LIGHT = 1, WATOIL = 2, LIQUID = 4, NOPIRAT = 8 };

/* Tipos de palavra: código / 1000 */
enum { WORD_MOTION, WORD_OBJECT, WORD_VERB, WORD_NOTICE };

struct adv_word {
	const char *text;
	int         code;
};

extern const struct adv_word adv_vocab[];
extern const int             adv_vocab_size;

/* Índice 1 a 140; cada lista termina em dest = -1 */
extern const struct adv_trav *const adv_map[ADV_MAXLOC + 1];
extern const int                    adv_cond[ADV_MAXLOC + 1];
extern const int                    adv_actmsg[32];

/* Situações que têm texto: prop de 0 a adv_object_states[obj] - 1. Objetos sem
 * texto nenhum têm -1. */
extern const int adv_object_states[ADV_NAMED + 1];

/* Procura uma palavra como o original: ver core/src/parse.c */
int adv_vocab_code(const char *word, int min);

/* O mesmo, com as correções B01, B03 e B15 */
int adv_vocab_fixed(const char *word, int min, uint32_t fixes);

#ifdef __cplusplus
}
#endif
#endif
