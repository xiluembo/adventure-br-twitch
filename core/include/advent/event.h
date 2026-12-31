/*
 * O que aconteceu, sem depender de texto. Os eventos saem na ordem, misturados às
 * falas: uma mudança sempre vem antes da fala que a conta.
 *
 * Um evento "visible" diz só o que o texto do jogo já mostrou. Os outros servem ao
 * diário, ao mapa e aos testes, e não podem chegar ao público. O mesmo vale para o
 * número do local nas falas: use adv_place_look().
 */
#ifndef ADVENT_EVENT_H
#define ADVENT_EVENT_H

#ifdef __cplusplus
extern "C" {
#endif

/* Tipo, se pode ser público, nome estável e nomes dos campos a, b e c */
#define ADV_EVENTS(X)                                                         \
	X(COMMAND, 1, "command", "verb", "object", "motion")                  \
	X(LOCATION_ENTERED, 0, "location_entered", "loc", "from", "motion")   \
	/* look: adv_place_look(), ou 0 no escuro; mode: enum adv_look_mode */ \
	X(LOCATION_DESCRIBED, 1, "location_described", "look", "mode", "")    \
	X(OBJECT_SEEN, 1, "object_seen", "object", "state", "")               \
	X(TREASURE_FOUND, 1, "treasure_found", "object", "", "")              \
	X(OBJECT_TAKEN, 1, "object_taken", "object", "", "")                  \
	X(OBJECT_DROPPED, 1, "object_dropped", "object", "", "")              \
	/* saiu das mãos para outro lugar: roubo, morte, pagamento... */      \
	X(OBJECT_LOST, 1, "object_lost", "object", "", "")                    \
	/* sumiu da vista, ou surgiu nela, sem passar pelas mãos: a cobra que foge, \
	 * o machado que um anão atira. Só saem quando o jogador vê */          \
	X(OBJECT_VANISHED, 1, "object_vanished", "object", "", "")            \
	X(OBJECT_APPEARED, 1, "object_appeared", "object", "", "")            \
	/* visível só com o objeto à vista */                                 \
	X(OBJECT_STATE, 1, "object_state", "object", "state", "before")       \
	/* toda mudança de lugar, inclusive as três de cima */                \
	X(OBJECT_MOVED, 0, "object_moved", "object", "to", "from")            \
	X(OBJECT_FIXED, 0, "object_fixed", "object", "to", "from")            \
	X(LAMP_LOW, 1, "lamp_low", "", "", "")                                \
	X(LAMP_OUT, 1, "lamp_out", "", "", "")                                \
	X(LAMP_RECHARGED, 1, "lamp_recharged", "", "", "")                    \
	X(DWARF_FIRST, 1, "dwarf_first", "", "", "")                          \
	X(DWARF_NEAR, 1, "dwarf_near", "count", "", "")                       \
	X(DWARF_ATTACK, 1, "dwarf_attack", "knives", "hits", "")              \
	X(DWARF_BLOCKED, 1, "dwarf_blocked", "", "", "")                      \
	X(DWARF_KILLED, 1, "dwarf_killed", "total", "", "")                   \
	X(DWARF_MOVED, 0, "dwarf_moved", "dwarf", "to", "from")               \
	X(PIRATE_NOISE, 1, "pirate_noise", "", "", "")                        \
	X(PIRATE_STOLE, 1, "pirate_stole", "", "", "")                        \
	X(PIRATE_HID_CHEST, 1, "pirate_hid_chest", "", "", "")                \
	X(CAVE_CLOSING, 1, "cave_closing", "", "", "")                        \
	X(CAVE_CLOSED, 1, "cave_closed", "", "", "")                          \
	X(QUESTION_OPENED, 1, "question_opened", "question", "", "")          \
	X(QUESTION_ANSWERED, 1, "question_answered", "question", "yes", "")   \
	X(DEATH, 1, "death", "cause", "", "")                                 \
	X(RESURRECTED, 1, "resurrected", "deaths", "", "")                    \
	X(SCORE_SHOWN, 1, "score_shown", "score", "maximum", "")              \
	X(GAME_LOADED, 1, "game_loaded", "", "", "")                          \
	X(GAME_ENDED, 1, "game_ended", "end", "class", "")                    \
	X(FIX_APPLIED, 0, "fix_applied", "fix", "", "")

enum adv_event_kind {
#define X(id, public, name, a, b, c) ADV_EV_##id,
	ADV_EVENTS(X)
#undef X
	ADV_EVENT_COUNT
};

enum adv_look_mode { ADV_LOOK_LONG, ADV_LOOK_SHORT, ADV_LOOK_DARK };

enum adv_death_cause {
	ADV_DEATH_PIT,    /* caiu andando no escuro              */
	ADV_DEATH_KNIFE,  /* faca de anão                        */
	ADV_DEATH_BRIDGE, /* a ponte cedeu com o urso            */
	ADV_DEATH_WOKEN,  /* acordou os anões no depósito        */
	ADV_DEATH_LOST    /* "local 0", só sem a correção A04    */
};

enum adv_end_class {
	ADV_CLASS_NONE,   /* não acabou: salvou, ou foi erro interno */
	ADV_CLASS_GOOD,
	ADV_CLASS_BAD,
	ADV_CLASS_NEUTRAL /* desistiu */
};

struct adv_event {
	enum adv_event_kind kind;
	int visible;
	int a, b, c;
};

struct adv_event_info {
	int may_be_visible;
	const char *name;
	const char *field[3]; /* "" quando não usa */
};

const struct adv_event_info *adv_event_info(enum adv_event_kind kind);

/*
 * Que lugar o texto mostrado identifica. Locais com o mesmo texto têm o mesmo
 * valor; 141 e 142 são os que só a descrição curta confunde.
 */
#define ADV_LOOK_MAX 142
int adv_place_look(int loc, enum adv_look_mode mode);

enum adv_end_class adv_end_class(int end); /* end: enum adv_end */

#ifdef __cplusplus
}
#endif
#endif
