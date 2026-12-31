/* Situações montadas para os testes. */
#ifndef SCENES_H
#define SCENES_H

#include "advent/game.h"

/* Sorteio dos testes, separado do sorteio do jogo */
void pick_seed(unsigned seed);
int  pick(int n); /* 0 a n - 1 */

int  pick_place(void); /* local onde o jogador pode ficar parado */
const char *pick_word(int type);

enum { SCENE_LAMP, SCENE_DARK, SCENE_EMERALD, SCENE_BEAR, SCENE_OPENED,
       SCENE_CLOSING, SCENE_REPOSITORY, SCENE_COUNT };

/* Partem de uma partida nova, com o jogador em loc */
void scene_fixed(struct adv_game *g, int scene, int loc);
void scene_random(struct adv_game *g);

#endif
