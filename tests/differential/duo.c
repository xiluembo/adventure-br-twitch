#include "duo.h"

#include <stdio.h>
#include <string.h>

#include "advent/text_en.h"
#include "oracle.h"
#include "oracle_state.h"

#define SAVE_FILE "./.adventure"

static void put(void *ctx, const char *s, size_t len)
{
	struct duo *d = ctx;

	if (len > sizeof(d->out) - 1 - d->len)
		len = sizeof(d->out) - 1 - d->len;
	memcpy(d->out + d->len, s, len);
	d->len += len;
	d->out[d->len] = '\0';
}

static void say(void *ctx, const struct adv_speech *s)
{
	struct duo *d = ctx;

	if (d->speech)
		d->speech(d, s);
	adv_text_render(&adv_text_en, s, put, ctx);
}

static void tell(struct duo *d, enum adv_phrase id, const char *word)
{
	struct adv_speech s = { ADV_SAY_PHRASE, 0, 0, NULL };

	s.id = id;
	s.word = word;
	say(d, &s);
}

static void fail(struct duo *d, const char *what, const char *detail)
{
	if (d->failed)
		return;
	d->failed = 1;
	snprintf(d->why, sizeof(d->why), "após %d linhas: %s\n%s", d->count,
		 what, detail);
}

static void compare(struct duo *d, const char *output)
{
	char msg[4096] = "";

	if (strcmp(output, d->out) != 0) {
		snprintf(msg, sizeof(msg), "--- original\n%.1500s\n--- núcleo\n%.1500s\n",
			 output, d->out);
		fail(d, "texto diferente", msg);
	}
	if (!oracle_state_equal(&d->g, msg, sizeof(msg)))
		fail(d, "estado diferente", msg);
	if (d->show)
		fputs(d->out, stdout);
	d->len = 0;
	d->out[0] = '\0';
}

/* Faz pelo núcleo o que o terminal faria com "load" */
static void loads(struct duo *d, const struct adv_out *out)
{
	int ok = d->save && adv_import(&d->g, d->save, ADV_LEGACY_SAVE_SIZE) ==
				ADV_RESTORE_OK;

	tell(d, ok ? ADV_PHRASE_LOADED : ADV_PHRASE_NO_SAVE, SAVE_FILE);
	adv_load_done(&d->g, out, ok);
}

static const char *next_line(void *ctx, enum oracle_prompt prompt, const char *output)
{
	static const enum adv_pending expected[] = {
		ADV_WAIT_COMMAND, ADV_WAIT_YESNO, ADV_WAIT_MORE
	};
	struct duo *d = ctx;
	struct adv_out out = { say, NULL, d };
	const char *line;

	if (d->g.pending == ADV_NOT_STARTED)
		adv_start(&d->g, &out, d->arg != NULL);
	if (d->g.pending == ADV_WAIT_LOAD) /* "-r" */
		loads(d, &out);

	if (d->g.pending != (int)expected[prompt])
		fail(d, "outro pedido de entrada", d->out);
	if (prompt == ORACLE_MORE)
		tell(d, ADV_PHRASE_MORE, NULL);
	else
		put(d, "> ", 2);
	compare(d, output);
	if (d->failed)
		return NULL;

	if (prompt == ORACLE_COMMAND && d->commands++ == 0 && d->setup)
		d->setup(d);
	line = d->count < DUO_MAX_LINES ? d->next(d) : NULL;
	if (!line) {
		d->left = 1;
		return NULL;
	}
	snprintf(d->lines[d->count], sizeof(d->lines[0]), "%s", line);
	line = d->lines[d->count++];
	if (d->show)
		puts(line);
	if (adv_submit(&d->g, &out, line) == ADV_WAIT_LOAD)
		loads(d, &out);
	return line;
}

int duo_play(struct duo *d)
{
	struct oracle_result r;

	d->commands = d->left = d->count = d->failed = 0;
	d->len = 0;
	d->out[0] = d->why[0] = '\0';
	adv_init(&d->g);
	oracle_state_clean();
	oracle_srand(1); /* a semente padrão de rand() */
	oracle_set_home(".");
	if (!d->save)
		remove(SAVE_FILE);

	r = oracle_run(d->arg, next_line, d);
	if (d->failed || d->left)
		return !d->failed;

	if (d->g.pending != ADV_OVER) {
		fail(d, "o original acabou e o núcleo não", oracle_output());
		return 0;
	}
	if (d->g.end == ADV_END_SAVED) {
		tell(d, ADV_PHRASE_SAVED, SAVE_FILE);
		if (r.exited)
			fail(d, "o original não salvou", oracle_output());
	} else if (!r.exited || r.code != -1) {
		fail(d, "o original não encerrou", oracle_output());
	}
	compare(d, oracle_output());
	return !d->failed;
}

void duo_push(struct duo *d)
{
	oracle_state_set(&d->g);
}

/* ---- redução ------------------------------------------------------------- */

struct replay {
	char lines[DUO_MAX_LINES][80];
	int  count, pos;
	void *data;
	void (*setup)(struct duo *d);
};

static struct replay rp;

static const char *replay_next(struct duo *d)
{
	(void)d;
	return rp.pos < rp.count ? rp.lines[rp.pos++] : NULL;
}

static int still_fails(struct duo *d)
{
	rp.pos = 0;
	return !duo_play(d);
}

void duo_report(struct duo *d)
{
	const char *(*next)(struct duo *) = d->next;
	int size, i;

	memcpy(rp.lines, d->lines, sizeof(rp.lines));
	rp.count = d->count;
	d->next = replay_next;
	if (!still_fails(d)) {
		printf("falha que não se repete só com as linhas:\n%s\n", d->why);
		d->next = next;
		return;
	}
	for (size = rp.count / 2; size > 0; size /= 2) {
		for (i = 0; i + size <= rp.count;) {
			static struct replay old;

			old = rp;
			memmove(rp.lines[i], rp.lines[i + size],
				(size_t)(rp.count - i - size) * sizeof(rp.lines[0]));
			rp.count -= size;
			if (!still_fails(d)) {
				rp = old;
				i += size;
			}
		}
	}
	still_fails(d);
	printf("menor roteiro (%d linhas):\n", rp.count);
	for (i = 0; i < rp.count; ++i)
		printf("  %s\n", rp.lines[i]);
	printf("%s\n", d->why);
	d->next = next;
}
