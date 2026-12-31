/* Uso interno do motor. */
#ifndef ADVENT_VM_H
#define ADVENT_VM_H

#include <setjmp.h>
#include <stddef.h>

#include "advent/game.h"
#include "advent/world.h"

/*
 * No MinGW de 64 bits, longjmp() percorre os quadros da pilha como numa exceção, e
 * falha com STATUS_BAD_STACK. Sem o quadro, é um salto simples, e basta: não há
 * nada a desfazer no caminho.
 */
#if defined(__MINGW32__) && defined(__x86_64__)
#define ADV_SETJMP(buf) _setjmp((buf), NULL)
#else
#define ADV_SETJMP(buf) setjmp(buf)
#endif

#if defined(_MSC_VER)
#define ADV_NORETURN __declspec(noreturn)
#else
#define ADV_NORETURN __attribute__((noreturn))
#endif

/*
 * Uma chamada em andamento. Qualquer regra pode parar o jogo para esperar uma
 * entrada ou encerrar a partida: o salto volta ao início da chamada, dentro de
 * game.c, e nunca passa pelo código de quem chamou.
 */
struct vm {
	struct adv_game      *g;
	const struct adv_out *out;
	jmp_buf               unwind;
	struct adv_game       seen;  /* até onde os eventos já contaram    */
	int                   quiet; /* mudança que o texto não revela     */
	int                   looking; /* este turno é "look": não sai do lugar */
};

/* game.c */
ADV_NORETURN void adv_wait_for(struct vm *v, enum adv_pending what);
ADV_NORETURN void adv_ask(struct vm *v, enum adv_question q, enum adv_resume then);
ADV_NORETURN void adv_finish(struct vm *v, enum adv_end why);
ADV_NORETURN void adv_bug(struct vm *v, int n);

/* event.c */
void adv_sync(struct vm *v);
void adv_emit(struct vm *v, enum adv_event_kind kind, int a, int b, int c);
int  adv_fix(struct vm *v, enum adv_fix_id id);

/* say.c */
void adv_rspeak(struct vm *v, int msg);
void adv_pspeak(struct vm *v, int obj, int state);
void adv_phrase(struct vm *v, enum adv_phrase id, int number, const char *word);
void adv_actspk(struct vm *v, int verb);
void adv_needobj(struct vm *v);
const char *adv_probj(const struct adv_game *g);
void adv_describe(struct vm *v);
void adv_descitem(struct vm *v);
void adv_list_words(struct vm *v, int from);
void adv_inventory(struct vm *v);

/* world.c */
int  adv_cond_at(int loc);
int  adv_dark(const struct adv_game *g);
int  adv_here(const struct adv_game *g, int obj);
int  adv_toting(const struct adv_game *g, int obj);
int  adv_at(const struct adv_game *g, int obj);
int  adv_forced(int loc);
int  adv_nopirat(struct vm *v, int loc);
int  adv_pct(struct adv_game *g, int x);
void adv_move(struct adv_game *g, int obj, int where);
void adv_carry(struct adv_game *g, int obj);
void adv_drop(struct adv_game *g, int obj, int where);
int  adv_put(struct adv_game *g, int obj, int where, int pval);
int  adv_dcheck(const struct adv_game *g);
int  adv_liq(const struct adv_game *g);
int  adv_liqloc(int loc);

/* travel.c */
void adv_domove(struct vm *v);

/* dwarves.c */
void adv_dwarves(struct vm *v);

/* end.c */
void adv_score(struct vm *v);
ADV_NORETURN void adv_death(struct vm *v, enum adv_resume then,
			    enum adv_death_cause cause);
void adv_reincarnate(struct vm *v, int yes);
ADV_NORETURN void adv_dwarfend(struct vm *v);
ADV_NORETURN void adv_normend(struct vm *v, enum adv_end why);

/* verbs.c */
void adv_trverb(struct vm *v);
void adv_vtake(struct vm *v);
void adv_vopen(struct vm *v);
void adv_vkill(struct vm *v);
void adv_vkill_dragon(struct vm *v);
void adv_vread(struct vm *v);
void adv_vsay(struct vm *v);
void adv_veat(struct vm *v);
void adv_vdrink(struct vm *v);
void adv_vfill(struct vm *v);
void adv_vblast(struct vm *v);

/* iverbs.c */
void adv_itverb(struct vm *v);

#endif
