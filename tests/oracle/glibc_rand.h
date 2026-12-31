/*
 * Gerador idêntico ao rand() da glibc (TYPE_3), para que o original produza a
 * mesma sequência em qualquer sistema.
 */
#ifndef GLIBC_RAND_H
#define GLIBC_RAND_H

#include <stdint.h>

struct glibc_rand {
	uint32_t r[31];
	int      pos;
};

void glibc_srand(struct glibc_rand *g, uint32_t seed);
int  glibc_rand_next(struct glibc_rand *g);

#endif
