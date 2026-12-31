/*
 * O executável novo contra o original, com as mesmas entradas: saída, código e
 * partidas salvas. Aqui o original usa o rand() do sistema, não o do oráculo.
 *
 * Uso: test_terminal <novo> <original> <quantidade>
 */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include <unistd.h>

#include "advent/world.h"

static struct adv_rng rng;
static int pick(int n) { return adv_rng_next(&rng) % n; }

static const char *word(int type)
{
	for (;;) {
		const struct adv_word *w = &adv_vocab[pick(adv_vocab_size)];

		if (w->code / 1000 == type)
			return w->text;
	}
}

/* Começa na superfície, com um caminho até a caverna em metade dos casos */
static void write_script(int i, int answer)
{
	FILE *fp = fopen("in.txt", "wb");
	const char *verb;
	int n = 5 + pick(150);

	if (!fp)
		exit(2);
	if (answer)
		fputs(pick(2) ? "y\n" : "n\n", fp);
	if (answer && i % 2)
		fputs("in\nget lamp\nget keys\non\nxyzzy\nget rod\nw\nw\n", fp);
	while (n--) {
		switch (pick(16)) {
		case 0: case 1: case 2:
			verb = word(WORD_VERB);
			fprintf(fp, "%s %s\n", verb, word(WORD_OBJECT));
			break;
		case 3:
			fprintf(fp, "%s\n", word(WORD_VERB));
			break;
		case 4:
			fprintf(fp, "help help\n");
			break;
		case 5: { /* linha maior que o buffer do original (P11) */
			int k = 60 + pick(60);

			while (k--)
				fputc("nsew d"[pick(6)], fp);
			fputc('\n', fp);
			break;
		}
		case 6:
			fputs(pick(2) ? "\n" : "y\r\n", fp);
			break;
		default:
			fprintf(fp, "%s\n", word(WORD_MOTION));
		}
	}
	if (pick(2))
		fputs("suspend\n", fp);
	fclose(fp);
}

static int run(const char *dir, const char *args)
{
	char cmd[512];

	snprintf(cmd, sizeof(cmd),
		 "HOME=home ./%s/advent %s %s < in.txt > %s/out.txt 2> %s/err.txt",
		 dir, strcmp(dir, "novo") == 0 ? "--lang en --rules legado" : "", args, dir, dir);
	return system(cmd);
}

static size_t slurp(const char *path, char *buf, size_t max)
{
	FILE *fp = fopen(path, "rb");
	size_t n = 0;

	if (fp) {
		n = fread(buf, 1, max, fp);
		fclose(fp);
	}
	return n;
}

static int equal(const char *a, const char *b)
{
	static char x[1 << 20], y[1 << 20];
	size_t n = slurp(a, x, sizeof(x));

	return n == slurp(b, y, sizeof(y)) && memcmp(x, y, n) == 0;
}

int main(int argc, char *argv[])
{
	int i, count = argc > 3 ? atoi(argv[3]) : 0;
	int saved = 0;

	if (argc < 4)
		return 2;
	/* com o mesmo nome, os avisos em stderr também saem iguais */
	mkdir("novo", 0777);
	mkdir("original", 0777);
	mkdir("home", 0777);
	unlink("novo/advent");
	unlink("original/advent");
	if (symlink(argv[1], "novo/advent") || symlink(argv[2], "original/advent"))
		return 2;
	unlink("home/.adventure");

	for (i = 1; i <= count; ++i) {
		/* continua a partida salva, quando houver, em uma de cada três */
		const char *args = i % 3 == 0 ? "-r" : i % 50 == 1 ? "-x -d" : "";
		int a, b, had = 0, has_a, has_b;
		struct stat st;

		adv_rng_seed(&rng, (uint32_t)i);
		write_script(i, args[0] == '\0' || args[1] == 'x');
		had = stat("home/.adventure", &st) == 0;
		if (had && rename("home/.adventure", "base.sav"))
			return 2;

		/* os dois partem do mesmo arquivo, gravado ora por um, ora por outro */
		if (had && system("cp base.sav home/.adventure"))
			return 2;
		a = run("novo", args);
		has_a = rename("home/.adventure", "novo.sav") == 0;
		if (had && system("cp base.sav home/.adventure"))
			return 2;
		b = run("original", args);
		has_b = rename("home/.adventure", "original.sav") == 0;

		if (a != b || has_a != has_b ||
		    !equal("novo/out.txt", "original/out.txt") ||
		    !equal("novo/err.txt", "original/err.txt") ||
		    (has_a && !equal("novo.sav", "original.sav"))) {
			printf("caso %d (%s): códigos %d e %d; veja a pasta do teste\n",
			       i, args, a, b);
			return 1;
		}
		saved += has_a;
		if (has_a && rename(i % 2 ? "novo.sav" : "original.sav", "home/.adventure"))
			return 2;
	}
	printf("%d execuções iguais, %d com partida salva\n", count, saved);
	return saved > count / 10 ? 0 : 1;
}
