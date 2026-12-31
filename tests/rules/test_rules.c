/*
 * O perfil "corrigido", os eventos e os instantâneos. O perfil "legado" já foi
 * provado igual ao original em tests/differential, e aqui serve de referência.
 *
 * Uso: test_rules <teste> [sessões] [primeira semente]
 */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "advent/game.h"
#include "advent/text_en.h"
#include "advent/world.h"
#include "scenes.h"

static int failures;

#define CHECK(cond)                                                           \
	do {                                                                  \
		if (!(cond)) {                                                \
			printf("%s:%d: falhou: %s\n", __FILE__, __LINE__, #cond); \
			++failures;                                           \
		}                                                             \
	} while (0)

#define MAX_EVENTS 4096

struct play {
	struct adv_game  g;
	char             text[1 << 16];
	size_t           len;
	struct adv_event ev[MAX_EVENTS];
	int              count;
};

static void put(void *ctx, const char *s, size_t len)
{
	struct play *p = ctx;

	if (len > sizeof(p->text) - 1 - p->len)
		len = sizeof(p->text) - 1 - p->len;
	memcpy(p->text + p->len, s, len);
	p->len += len;
	p->text[p->len] = '\0';
}

static void say(void *ctx, const struct adv_speech *s)
{
	adv_text_render(&adv_text_en, s, put, ctx);
}

/* O jogador enxerga o objeto neste instante? */
static int in_sight(const struct adv_game *g, int obj)
{
	int loc = g->loc ? g->loc : g->newloc; /* durante "look", loc é 0 */
	int lit = loc > 0 && loc <= ADV_MAXLOC && (adv_cond[loc] & 1);

	if (g->place[obj] == -1)
		return 1;
	if (g->prop[LAMP] == 1 && (g->place[LAMP] == -1 || g->place[LAMP] == loc))
		lit = 1;
	return lit && (g->place[obj] == loc || g->fixed[obj] == loc);
}

/* O que o público fica sabendo de um objeto é o que o jogador vê */
static void check_state(const struct play *p, const struct adv_event *e)
{
	const struct adv_event *last = p->count ? &p->ev[p->count - 1] : NULL;
	int found = last && last->kind == ADV_EV_TREASURE_FOUND && last->a == e->a;
	int sight = e->b >= 0 && in_sight(&p->g, e->a);

	CHECK(!e->visible || sight);
	CHECK(e->visible || !sight || p->g.closing || !p->g.clock1); /* em silêncio */
	CHECK(found == (e->visible && e->c < 0 && e->a >= 50 && !p->g.closed));
}

static void event(void *ctx, const struct adv_event *e)
{
	struct play *p = ctx;
	const struct adv_event_info *info = adv_event_info(e->kind);

	/* campo sem nome é zero */
	CHECK((*info->field[0] || !e->a) && (*info->field[1] || !e->b) && (*info->field[2] || !e->c));
	if (e->kind == ADV_EV_OBJECT_STATE)
		check_state(p, e);
	if (e->kind == ADV_EV_OBJECT_DROPPED || e->kind == ADV_EV_OBJECT_LOST)
		CHECK((p->g.place[e->a] == (p->g.loc ? p->g.loc : p->g.newloc)) ==
		      (e->kind == ADV_EV_OBJECT_DROPPED));
	if (e->kind == ADV_EV_SCORE_SHOWN)
		CHECK(e->b == 350 && e->a <= 350);
	if (p->count < MAX_EVENTS)
		p->ev[p->count++] = *e;
}

static struct adv_out listen(struct play *p)
{
	struct adv_out out = { say, event, NULL };

	out.ctx = p;
	return out;
}

static void hush(struct play *p)
{
	p->len = 0;
	p->text[0] = '\0';
	p->count = 0;
}

static void begin(struct play *p, uint32_t fixes, uint32_t seed)
{
	struct adv_out out = listen(p);

	hush(p);
	adv_init(&p->g);
	adv_setup(&p->g, fixes, seed);
	adv_start(&p->g, &out, 0);
}

static void type(struct play *p, const char *line)
{
	struct adv_out out = listen(p);

	hush(p);
	if (p->g.pending == ADV_WAIT_LOAD)
		adv_load_done(&p->g, &out, 0);
	else
		adv_submit(&p->g, &out, line);
}

static int count(const struct play *p, enum adv_event_kind kind)
{
	int i, n = 0;

	for (i = 0; i < p->count; ++i)
		n += p->ev[i].kind == kind;
	return n;
}

static int applied(const struct play *p, enum adv_fix_id id)
{
	int i;

	for (i = 0; i < p->count; ++i)
		if (p->ev[i].kind == ADV_EV_FIX_APPLIED && p->ev[i].a == (int)id)
			return 1;
	return 0;
}

static int said(const struct play *p, const char *what)
{
	return strstr(p->text, what) != NULL;
}

static const char *random_line(void)
{
	static char line[80];
	static const char *const odd[] = {
		"back", "look", "fee", "fie", "foe", "foo", "take plant", "say word",
		"read", "log", "brief", "hours", "blorb", "", "help help", "back"
	};
	const char *first;

	switch (pick(20)) {
	case 0: case 1: case 2: case 3: case 4: case 5:
		first = pick_word(WORD_VERB);
		snprintf(line, sizeof(line), "%s %s", first, pick_word(WORD_OBJECT));
		break;
	case 6:
		return pick_word(WORD_VERB);
	case 7:
		first = pick_word(pick(4));
		snprintf(line, sizeof(line), "%s %s", first, pick_word(pick(4)));
		break;
	case 8: case 9: case 10:
		return odd[pick(16)];
	case 11:
		return "take";
	default:
		return pick_word(WORD_MOTION);
	}
	return line;
}

/* Resposta quando há uma pergunta: quase sempre continua a partida */
static const char *random_input(const struct play *p)
{
	if (p->g.pending != ADV_WAIT_YESNO)
		return random_line();
	if (p->g.question == ADV_Q_QUIT)
		return "n";
	return pick(4) ? "y" : pick(2) ? "n" : "maybe";
}

/*
 * Uma cena sem objetos que nunca ficam no chão. Descrevê-los é erro fatal, também
 * no original, mas não acontece jogando.
 */
static void possible_scene(struct adv_game *g)
{
	int i;

	scene_random(g);
	g->limit = 330;
	for (i = 1; i <= ADV_NAMED; ++i) {
		if (adv_object_states[i] >= 0)
			continue;
		g->holding -= g->place[i] == -1;
		g->place[i] = 0;
		g->fixed[i] = -1;
	}
}

/* ---- iguais até a primeira correção -------------------------------------- */

/*
 * O perfil novo só pode se afastar do antigo depois de avisar. O que as especiarias
 * e a corrente têm de diferente desde o começo (B02) não conta como afastamento.
 */
static int same_state(const struct adv_game *a, const struct adv_game *b)
{
	struct adv_game x = *a, y = *b;

	x.fixes = y.fixes = 0;
	if (b->fixes >> ADV_FIX_B02 & 1)
		x.fixed[SPICES] = x.fixed[CHAIN] = y.fixed[SPICES] = y.fixed[CHAIN] = 0;
	return adv_state_hash(&x) == adv_state_hash(&y);
}

static void run_same(int sessions, int first)
{
	static struct play a, b;
	int hits[ADV_FIX_COUNT] = { 0 };
	int s, n, i;
	long lines = 0;

	for (s = first; s < first + sessions && failures < 3; ++s) {
		/* metade com todas as correções, metade com uma só */
		uint32_t fixes = s % 2 ? ADV_RULES_FIXED : 1u << (s / 2 % ADV_FIX_COUNT);
		int done = 0;

		pick_seed((unsigned)s);
		begin(&a, 0, (uint32_t)s);
		begin(&b, fixes, (uint32_t)s);
		type(&a, "n");
		type(&b, "n");
		if (s % 3) {
			scene_random(&a.g);
			a.g.limit = 330;
			b.g = a.g;
			b.g.fixes = fixes;
		}
		for (n = 0; n < 200 && !done; ++n) {
			const char *line = random_input(&a);

			type(&a, line);
			type(&b, line);
			++lines;
			for (i = 0; i < b.count; ++i) {
				if (b.ev[i].kind != ADV_EV_FIX_APPLIED)
					continue;
				++hits[b.ev[i].a];
				done = 1;
				break;
			}
			CHECK(count(&a, ADV_EV_FIX_APPLIED) == 0);
			if (!done && (!same_state(&a.g, &b.g) || strcmp(a.text, b.text))) {
				printf("sessão %d, linha %d (\"%s\"): mudou sem avisar\n"
				       "--- legado\n%s--- corrigido\n%s", s, n, line,
				       a.text, b.text);
				++failures;
				break;
			}
			done |= a.g.pending == ADV_OVER;
		}
	}
	printf("%d sessões, %ld linhas\n", sessions, lines);
	for (i = 0; i < ADV_FIX_COUNT; ++i) {
		printf(" %s:%d", adv_fix_name((enum adv_fix_id)i), hits[i]);
		/* "-r" não aparece em sessões comuns, e a ostra é rara */
		if (sessions >= 3000 && i != ADV_FIX_B10 && i != ADV_FIX_B05)
			CHECK(hits[i] > 0);
	}
	puts("");
}

/* ---- sem erros internos -------------------------------------------------- */

static int carried(const struct adv_game *g)
{
	int i, n = 0;

	for (i = 1; i < ADV_MAXOBJ; ++i)
		n += g->place[i] == -1 && i != WATER && i != OIL;
	return n;
}

static void run_robust(int sessions, int first)
{
	static struct play p;
	int s, n, ends[ADV_END_ERROR + 1] = { 0 };

	for (s = first; s < first + sessions && failures < 3; ++s) {
		int real = s % 3 == 0; /* partida de verdade, sem cena montada */

		pick_seed((unsigned)s);
		begin(&p, ADV_RULES_FIXED, (uint32_t)s);
		type(&p, "y");
		if (!real)
			possible_scene(&p.g);
		for (n = 0; n < 300 && p.g.pending != ADV_OVER; ++n) {
			const char *line = random_input(&p);

			type(&p, line);
			if (p.g.end == ADV_END_ERROR) {
				printf("sessão %d, \"%s\": erro fatal %d no local %d\n",
				       s, line, (int)p.g.error, (int)p.g.loc);
				++failures;
			}
			if (p.g.pending == ADV_WAIT_COMMAND)
				CHECK(p.g.loc >= 1);
			if (real && p.g.holding != carried(&p.g)) {
				printf("sessão %d, \"%s\": holding %d, carrega %d\n", s,
				       line, (int)p.g.holding, carried(&p.g));
				++failures;
				break;
			}
		}
		++ends[p.g.end];
	}
	printf("%d sessões; fins:", sessions);
	for (n = 0; n <= ADV_END_ERROR; ++n)
		printf(" %d", ends[n]);
	puts("");
}

/* ---- eventos ------------------------------------------------------------- */

/* O que alguém saberia só pelos eventos */
struct replica {
	int32_t place[ADV_MAXOBJ], fixed[ADV_MAXOBJ], prop[ADV_MAXOBJ];
	int     held[ADV_MAXOBJ]; /* só pelos eventos visíveis */
	int     view[ADV_MAXOBJ]; /* no local; só pelos eventos visíveis */
	int     loc;
	int32_t dloc[ADV_DWARVES];
};

static void replica_start(struct replica *r, const struct adv_game *g)
{
	int i;

	memcpy(r->place, g->place, sizeof(r->place));
	memcpy(r->fixed, g->fixed, sizeof(r->fixed));
	memcpy(r->prop, g->prop, sizeof(r->prop));
	for (i = 0; i < ADV_MAXOBJ; ++i)
		r->held[i] = g->place[i] == -1;
	memset(r->view, 0, sizeof(r->view));
	r->loc = g->loc;
	memcpy(r->dloc, g->dloc, sizeof(r->dloc));
}

static void replica_event(struct replica *r, const struct adv_event *e)
{
	switch (e->kind) {
	case ADV_EV_OBJECT_MOVED:
		CHECK(r->place[e->a] == e->c);
		r->place[e->a] = e->b;
		break;
	case ADV_EV_OBJECT_FIXED:
		CHECK(r->fixed[e->a] == e->c);
		r->fixed[e->a] = e->b;
		break;
	case ADV_EV_OBJECT_STATE:
		CHECK(r->prop[e->a] == e->c);
		r->prop[e->a] = e->b;
		break;
	case ADV_EV_OBJECT_TAKEN:
		CHECK(e->visible && !r->held[e->a]);
		r->held[e->a] = 1;
		r->view[e->a] = 0;
		break;
	case ADV_EV_OBJECT_DROPPED:
	case ADV_EV_OBJECT_LOST:
		CHECK(e->visible && r->held[e->a]);
		r->held[e->a] = 0;
		r->view[e->a] = e->kind == ADV_EV_OBJECT_DROPPED;
		break;
	case ADV_EV_DEATH:
	case ADV_EV_LOCATION_DESCRIBED:
		memset(r->view, 0, sizeof(r->view));
			break;
	case ADV_EV_OBJECT_VANISHED:
		CHECK(e->visible);
		r->view[e->a] = 0;
		break;
	case ADV_EV_OBJECT_APPEARED:
	case ADV_EV_OBJECT_SEEN:
		CHECK(e->visible);
		r->view[e->a] = 1;
		break;
	case ADV_EV_DWARF_MOVED:
		CHECK(!e->visible && r->dloc[e->a] == e->c);
		r->dloc[e->a] = e->b;
		break;
	case ADV_EV_LOCATION_ENTERED:
		r->loc = e->a;
		break;
	default:
		break;
	}
}

static void run_events(int sessions, int first)
{
	static struct play p;
	struct replica r;
	int seen[ADV_EVENT_COUNT] = { 0 };
	int s, n, i;

	for (s = first; s < first + sessions && failures < 5; ++s) {
		pick_seed((unsigned)s);
		begin(&p, s % 2 ? ADV_RULES_FIXED : ADV_RULES_LEGACY, (uint32_t)s);
		CHECK(count(&p, ADV_EV_QUESTION_OPENED) == 1);
		type(&p, "n");
		CHECK(count(&p, ADV_EV_QUESTION_ANSWERED) == 1);
		CHECK(count(&p, ADV_EV_LOCATION_ENTERED) == 1);
		if (s % 4)
			possible_scene(&p.g);
		replica_start(&r, &p.g);
		for (n = 0; n < 200 && p.g.pending != ADV_OVER; ++n) {
			int before = p.g.pending, deaths = p.g.numdie;
			int failed = failures;

			type(&p, random_input(&p));
			CHECK(p.count < MAX_EVENTS);
			for (i = 0; i < p.count; ++i) {
				const struct adv_event_info *info =
					adv_event_info(p.ev[i].kind);

				++seen[p.ev[i].kind];
				CHECK(!p.ev[i].visible || info->may_be_visible);
				replica_event(&r, &p.ev[i]);
			}
			/* com a caverna fechando, coisas somem sem o texto contar */
			for (i = 1; i < ADV_MAXOBJ && !p.g.closing; ++i)
				CHECK(!r.view[i] || !p.g.loc ||
				      p.g.place[i] == p.g.loc || p.g.fixed[i] == p.g.loc);
			for (i = 1; i < ADV_MAXOBJ; ++i)
				CHECK(r.place[i] == p.g.place[i] &&
				      r.fixed[i] == p.g.fixed[i] &&
				      r.prop[i] == p.g.prop[i] &&
				      r.held[i] == (p.g.place[i] == -1));
			CHECK(memcmp(r.dloc, p.g.dloc, sizeof(r.dloc)) == 0);
			if (p.g.loc)
				CHECK(r.loc == p.g.loc);
			CHECK((p.g.pending == ADV_OVER) == count(&p, ADV_EV_GAME_ENDED));
			if (p.g.pending == ADV_WAIT_YESNO && before != ADV_WAIT_YESNO)
				CHECK(count(&p, ADV_EV_QUESTION_OPENED) == 1);
			if (p.g.numdie > deaths && p.g.pending != ADV_OVER)
				CHECK(count(&p, ADV_EV_RESURRECTED) == 1);
			if (failures != failed) {
				printf("sessão %d, linha %d: %s", s, n, p.text);
				break;
			}
		}
	}
	for (i = 0; i < ADV_EVENT_COUNT; ++i) {
		printf(" %s:%d", adv_event_info((enum adv_event_kind)i)->name, seen[i]);
		if (sessions >= 2000 && i != ADV_EV_GAME_LOADED &&
		    i != ADV_EV_PIRATE_HID_CHEST && i != ADV_EV_DWARF_KILLED)
			CHECK(seen[i] > 0);
	}
	puts("");
}

/* O pirata mostra o baú quando só falta ele: raro demais para o sorteio */
static void run_chest(void)
{
	static struct play p;

	begin(&p, ADV_RULES_FIXED, 1);
	type(&p, "n");
	scene_fixed(&p.g, SCENE_LAMP, 19);
	p.g.tally = 1;
	p.g.dflag = 2;
	p.g.dloc[6] = p.g.odloc[6] = 19;
	p.g.dseen[6] = 1;
	type(&p, "e");
	CHECK(count(&p, ADV_EV_PIRATE_HID_CHEST) == 1 && p.g.place[CHEST] == 114);
}

/* O machado também acerta pouco: sorteia até acertar */
static void run_axe(void)
{
	static struct play p;
	int seed, killed = 0;

	for (seed = 1; seed < 100 && !killed; ++seed) {
		begin(&p, ADV_RULES_FIXED, (uint32_t)seed);
		type(&p, "n");
		scene_fixed(&p.g, SCENE_LAMP, 19);
		p.g.holding += p.g.place[AXE] != -1;
		p.g.place[AXE] = -1;
		p.g.dflag = 2;
		p.g.dloc[1] = p.g.odloc[1] = 19;
		p.g.dseen[1] = 1;
		type(&p, "throw axe");
		killed = count(&p, ADV_EV_DWARF_KILLED);
		CHECK(killed == p.g.dkill);
	}
	CHECK(killed == 1);
}

/* No legado, "look" ao lado de um anão deixa o jogador no local 0 (A04) */
static void run_nowhere(void)
{
	static struct play p;

	begin(&p, ADV_RULES_LEGACY, 1);
	type(&p, "n");
	scene_fixed(&p.g, SCENE_LAMP, 121);
	p.g.dflag = 2;
	p.g.dloc[1] = p.g.odloc[1] = 121;
	p.g.dseen[1] = 1;
	p.g.knfloc = -1;
	type(&p, "look");
	CHECK(p.g.loc == 0 && count(&p, ADV_EV_LOCATION_ENTERED) == 0);
	p.g.place[DRAGON] = 0;
	p.g.fixed[DRAGON] = 0;
	p.g.pending = ADV_WAIT_YESNO;
	p.g.question = ADV_Q_DRAGON;
	p.g.resume = ADV_NEXT_TURN;
	type(&p, "y");
	CHECK(p.g.loc == 120 && count(&p, ADV_EV_LOCATION_ENTERED) == 1);
}

/* Sem quem ouça os eventos, a partida é a mesma. */
static void run_silent(void)
{
	static struct play a, b;
	int n;

	pick_seed(5);
	begin(&a, ADV_RULES_FIXED, 5);
	begin(&b, ADV_RULES_FIXED, 5);
	for (n = 0; n < 2000 && a.g.pending != ADV_OVER; ++n) {
		struct adv_out quiet = { say, NULL, &b };
		const char *line = random_input(&a);

		hush(&b);
		if (b.g.pending == ADV_WAIT_LOAD)
			adv_load_done(&b.g, &quiet, 0);
		else
			adv_submit(&b.g, &quiet, line);
		type(&a, line);
		CHECK(strcmp(a.text, b.text) == 0);
		CHECK(adv_state_hash(&a.g) == adv_state_hash(&b.g));
	}
}

/* ---- identidade dos lugares ---------------------------------------------- */

/* Iguais, a não ser pelo ponto final, ou pelo erro de digitação no local 59 */
static int same_text(const char *a, const char *b)
{
	const char *slip = strstr(b, "paralled");

	if (slip && strncmp(a, b, (size_t)(slip - b)) == 0 &&
	    strcmp(a + (slip - b) + 8, slip + 8) == 0)
		return 1;
	if (strstr(a, "paralled") && !slip)
		return same_text(b, a);
	size_t n = strcspn(a, ".\n"), m = strcspn(b, ".\n");

	if (strcmp(a, b) == 0)
		return 1;
	return n == m && strncmp(a, b, n) == 0 && strspn(a + n, ".\n") == strlen(a + n) &&
	       strspn(b + m, ".\n") == strlen(b + m);
}

static void run_looks(void)
{
	int i, j, x, y;

	/* todo par de descrições, longas e curtas */
	for (i = 1; i <= ADV_MAXLOC; ++i)
	for (j = 1; j <= ADV_MAXLOC; ++j)
	for (x = 0; x < 2; ++x)
	for (y = 0; y < 2; ++y) {
		const char *a = (x ? adv_text_en.place_short : adv_text_en.place_long)[i];
		const char *b = (y ? adv_text_en.place_short : adv_text_en.place_long)[j];
		int la = adv_place_look(i, (enum adv_look_mode)x);
		int lb = adv_place_look(j, (enum adv_look_mode)y);

		CHECK(la >= 1 && la <= ADV_LOOK_MAX);
		if (same_text(a, b) != (la == lb) && !(i == j && x != y)) {
			printf("%d e %d: textos e identidades não combinam\n", i, j);
			++failures;
		}
	}
	CHECK(adv_place_look(42, ADV_LOOK_DARK) == 0);
}

/* ---- instantâneos -------------------------------------------------------- */

static void run_snapshots(int sessions)
{
	static struct play p, q;
	static unsigned char good[ADV_SNAPSHOT_SIZE], bad[ADV_SNAPSHOT_SIZE + 1];
	int s, n, pending[ADV_OVER + 1] = { 0 }, refused = 0;

	for (s = 1; s <= sessions && failures < 5; ++s) {
		struct adv_out out = listen(&q);

		pick_seed((unsigned)s);
		begin(&p, s % 2 ? ADV_RULES_FIXED : 0, (uint32_t)s);
		for (n = pick(80); n > 0 && p.g.pending != ADV_OVER; --n)
			type(&p, random_input(&p));
		if (pick(8) == 0 && p.g.pending == ADV_WAIT_COMMAND)
			type(&p, pick(2) ? "help help" : "load");
		++pending[p.g.pending];

		adv_snapshot(&p.g, good);
		memset(&q.g, 0x55, sizeof(q.g));
		CHECK(adv_restore(&q.g, good, sizeof(good)) == ADV_RESTORE_OK);
		CHECK(adv_state_hash(&q.g) == adv_state_hash(&p.g));
		for (n = 0; n < 40; ++n) {
			const char *line = random_input(&p);

			type(&p, line);
			type(&q, line);
			CHECK(strcmp(p.text, q.text) == 0);
			CHECK(adv_state_hash(&q.g) == adv_state_hash(&p.g));
		}

		/* um bit trocado em qualquer lugar é percebido */
		for (n = 0; n < 20; ++n) {
			struct adv_game before = q.g;
			int at = pick(ADV_SNAPSHOT_SIZE);

			memcpy(bad, good, sizeof(good));
			bad[at] ^= (unsigned char)(1 << pick(8));
			CHECK(adv_restore(&q.g, bad, sizeof(good)) != ADV_RESTORE_OK);
			CHECK(memcmp(&before, &q.g, sizeof(before)) == 0);
			++refused;
		}
		CHECK(adv_restore(&q.g, good, sizeof(good) - 1) == ADV_RESTORE_DAMAGED);
		CHECK(adv_restore(&q.g, bad, sizeof(good) + 1) != ADV_RESTORE_OK);
		CHECK(adv_restore(&q.g, good, 4) == ADV_RESTORE_UNKNOWN);
		memcpy(bad, good, sizeof(good));
		bad[8] = 2; /* versão */
		CHECK(adv_restore(&q.g, bad, sizeof(good)) == ADV_RESTORE_NEWER);
		(void)out;
	}
	printf("%d instantâneos, %d adulterados; pedidos:", sessions, refused);
	for (n = 0; n <= ADV_OVER; ++n)
		printf(" %d", pending[n]);
	puts("");
	CHECK(pending[ADV_WAIT_YESNO] && pending[ADV_WAIT_MORE] && pending[ADV_WAIT_LOAD] &&
	      pending[ADV_OVER]);
}

/* O maior e o menor valor de cada campo, e o seguinte, que é recusado */
static void run_limits(void)
{
	static struct play p;
	static struct adv_game g, back;
	const struct {
		int32_t *field;
		int32_t  good, bad;
	} t[] = {
		{ &g.loc, 140, 141 }, { &g.loc, 1, 0 }, { &g.loc, 1, 16 },
		{ &g.newloc, 140, 141 }, { &g.newloc, 0, -1 },
		{ &g.oldloc, 140, 141 }, { &g.oldloc2, 140, 141 },
		{ &g.chloc, 1, 0 }, { &g.chloc2, 140, 141 }, { &g.daltloc, 1, 0 },
		{ &g.numdie, 2, 3 }, { &g.numdie, 0, -1 },
		{ &g.prop[BOTTLE], 2, 3 }, { &g.prop[BOTTLE], -3, -4 },
		{ &g.place[KEYS], -1, -2 }, { &g.fixed[99], 140, 141 },
		{ &g.dloc[0], 140, 141 }, { &g.odloc[6], 0, -1 },
		{ &g.travel[0].dest, 1000, 1001 }, { &g.travel[0].dest, -1, -2 },
		{ &g.travel[0].verb, 1000, 1001 }, { &g.travel[0].verb, 0, -1 },
		{ &g.travel[0].cond, 799, 800 }, { &g.travel[0].cond, 0, -1 },
		{ &g.travel[ADV_MAXTRAV - 1].dest, 0, 1 },
		{ &g.rng.pos, 30, 31 }, { &g.rng.pos, 0, -1 },
		{ &g.pending, ADV_WAIT_MORE, ADV_OVER + 1 },
		{ &g.pending, ADV_WAIT_COMMAND, ADV_OVER },
		{ &g.pending, ADV_WAIT_COMMAND, ADV_WAIT_YESNO },
		{ &g.question, ADV_Q_NONE, ADV_Q_QUIT },
		{ &g.resume, ADV_FIRST_TURN, ADV_FIRST_TURN + 1 },
		{ &g.listed, 10000, 10001 }, { &g.listed, 0, -1 },
		{ &g.end, ADV_RUNNING, ADV_END_ERROR },
		{ &g.clock1, 1000000000, 1000000001 }
	};
	unsigned char data[ADV_SNAPSHOT_SIZE];
	size_t i;

	begin(&p, ADV_RULES_FIXED, 9);
	type(&p, "n");
	for (i = 0; i < sizeof(t) / sizeof(*t); ++i) {
		g = p.g;
		*t[i].field = t[i].good;
		adv_snapshot(&g, data);
		if (adv_restore(&back, data, sizeof(data)) != ADV_RESTORE_OK) {
			printf("limite %d: recusou o valor bom\n", (int)i);
			++failures;
		}
		g = p.g;
		*t[i].field = t[i].bad;
		adv_snapshot(&g, data);
		if (adv_restore(&back, data, sizeof(data)) != ADV_RESTORE_DAMAGED) {
			printf("limite %d: aceitou o valor ruim\n", (int)i);
			++failures;
		}
	}
	/* correção que esta versão não conhece */
	g = p.g;
	g.fixes = ADV_RULES_FIXED + 1;
	adv_snapshot(&g, data);
	CHECK(adv_restore(&back, data, sizeof(data)) == ADV_RESTORE_NEWER);
}

/* Soma refeita à mão, campos absurdos: recusa, ou dá para jogar */
static void run_forged(int cases)
{
	static const int32_t odd[] = { 0, 1, 2, -1, -2, 41, 139, 140, 141, 300, 5000,
				       2147483647, -2147483647 - 1, 1000000000 };
	static struct play p, q;
	unsigned char data[ADV_SNAPSHOT_SIZE];
	int i, n, taken = 0;

	pick_seed(9);
	begin(&p, ADV_RULES_FIXED, 9);
	for (n = 0; n < 30; ++n)
		type(&p, random_input(&p));
	for (i = 0; i < cases; ++i) {
		int32_t *field = (int32_t *)&p.g;
		int at = pick(offsetof(struct adv_game, fixes) / 4);
		int32_t old = field[at];

		field[at] = odd[pick(14)];
		/* as palavras são texto: precisam terminar */
		p.g.word1[ADV_WORDSIZE - 1] = p.g.word2[ADV_WORDSIZE - 1] = '\0';
		adv_snapshot(&p.g, data);
		field[at] = old;
		if (adv_restore(&q.g, data, sizeof(data)) != ADV_RESTORE_OK)
			continue;
		++taken;
		for (n = 0; n < 30; ++n)
			type(&q, random_input(&q));
	}
	printf("%d forjados, %d aceitos\n", cases, taken);
	CHECK(taken > cases / 10 && taken < cases);
}

/* Salvar e continuar guarda o sorteio e as regras (A07) */
static void run_saves(void)
{
	static struct play p, q;
	unsigned char data[ADV_SNAPSHOT_SIZE], old[ADV_LEGACY_SAVE_SIZE];
	struct adv_out out = listen(&q);
	struct adv_game before;
	int i;

	begin(&p, ADV_RULES_FIXED & ~(1u << ADV_FIX_A03), 77);
	type(&p, "n");
	type(&p, "in");
	type(&p, "get lamp");
	adv_snapshot(&p.g, data);
	adv_init(&q.g);
	adv_start(&q.g, &out, 1);
	before = q.g;
	/* um instantâneo do meio da partida não é uma partida salva */
	CHECK(adv_import(&q.g, data, sizeof(data)) == ADV_RESTORE_DAMAGED);
	CHECK(memcmp(&before, &q.g, sizeof(before)) == 0);

	type(&p, "suspend");
	CHECK(p.g.end == ADV_END_SAVED);
	adv_snapshot(&p.g, data);
	CHECK(adv_import(&q.g, data, sizeof(data)) == ADV_RESTORE_OK);
	CHECK(q.g.pending == ADV_WAIT_LOAD && q.g.fixes == p.g.fixes && q.g.seed == 77);
	CHECK(memcmp(&q.g.rng, &p.g.rng, sizeof(q.g.rng)) == 0);
	hush(&q);
	adv_load_done(&q.g, &out, 1);
	CHECK(count(&q, ADV_EV_GAME_LOADED) == 1);
	CHECK(q.g.pending == ADV_WAIT_COMMAND && q.g.place[LAMP] == -1);

	/* partida antiga no perfil novo: conserta o que o original trocou (B02) */
	begin(&p, ADV_RULES_LEGACY, 511);
	type(&p, "n");
	type(&p, "suspend");
	adv_export_legacy(&p.g, old);
	adv_init(&q.g);
	adv_setup(&q.g, ADV_RULES_FIXED, 3);
	adv_start(&q.g, &out, 1);
	CHECK(adv_import(&q.g, old, sizeof(old)) == ADV_RESTORE_OK);
	CHECK(q.g.fixes == ADV_RULES_FIXED);
	CHECK(q.g.fixed[SPICES] == 0 && q.g.fixed[CHAIN] == -1);
	CHECK(adv_import(&q.g, old, 0) == ADV_RESTORE_UNKNOWN);
	/* a corrente só fica presa enquanto está na parede */
	for (i = 0; i < 3; ++i) {
		p.g.place[CHAIN] = i == 2 ? -1 : 130;
		p.g.prop[CHAIN] = i ? 1 : 0;
		adv_export_legacy(&p.g, old);
		q.g.fixes = ADV_RULES_FIXED;
		CHECK(adv_import(&q.g, old, sizeof(old)) == ADV_RESTORE_OK);
		CHECK(q.g.fixed[CHAIN] == (i == 1 ? -1 : 0));
	}
}

/* ---- nomes das regras ---------------------------------------------------- */

static void run_rules(void)
{
	static const char *const wrong[] = {
		"", "legad", "legadoo", "corrigido,", "corrigido,A03", "corrigido,-A0",
		"corrigido,-A033", "corrigido,-B11", "legado,+A03x", "legado,+"
	};
	uint32_t f = 7, back;
	char s[ADV_RULES_TEXT];
	size_t i;

	CHECK(adv_rules_parse("corrigido", &f) && f == ADV_RULES_FIXED);
	CHECK(adv_rules_parse("legado", &f) && f == 0);
	CHECK(adv_rules_parse("legado,+A03,+P02", &f) &&
	      f == (1u << ADV_FIX_A03 | 1u << ADV_FIX_P02));
	CHECK(adv_rules_parse("corrigido,-B04", &f) &&
	      f == (ADV_RULES_FIXED & ~(1u << ADV_FIX_B04)));
	for (i = 0; i < sizeof(wrong) / sizeof(*wrong); ++i) {
		f = 7;
		CHECK(!adv_rules_parse(wrong[i], &f) && f == 7);
	}
	for (f = 0; f <= ADV_RULES_FIXED; ++f) {
		adv_rules_format(f, s);
		if (strlen(s) >= sizeof(s) || !adv_rules_parse(s, &back) || back != f) {
			CHECK(!"ida e volta");
			break;
		}
	}
}

/* ---- cada correção ------------------------------------------------------- */

static struct play x;

/* Só com a correção pedida, e o jogador num local, com a lâmpada acesa */
static void only(enum adv_fix_id id, int loc)
{
	begin(&x, 1u << id, 511);
	type(&x, "n");
	pick_seed(1);
	scene_fixed(&x.g, SCENE_LAMP, loc);
	x.g.oldloc = x.g.oldloc2 = loc;
}

static void hold(int obj)
{
	if (x.g.place[obj] != -1)
		++x.g.holding;
	x.g.place[obj] = -1;
	if (x.g.prop[obj] < 0)
		x.g.prop[obj] = 0;
}

static void fix_a01(void)
{
	only(ADV_FIX_A01, 140);
	type(&x, "n");
	CHECK(applied(&x, ADV_FIX_A01));
	CHECK(x.g.pending == ADV_WAIT_COMMAND && x.g.loc != 140);
}

/*
 * Depois de cada passagem direta, "back" volta sempre que existe uma saída certa. Só
 * vai a outro lugar onde a própria saída é sorteada, ou onde o dragão, vivo nesta
 * cena, não deixaria ter vindo.
 */
static void fix_a03(void)
{
	int from, k, home = 0, stay = 0, astray = 0;

	for (from = 1; from <= ADV_MAXLOC; ++from) {
		if (adv_cond[from] == 2)
			continue;
		for (k = 0; adv_map[from][k].dest != -1; ++k) {
			int to = adv_map[from][k].dest, j, open = 0, loc;

			if (to > 300 || to == from || adv_cond[to] == 2)
				continue;
			for (j = 0; adv_map[to][j].dest != -1; ++j) {
				int d = adv_map[to][j].dest;

				int verb = adv_map[to][j].verb, before = 0;

				/* outra saída com a mesma palavra vem antes? */
				while (adv_map[to][before].verb != verb)
					++before;
				open |= (d == from || (d <= ADV_MAXLOC && adv_cond[d] == 2 &&
						       adv_map[d][0].dest == from)) &&
					!adv_map[to][j].cond && before == j;
			}
			only(ADV_FIX_A03, to);
			x.g.oldloc = from;
			x.g.fixes |= 1u << ADV_FIX_A01;
			x.g.dflag = 0;
			type(&x, "back");
			loc = x.g.loc;
			CHECK(applied(&x, ADV_FIX_A03) && x.g.end == ADV_RUNNING);
			if (loc == from) {
				++home;
			} else {
				stay += loc == to;
				astray += loc != to;
				if (open)
					printf("de %d para %d: parou em %d\n", from, to, loc);
				CHECK(!open);
			}
		}
	}
	printf("A03: %d voltaram, %d sem caminho, %d em saída sorteada\n", home,
	       stay, astray);
	CHECK(home == 541 && stay == 80 && astray == 5);

	/* sem caminho, avisa e fica */
	only(ADV_FIX_A03, 15);
	x.g.oldloc = 1;
	type(&x, "back");
	CHECK(x.g.loc == 15 && said(&x, adv_text_en.message[140]));

	/* de onde não saiu */
	only(ADV_FIX_A03, 15);
	x.g.oldloc = 15;
	type(&x, "back");
	CHECK(x.g.loc == 15 && said(&x, adv_text_en.message[91]));
}

static void fix_a04(void)
{
	only(ADV_FIX_A04, 19);
	x.g.dflag = 2;
	x.g.dloc[1] = x.g.odloc[1] = 19;
	x.g.dseen[1] = 1;
	x.g.knfloc = -1;
	type(&x, "look");
	CHECK(applied(&x, ADV_FIX_A04));
	CHECK(x.g.loc == 19 && said(&x, adv_text_en.place_long[19]));
	CHECK(!said(&x, adv_text_en.message[2]));
}

static void fix_a05(void)
{
	only(ADV_FIX_A05, 19);
	type(&x, "log lamp");
	CHECK(applied(&x, ADV_FIX_A05) && x.g.pending == ADV_WAIT_COMMAND);
	CHECK(said(&x, adv_text_en.message[13]));
}

static void fix_b01(void)
{
	static const char *const words[] = { "fee", "fie", "foe", "foo" };
	int i, order;

	/* na sala do gigante, os ovos voltam para o lugar */
	for (order = 0; order < 2; ++order) {
		only(ADV_FIX_B01, 92);
		x.g.place[EGGS] = 0;
		x.g.prop[EGGS] = 0;
		x.g.place[TROLL] = 0;
		for (i = 0; i < 4; ++i)
			type(&x, words[order && i > 1 ? 5 - i : i]);
		CHECK(x.g.place[EGGS] == (order ? 0 : 92));
		/* o troll quer outro pagamento */
		CHECK(x.g.prop[TROLL] == !order);
	}
	only(ADV_FIX_B01, 92);
	type(&x, "fee");
	CHECK(applied(&x, ADV_FIX_B01) && x.count && x.text[0] == '\0');
	type(&x, "fum");
	CHECK(said(&x, adv_text_en.message[151]));
}

static void fix_b02(void)
{
	only(ADV_FIX_B02, 127);
	x.g.place[SPICES] = 127;
	type(&x, "get spices");
	CHECK(applied(&x, ADV_FIX_B02) && x.g.place[SPICES] == -1);

	/* e o pirata as leva do chão, junto com o que está na mão */
	only(ADV_FIX_B02, 19);
	hold(NUGGET);
	x.g.place[SPICES] = 19;
	x.g.dflag = 2;
	x.g.dloc[6] = x.g.odloc[6] = 19;
	type(&x, "look");
	CHECK(applied(&x, ADV_FIX_B02) && x.g.place[SPICES] == 114);

	only(ADV_FIX_B02, 130);
	x.g.prop[CHAIN] = 1;
	type(&x, "get chain"); /* o urso não deixa */
	CHECK(x.g.place[CHAIN] == 130);
	hold(KEYS);
	hold(FOOD);
	type(&x, "feed bear");
	type(&x, "get chain"); /* presa */
	CHECK(x.g.place[CHAIN] == 130 && said(&x, adv_text_en.message[170]));
	type(&x, "unlock chain");
	type(&x, "get chain");
	CHECK(x.g.place[CHAIN] == -1);
}

static void fix_b03(void)
{
	/* no poço, junto da planta */
	only(ADV_FIX_B03, 25);
	type(&x, "get plant");
	CHECK(applied(&x, ADV_FIX_B03) && said(&x, adv_text_en.message[115]));
	/* de cima, só se ela aparece */
	only(ADV_FIX_B03, 23);
	type(&x, "get plant");
	CHECK(said(&x, "I see no plant here"));
	x.g.prop[PLANT] = 2;
	x.g.prop[PLANT2] = 1;
	type(&x, "get plant");
	CHECK(said(&x, adv_text_en.message[25]));
}

static void fix_b04(void)
{
	only(ADV_FIX_B04, 19);
	type(&x, "say hello");
	CHECK(applied(&x, ADV_FIX_B04) && said(&x, "hello") && !said(&x, "I see no"));
	type(&x, "say");
	CHECK(said(&x, "say what?"));
}

static void fix_b05(void)
{
	only(ADV_FIX_B05, 103);
	hold(TRIDENT);
	type(&x, "open clam");
	CHECK(x.g.place[PEARL] == 105 && x.g.place[OYSTER] == 103);
	type(&x, "open oyster"); /* a pérola já está lá: nada a corrigir */
	CHECK(!applied(&x, ADV_FIX_B05) && x.g.place[PEARL] == 105);
	x.g.place[PEARL] = 3;
	x.g.prop[PEARL] = 0;
	type(&x, "open oyster");
	CHECK(applied(&x, ADV_FIX_B05) && x.g.place[PEARL] == 3);
}

static void to_repository(enum adv_fix_id id)
{
	only(id, 19);
	x.g.closing = 1;
	x.g.tally = 0;
	x.g.clock1 = -1;
	x.g.clock2 = 1;
}

static void fix_b06(void)
{
	to_repository(ADV_FIX_B06);
	type(&x, "look");
	CHECK(applied(&x, ADV_FIX_B06) && x.g.closed && x.g.loc == 115);
	CHECK(said(&x, adv_text_en.place_long[115]));
}

static void fix_b07(void)
{
	to_repository(ADV_FIX_B07);
	hold(BOTTLE);
	x.g.prop[BOTTLE] = 0;
	x.g.place[WATER] = -1;
	type(&x, "look");
	CHECK(applied(&x, ADV_FIX_B07) && x.g.holding == 0 && x.g.place[WATER] == 0);
}

static void fix_b08(void)
{
	int loc, on;

	/* a salvo nos becos 54, 56 e 58; no original, nos vizinhos */
	for (loc = 53; loc <= 58; ++loc) {
		for (on = 0; on < 2; ++on) {
			only(ADV_FIX_B08, loc);
			x.g.fixes = (uint32_t)on << ADV_FIX_B08;
			x.g.dflag = 2;
			x.g.dloc[6] = x.g.odloc[6] = loc;
			hold(NUGGET);
			type(&x, "look");
			CHECK(applied(&x, ADV_FIX_B08) == on);
			CHECK((x.g.place[NUGGET] == -1) == (loc % 2 != on));
			CHECK(count(&x, ADV_EV_PIRATE_STOLE) == (loc % 2 == on));
		}
	}

	/* e, andando sozinho, também não entra neles */
	for (on = 0; on < 2; ++on) {
		int inside = 0, beside = 0, n;

		only(ADV_FIX_B08, 3);
		x.g.fixes = (uint32_t)on << ADV_FIX_B08;
		x.g.dflag = 2;
		x.g.limit = 100000;
		x.g.dloc[6] = x.g.odloc[6] = 52;
		for (n = 0; n < 20000; ++n) {
			if (n % 100 == 0) /* de volta para perto */
				x.g.dloc[6] = x.g.odloc[6] = 52;
			type(&x, "inventory");
			loc = x.g.dloc[6];
			if (loc >= 53 && loc <= 58)
				++*(loc % 2 ? &beside : &inside);
		}
		CHECK(x.g.pending == ADV_WAIT_COMMAND);
		CHECK((on ? inside : beside) == 0 && (on ? beside : inside) > 0);
	}
}

static void fix_b10(void)
{
	struct adv_out out = listen(&x);

	hush(&x);
	adv_init(&x.g);
	adv_setup(&x.g, 1u << ADV_FIX_B10, 511);
	adv_start(&x.g, &out, 1);
	adv_load_done(&x.g, &out, 0);
	CHECK(applied(&x, ADV_FIX_B10) && x.g.question == ADV_Q_INSTRUCTIONS);
	type(&x, "n");
	CHECK(x.g.limit == 330 && x.g.pending == ADV_WAIT_COMMAND);
}

static void fix_b12(void)
{
	only(ADV_FIX_B12, 25);
	x.g.prop[PLANT] = 2;
	type(&x, "climb");
	CHECK(applied(&x, ADV_FIX_B12) && !said(&x, ">$<") && x.g.loc == 23);
	only(ADV_FIX_B12, 115);
	x.g.closed = x.g.closing = 1;
	x.g.place[MIRROR] = 115;
	type(&x, "break mirror");
	CHECK(said(&x, adv_text_en.message[136]) && x.g.end == ADV_END_DWARVES);
}

static void fix_p02(void)
{
	begin(&x, 1u << ADV_FIX_P02, 511);
	type(&x, "quit");
	CHECK(applied(&x, ADV_FIX_P02) && x.g.question == ADV_Q_INSTRUCTIONS);
	type(&x, "");
	CHECK(x.g.pending == ADV_WAIT_YESNO);
	type(&x, " No");
	CHECK(x.g.limit == 330 && x.g.pending == ADV_WAIT_COMMAND);
	type(&x, "quit");
	type(&x, "nonsense");
	CHECK(x.g.question == ADV_Q_QUIT);
	type(&x, "YES");
	CHECK(x.g.end == ADV_END_QUIT);
}

static void fix_d02(void)
{
	only(ADV_FIX_D02, 101);
	type(&x, "read");
	CHECK(applied(&x, ADV_FIX_D02) && said(&x, adv_text_en.message[196]));
	hold(MAGAZINE);
	type(&x, "read"); /* duas coisas para ler */
	CHECK(said(&x, "read what?"));
	type(&x, "brief");
	CHECK(said(&x, adv_text_en.message[156]));
	type(&x, "hours");
	CHECK(said(&x, "open all day"));
	type(&x, "log");
	CHECK(said(&x, adv_text_en.message[13]));
	type(&x, "load lamp");
	CHECK(said(&x, adv_text_en.message[13]) && x.g.pending == ADV_WAIT_COMMAND);
}

static void fix_b15(void)
{
	only(ADV_FIX_B15, 4);
	type(&x, "downstream");
	CHECK(applied(&x, ADV_FIX_B15) && x.g.loc == 7);
	type(&x, "upstream");
	CHECK(!applied(&x, ADV_FIX_B15) && x.g.loc == 4);
	only(ADV_FIX_B12, 4); /* sem a correção */
	type(&x, "downstream");
	CHECK(x.g.loc == 1);
}

static void run_fixes(void)
{
	static void (*const each[])(void) = {
		fix_a01, fix_a03, fix_a04, fix_a05, fix_b01, fix_b02, fix_b03, fix_b04,
		fix_b05, fix_b06, fix_b07, fix_b08, fix_b10, fix_b12, fix_p02, fix_d02,
		fix_b15
	};
	int i;

	CHECK(sizeof(each) / sizeof(*each) == ADV_FIX_COUNT);
	for (i = 0; i < ADV_FIX_COUNT; ++i) {
		int before = failures;

		each[i]();
		if (failures != before)
			printf("^ %s\n", adv_fix_name((enum adv_fix_id)i));
	}
}

int main(int argc, char *argv[])
{
	const char *test = argc > 1 ? argv[1] : "";
	int n = argc > 2 ? atoi(argv[2]) : 1000;
	int first = argc > 3 ? atoi(argv[3]) : 1;

	if (strcmp(test, "iguais") == 0)
		run_same(n, first);
	else if (strcmp(test, "robusto") == 0)
		run_robust(n, first);
	else if (strcmp(test, "eventos") == 0) {
		run_events(n, first);
		run_silent();
		run_chest();
		run_axe();
		run_nowhere();
	} else if (strcmp(test, "lugares") == 0)
		run_looks();
	else if (strcmp(test, "instantaneos") == 0)
		run_snapshots(n);
	else if (strcmp(test, "forjados") == 0)
		run_forged(n), run_limits();
	else if (strcmp(test, "salvas") == 0)
		run_saves();
	else if (strcmp(test, "nomes") == 0)
		run_rules();
	else if (strcmp(test, "correcoes") == 0)
		run_fixes();
	else
		return 2;
	return failures != 0;
}
