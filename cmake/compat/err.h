/* Substituto mínimo de <err.h> para sistemas que não o têm (Windows). */
#ifndef ADVENT_COMPAT_ERR_H
#define ADVENT_COMPAT_ERR_H

#include <errno.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define warn(...)                                              \
	do {                                                   \
		int saved_errno_ = errno;                      \
		fprintf(stderr, "advent: ");                   \
		fprintf(stderr, __VA_ARGS__);                  \
		fprintf(stderr, ": %s\n", strerror(saved_errno_)); \
	} while (0)

#define err(code, ...)             \
	do {                       \
		warn(__VA_ARGS__); \
		exit(code);        \
	} while (0)

#endif
