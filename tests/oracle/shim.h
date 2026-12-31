/*
 * Incluído à força antes de cada .c do original. Desvia entrada, saída,
 * sorteio e encerramento para o oráculo, sem tocar no código do jogo.
 */
#ifndef ORACLE_SHIM_H
#define ORACLE_SHIM_H

/* Os cabeçalhos do sistema precisam vir antes das macros. */
#include <ctype.h>
#include <err.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "oracle.h"

int legacy_main(int argc, char *argv[]);

#undef putchar
#undef warn
#undef err

#define main            legacy_main
#define exit(code)      oracle_exit(code)
#define rand()          oracle_rand()
#define srand(seed)     oracle_srand(seed)
#define getenv(name)    oracle_getenv(name)
#define fgets(b, n, f)  oracle_fgets((b), (n), __func__)
#define printf          oracle_printf
#define putchar(c)      oracle_putc(c)
#define fputc(c, f)     oracle_putc(c)
#define fputs(s, f)     oracle_puts(s)
#define warn            oracle_warn
#define err             oracle_err

#endif
