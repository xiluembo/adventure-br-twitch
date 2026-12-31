#include "oracle.h"
#include "advent/rng.h"

#include <setjmp.h>
#include <stdarg.h>
#include <stdio.h>
#include <string.h>

int legacy_main(int argc, char *argv[]);

static struct {
	oracle_next_fn    next;
	void             *ctx;
	jmp_buf           unwind;
	int               code;
	char              out[1 << 16];
	size_t            len;
	char              line[1024]; /* linha ainda não lida por completo */
	size_t            line_pos;
	char              home[512];
	struct adv_rng    rng;
	unsigned          seed;
} o;

static void append(const char *s, size_t n)
{
	if (n > sizeof(o.out) - 1 - o.len)
		n = sizeof(o.out) - 1 - o.len;
	memcpy(o.out + o.len, s, n);
	o.len += n;
	o.out[o.len] = '\0';
}

const char *oracle_output(void) { return o.out; }
void oracle_clear(void) { o.len = 0; o.out[0] = '\0'; }
struct adv_rng *oracle_rng(void) { return &o.rng; }
unsigned oracle_seed(void) { return o.seed; }
unsigned long oracle_draws(void) { return o.rng.draws; }

void oracle_set_home(const char *dir)
{
	snprintf(o.home, sizeof(o.home), "%s", dir);
}

struct oracle_result oracle_run(const char *arg, oracle_next_fn next, void *ctx)
{
	char name[] = "advent", opt[16] = "";
	char *argv[] = { name, opt, NULL };
	struct oracle_result res = { 0, 0 };

	if (arg)
		snprintf(opt, sizeof(opt), "%s", arg);
	o.next = next;
	o.ctx = ctx;
	o.line[0] = '\0';
	o.line_pos = 0;
	oracle_clear();

	if (setjmp(o.unwind)) {
		res.exited = 1;
		res.code = o.code;
		return res;
	}
	res.code = legacy_main(arg ? 2 : 1, argv);
	return res;
}

struct oracle_result oracle_call(void (*fn)(void))
{
	struct oracle_result res = { 0, 0 };

	if (setjmp(o.unwind)) {
		res.exited = 1;
		res.code = o.code;
		return res;
	}
	fn();
	return res;
}

void oracle_exit(int code)
{
	o.code = code;
	longjmp(o.unwind, 1);
}

int oracle_rand(void)
{
	return adv_rng_next(&o.rng);
}

void oracle_srand(unsigned seed)
{
	o.seed = seed;
	adv_rng_seed(&o.rng, seed);
}

char *oracle_getenv(const char *name)
{
	return strcmp(name, "HOME") == 0 && o.home[0] ? o.home : NULL;
}

/* Reproduz fgets(), inclusive o corte de linhas maiores que o buffer. */
char *oracle_fgets(char *buf, int size, const char *caller)
{
	enum oracle_prompt prompt = ORACLE_COMMAND;
	int n = 0;

	if (strcmp(caller, "yes") == 0)
		prompt = ORACLE_YESNO;
	else if (strcmp(caller, "outwords") == 0)
		prompt = ORACLE_MORE;

	if (!o.line[o.line_pos]) {
		const char *s = o.next ? o.next(o.ctx, prompt, o.out) : NULL;

		oracle_clear();
		if (!s)
			return NULL;
		snprintf(o.line, sizeof(o.line), "%s\n", s);
		o.line_pos = 0;
	}

	while (n < size - 1 && o.line[o.line_pos]) {
		buf[n] = o.line[o.line_pos++];
		if (buf[n++] == '\n')
			break;
	}
	buf[n] = '\0';
	return buf;
}

int oracle_printf(const char *fmt, ...)
{
	char tmp[2048];
	va_list ap;
	int n;

	va_start(ap, fmt);
	n = vsnprintf(tmp, sizeof(tmp), fmt, ap);
	va_end(ap);
	append(tmp, strlen(tmp));
	return n;
}

int oracle_putc(int c)
{
	char ch = (char)c;

	append(&ch, 1);
	return c;
}

int oracle_puts(const char *s)
{
	append(s, strlen(s));
	return 0;
}

void oracle_warn(const char *fmt, ...)
{
	char tmp[2048];
	va_list ap;

	va_start(ap, fmt);
	vsnprintf(tmp, sizeof(tmp), fmt, ap);
	va_end(ap);
	oracle_puts(tmp);
	oracle_putc('\n');
}

void oracle_err(int code, const char *fmt, ...)
{
	char tmp[2048];
	va_list ap;

	va_start(ap, fmt);
	vsnprintf(tmp, sizeof(tmp), fmt, ap);
	va_end(ap);
	oracle_puts(tmp);
	oracle_exit(code);
}
