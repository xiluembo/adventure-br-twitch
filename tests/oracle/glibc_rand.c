#include "glibc_rand.h"

int glibc_rand_next(struct glibc_rand *g)
{
	/* r[i] += r[i-3], em círculo e módulo 2^32; o bit 0 é descartado */
	uint32_t v = g->r[g->pos] + g->r[(g->pos + 28) % 31];

	g->r[g->pos] = v;
	g->pos = (g->pos + 1) % 31;

	return (int)(v >> 1);
}

void glibc_srand(struct glibc_rand *g, uint32_t seed)
{
	int64_t word = seed ? (int32_t)seed : 1;
	int i;

	g->r[0] = (uint32_t)word;
	for (i = 1; i < 31; ++i) {
		word = (16807 * word) % 2147483647;
		if (word < 0)
			word += 2147483647;
		g->r[i] = (uint32_t)word;
	}

	g->pos = 3;
	for (i = 0; i < 310; ++i)
		(void)glibc_rand_next(g);
}
