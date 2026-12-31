/*
 * Gerador idêntico ao rand() da glibc (TYPE_3). Faz parte do estado da partida:
 * a mesma semente dá a mesma sequência em qualquer sistema.
 */
#ifndef ADVENT_RNG_H
#define ADVENT_RNG_H

#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

struct adv_rng {
	uint32_t r[31];
	int32_t  pos;
	uint32_t draws; /* sorteios desde a última semente */
};

void adv_rng_seed(struct adv_rng *g, uint32_t seed);
int  adv_rng_next(struct adv_rng *g); /* 0 a 2^31 - 1 */

#ifdef __cplusplus
}
#endif
#endif
