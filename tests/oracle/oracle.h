/* Executa o jogo original dentro de um teste, um pedido de entrada por vez. */
#ifndef ORACLE_H
#define ORACLE_H

#ifdef __cplusplus
extern "C" {
#endif

#if defined(_MSC_VER)
#define ORACLE_NORETURN __declspec(noreturn)
#else
#define ORACLE_NORETURN __attribute__((noreturn))
#endif

enum oracle_prompt {
	ORACLE_COMMAND, /* "> " do jogo                       */
	ORACLE_YESNO,   /* pergunta de sim ou não             */
	ORACLE_MORE     /* pausa da listagem de vocabulário   */
};

/*
 * Chamada a cada pedido de entrada, com o texto impresso desde o anterior. As
 * variáveis globais do jogo (advdec.h) podem ser lidas e alteradas aqui.
 * Devolve a linha sem '\n', ou NULL para fim de entrada.
 */
typedef const char *(*oracle_next_fn)(void *ctx, enum oracle_prompt prompt,
				      const char *output);

struct oracle_result {
	int exited; /* 1: o jogo chamou exit(); 0: a função retornou */
	int code;
};

/* Joga uma partida inteira. args: opções extras, como "-r", ou NULL. */
struct oracle_result oracle_run(const char *arg, oracle_next_fn next, void *ctx);

/* Chama uma função isolada do jogo com exit() protegido. */
struct oracle_result oracle_call(void (*fn)(void));

const char *oracle_output(void); /* texto desde o último pedido */
void oracle_clear(void);
void oracle_set_home(const char *dir);

struct adv_rng;
struct adv_rng *oracle_rng(void);
unsigned oracle_seed(void);         /* última semente usada            */
unsigned long oracle_draws(void);   /* sorteios desde a última semente */

/* Pontos de desvio usados por shim.h */
ORACLE_NORETURN void oracle_exit(int code);
ORACLE_NORETURN void oracle_err(int code, const char *fmt, ...);
void oracle_warn(const char *fmt, ...);
int oracle_rand(void);
void oracle_srand(unsigned seed);
char *oracle_getenv(const char *name);
char *oracle_fgets(char *buf, int size, const char *caller);
int oracle_printf(const char *fmt, ...);
int oracle_putc(int c);
int oracle_puts(const char *s);

#ifdef __cplusplus
}
#endif
#endif
