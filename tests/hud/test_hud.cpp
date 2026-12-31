// O HUD sem navegador. Uso: test_hud <teste>
//
// O mais importante aqui é o que o HUD não conta. Duas partidas com o mesmo texto na tela e o
// resto diferente precisam publicar exatamente o mesmo.
#include <atomic>
#include <cstdio>
#include <cstring>
#include <fstream>
#include <iterator>
#include <map>
#include <random>
#include <set>
#include <thread>

#include <httplib.h>

#include "advent/host/file.hpp"
#include "advent/host/names.hpp"
#include "advent/host/session.hpp"
#include "advent/hud/hud.hpp"
#include "advent/hud/look.hpp"
#include "advent/hud/media.hpp"
#include "advent/text_pt_BR.h"
#include "advent/world.h"

using namespace advent;
using nlohmann::json;
namespace fs = std::filesystem;

namespace {

std::atomic<int> failures;

#define CHECK(cond)                                                                       \
	do {                                                                              \
		if (!(cond)) {                                                            \
			std::printf("%s:%d: falhou: %s\n", __FILE__, __LINE__, #cond);    \
			++failures;                                                       \
		}                                                                         \
	} while (0)

template <class F> bool throws(F f)
{
	try {
		f();
	} catch (const std::exception &) {
		return true;
	}
	return false;
}

fs::path clean_directory(const std::string &name)
{
	fs::path p = fs::path("pasta-de-teste") / name;

	fs::remove_all(p);
	fs::create_directories(p);
	return p;
}

struct Chance {
	std::mt19937 random;

	explicit Chance(unsigned seed) : random(seed) {}
	int below(int n) { return static_cast<int>(random() % static_cast<unsigned>(n)); }
	template <class T> const T &one(const std::vector<T> &v)
	{
		return v[static_cast<std::size_t>(below(static_cast<int>(v.size())))];
	}
};

const std::vector<std::string> moves = {
	"norte", "sul", "leste", "oeste", "nordeste", "sudeste", "noroeste", "sudoeste",
	"cima", "baixo", "entrar", "sair", "voltar", "olhar", "correnteza", "atravessar",
};

const std::vector<std::string> acts = {
	"pegar lâmpada", "acender lâmpada", "apagar lâmpada", "pegar chaves", "pegar comida",
	"pegar garrafa", "pegar gaiola", "largar gaiola", "pegar passarinho", "soltar passarinho",
	"pegar vara", "largar vara", "abrir grade", "fechar grade", "pontos", "inventário",
	"pegar pepita", "largar pepita", "pegar machado", "jogar machado", "pegar joias",
	"pegar moedas", "pegar prata", "pegar diamantes", "agitar vara", "xazzu", "pluft", "y2",
	"beber água", "largar garrafa", "largar lâmpada", "regar planta", "pegar ovos",
	"pegar vaso", "largar vaso", "pegar tapete", "matar dragão", "abrir mexilhão", "comer",
};

// ---- uma partida em memória ---------------------------------------------------

struct Hearing {
	const adv_heard *heard;
	Reply reply;
};

adv_out listen(Hearing &h)
{
	return { [](void *ctx, const adv_speech *speech) {
			static const adv_language pt = { "pt_BR", &adv_text_pt_BR, &adv_lexicon_pt_BR };
			auto *to = static_cast<Hearing *>(ctx);

			adv_language_render(
				&pt, to->heard, speech,
				[](void *c, const char *s, std::size_t n) {
					static_cast<Hearing *>(c)->reply.text.append(s, n);
				},
				to);
		},
		 [](void *ctx, const adv_event *e) {
			 static_cast<Hearing *>(ctx)->reply.events.push_back(*e);
		 },
		 &h };
}

struct Play {
	adv_game game{};
	Scene scene;
	std::string screen; // tudo o que se leu até aqui

	explicit Play(std::uint32_t seed)
	{
		Hearing h{ nullptr, {} };
		adv_out out = listen(h);

		adv_init(&game);
		adv_setup(&game, ADV_RULES_FIXED, seed);
		adv_start(&game, &out, 0);
		scene.play("", h.reply.text, h.reply.events);
		screen = h.reply.text;
	}

	std::vector<adv_event> say(const std::string &text)
	{
		auto pending = static_cast<adv_pending>(game.pending);
		auto intent = pending == ADV_WAIT_MORE ? Intent{} : understand(text, pending, game.fixes).value();
		adv_heard heard;
		Hearing h{ nullptr, {} };
		adv_out out = listen(h);

		if (pending != ADV_WAIT_MORE) {
			adv_hear(&adv_lexicon_pt_BR, pending, intent.said.c_str(), &heard);
			h.heard = &heard;
		}
		adv_submit(&game, &out, intent.line.c_str());
		scene.play(intent.label, h.reply.text, h.reply.events);
		screen += "\n> " + intent.label + "\n" + h.reply.text;
		return h.reply.events;
	}

	// O que faz sentido agora; "" se acabou
	std::string pick(Chance &chance)
	{
		switch (game.pending) {
		case ADV_OVER: return "";
		case ADV_WAIT_MORE: return "-";
		case ADV_WAIT_COMMAND:
			return chance.below(3) ? chance.one(moves) : chance.one(acts);
		default: return chance.below(4) ? "sim" : "não";
		}
	}
};

// ---- nomes --------------------------------------------------------------------

std::string flat(const char *s)
{
	std::string r;

	for (; s && *s; ++s)
		if (std::isalnum(static_cast<unsigned char>(*s)) || (*s & 0x80))
			r += *s;
	return r;
}

void run_names(const fs::path &web)
{
	std::map<std::string, int> by_text;
	std::set<std::string> ids, titles;

	// Mesmo texto, mesmo nome e mesma imagem; texto diferente, outros
	for (int loc = 1; loc <= ADV_MAXLOC; ++loc) {
		for (auto mode : { ADV_LOOK_LONG, ADV_LOOK_SHORT }) {
			const char *text = mode == ADV_LOOK_LONG ? adv_text_pt_BR.place_long[loc]
								 : adv_text_pt_BR.place_short[loc];
			int look = adv_place_look(loc, mode);

			if (!text || flat(text).empty())
				continue;
			CHECK(place_name(look));
			auto [at, fresh] = by_text.insert({ flat(text), look });
			if (at->second != look) {
				std::printf("local %d: o mesmo texto tem dois nomes\n", loc);
				++failures;
			}
		}
	}

	// Toda situação de que o texto fala tem nome, menos as que só passam na tela uma vez
	const std::set<std::pair<int, int>> passing = {
		{ 12, 2 }, { 15, 1 }, { 24, 1 }, { 24, 3 }, { 24, 5 }, { 31, 1 },
		{ 33, 1 }, { 34, 0 }, { 56, 1 }, { 56, 2 }, { 58, 1 }, { 58, 3 },
	};
	for (int i = 1; i <= ADV_NAMED; ++i) {
		for (int state = 0; state < adv_object_states[i]; ++state) {
			bool text = !flat(adv_text_pt_BR.object[i][state]).empty();
			bool named = scene_name(i, state) != nullptr;

			if (named && !text) {
				std::printf("objeto %d.%d: o jogo não fala dele, e o HUD sim\n", i, state);
				++failures;
			}
			if (text && !named && !passing.count({ i, state })) {
				std::printf("objeto %d.%d: falta o nome\n", i, state);
				++failures;
			}
		}
	}

	std::set<std::string> files;

	for (const auto &[kind, name] : all_pictures()) {
		fs::path file = web / "imagens" / kind / (std::string(name.id) + ".svg");

		if (!fs::is_regular_file(file)) {
			std::printf("falta a imagem %s\n", to_utf8(file).c_str());
			++failures;
			continue;
		}
		CHECK(known_picture(kind, name.id));
		if (!files.insert(kind + "/" + name.id).second)
			continue; // a mesma coisa no chão e nas mãos
		CHECK(ids.insert(kind + read_file(file)).second); // dois desenhos iguais enganariam
		CHECK(titles.insert(kind + name.title).second);
	}
	CHECK(!known_picture("locais", "../hud"));
	CHECK(!known_picture("coisas", "chaves"));
	// Nenhum arquivo sobrando
	for (const char *kind : { "locais", "objetos" })
		for (const auto &f : fs::directory_iterator(web / "imagens" / kind))
			CHECK(files.count(std::string(kind) + "/" + to_utf8(f.path().stem())));
}

// ---- cena ---------------------------------------------------------------------

// O inventário, a lâmpada e o lugar do HUD são os do jogo
void run_scene(unsigned first, unsigned last)
{
	long checked = 0;

	for (unsigned seed = first; seed < last; ++seed) {
		Chance chance(seed);
		Play p(seed);

		p.say("não");
		for (const char *s : { "casa", "pegar lâmpada", "pegar chaves", "xazzu", "acender lâmpada" })
			p.say(s);
		for (int i = 0; i < 400; ++i) {
			std::string line = p.pick(chance);

			if (line.empty())
				break;
			// Largado em qualquer canto, para conhecer a caverna toda
			if (p.game.pending == ADV_WAIT_COMMAND && !chance.below(12)) {
				p.game.loc = p.game.oldloc = p.game.oldloc2 = 1 + chance.below(ADV_MAXLOC - 1);
				p.game.visited[p.game.loc] = 0;
				line = "olhar";
			}
			auto events = p.say(line);
			json s = p.scene.state();
			std::multiset<std::string> held, shown;

			for (int j = 1; j <= ADV_NAMED; ++j)
				if (p.game.place[j] == -1)
					held.insert(carried_name(j, p.game.prop[j])->id);
			for (const auto &x : s["inventario"])
				shown.insert(x["id"].get<std::string>());
			if (held != shown) {
				std::printf("semente %u, passo %d (%s): mãos %s\n", seed, i, line.c_str(),
					    s["inventario"].dump().c_str());
				++failures;
				return;
			}
			if (p.game.place[LAMP] == -1)
				CHECK((s["lampada"] == "apagada" || s["lampada"] == "gasta") ==
				      (p.game.prop[LAMP] == 0));
			for (const auto &e : events)
				if (e.kind == ADV_EV_LOCATION_DESCRIBED)
					CHECK(s["lugar"]["id"] == place_name(e.a)->id ||
					      &e != &events.back());
			++checked;
		}
	}
	std::printf("%ld passos conferidos\n", checked);
	CHECK(checked > 1000);
}

// ---- o que não se conta -------------------------------------------------------

// Muda tudo o que o jogador não vê
void scramble(adv_game &g, Chance &chance, const std::vector<int> &places)
{
	g.loc = chance.one(places);
	g.oldloc = chance.one(places);
	g.oldloc2 = chance.one(places);
	g.limit += chance.below(200);
	g.clock1 += chance.below(20);
	for (int i = 0; i < ADV_DWARVES; ++i) {
		g.dloc[i] = g.odloc[i] = 15 + chance.below(40);
		g.dseen[i] = 0;
	}
	for (int i = 50; i < ADV_MAXOBJ; ++i) // tesouros de lugar trocado
		if (g.place[i] > 0 && !chance.below(3))
			g.place[i] = 15 + chance.below(100);
	for (int i = 1; i <= ADV_MAXLOC; ++i)
		if (std::find(places.begin(), places.end(), i) == places.end())
			g.visited[i] = chance.below(2);
}

// Tudo o que as páginas recebem de uma cena
json published_by(const Scene &scene)
{
	json texts = json::object();

	for (const auto &p : scene.map().places())
		texts[std::to_string(p.look)] = scene.description(p.look);
	return { scene.state(), Chart().draw(scene.map(), {}), scene.sounds(), texts };
}

void run_secrecy(unsigned first, unsigned last)
{
	std::vector<int> alike, dead_ends;
	long same = 0, other_place = 0;

	for (int i = 1; i <= ADV_MAXLOC; ++i) {
		if (adv_place_look(i, ADV_LOOK_LONG) == adv_place_look(42, ADV_LOOK_LONG))
			alike.push_back(i);
		if (adv_place_look(i, ADV_LOOK_LONG) == adv_place_look(46, ADV_LOOK_LONG))
			dead_ends.push_back(i);
	}
	CHECK(alike.size() == 14 && dead_ends.size() > 5);

	for (unsigned round = first; round < last; ++round) {
		Chance chance(round);
		const auto &places = round % 3 ? alike : dead_ends;
		Play start(round);
		std::vector<Play> plays;
		std::vector<int> begin;

		start.say("não");
		for (const char *s : { "casa", "pegar lâmpada", "acender lâmpada" })
			start.say(s);
		start.game.dflag = round % 2;
		for (int i = 0; i < 40; ++i) {
			plays.push_back(start);
			scramble(plays.back().game, chance, places);
			for (int n : places)
				plays.back().game.visited[n] = 0;
			begin.push_back(plays.back().game.loc);
		}
		// Todos recebem as mesmas ordens. Enquanto a tela for a mesma, o HUD também é.
		for (int step = 0; step < 12; ++step) {
			std::string line = step ? chance.below(4) ? chance.one(moves) : chance.one(acts)
						: "olhar";
			std::map<std::string, std::pair<json, std::size_t>> seen;

			for (std::size_t i = 0; i < plays.size(); ++i) {
				Play &p = plays[i];

				if (p.game.pending != ADV_WAIT_COMMAND)
					continue;
				p.say(line);

				json published = published_by(p.scene);
				auto [at, fresh] = seen.insert({ p.screen, { published, i } });

				if (fresh)
					continue;
				++same;
				other_place += begin[i] != begin[at->second.second];
				if (at->second.first != published) {
					std::printf("mesma tela, HUD diferente:\n%s\n%s\n%s\n", p.screen.c_str(),
						    at->second.first.dump().c_str(), published.dump().c_str());
					++failures;
					return;
				}
			}
		}
	}
	std::printf("%ld telas iguais comparadas, %ld saídas de lugares diferentes\n", same, other_place);
	CHECK(other_place > 40 * static_cast<long>(last - first));
}

// ---- mapa ---------------------------------------------------------------------

void run_map()
{
	enum { NORTH = 45, SOUTH = 46, EAST = 43 };
	{ // ida e volta usam os mesmos dois lugares
		Map m;

		m.jump(1);
		m.walk("leste", EAST, 3);
		m.walk("oeste", 44, 1);
		CHECK(m.places().size() == 2 && m.ways().size() == 2);
		CHECK(m.current() == m.places()[0].id);
		CHECK(m.places()[1].x == 1 && m.places()[1].y == 0);
		m.blocked("cima");
		CHECK(m.places()[0].dead_ends.count("cima"));
		m.walk("entrar", 3, 3); // outra palavra para o mesmo caminho
		CHECK(m.ways().size() == 2 && m.ways()[0].words.size() == 2);
	}
	{ // no labirinto, cada chegada é "talvez": o mapa não junta por conta própria
		Map m;

		m.jump(41);
		m.walk("sul", SOUTH, 42);
		int first = m.current();
		m.walk("leste", EAST, 42);
		CHECK(m.current() != first && m.places().size() == 3);
		m.walk("voltar", BACK, 42);
		CHECK(m.current() == first && m.places().size() == 3);
		m.walk("leste", EAST, 42); // a mesma saída dá onde deu da outra vez
		CHECK(m.places().size() == 3);
		CHECK(Map::ambiguous(42) && !Map::ambiguous(41));
	}
	{ // a luz acende: era o escuro, agora se sabe
		Map m;

		m.jump(9);
		m.walk("oeste", 44, 0);
		CHECK(m.places().size() == 2);
		m.look_again(10);
		CHECK(m.places().size() == 2 && m.places()[1].look == 10);
		m.walk("leste", EAST, 9);
		m.walk("oeste", 44, 0); // e da próxima vez, no escuro, é o mesmo caminho
		CHECK(m.places().size() == 2);
	}
	{ // se já era conhecido, o palpite some do mapa
		Map m;

		m.jump(10);
		m.walk("leste", EAST, 9);
		m.walk("baixo", 30, 0);
		m.look_again(10);
		CHECK(m.places().size() == 2 && m.current() == m.places()[0].id);
	}
	{ // depois da morte ou da magia, um pedaço solto
		Map m;

		m.jump(20);
		m.lose();
		CHECK(!m.current());
		m.jump(3);
		CHECK(m.places().size() == 2 && m.ways().empty());
	}
	{ // nunca passa do limite, e nunca põe dois no mesmo canto
		Map m;
		std::set<std::pair<int, int>> spots;

		m.jump(41);
		for (int i = 0; i < 1000; ++i)
			m.walk("p" + std::to_string(i), NORTH + i % 4, 42);
		CHECK(m.places().size() == Map::max_places);
		for (const auto &p : m.places())
			CHECK(spots.insert({ p.x, p.y }).second);
	}
}

// ---- retomar e desfazer -------------------------------------------------------

void run_history()
{
	fs::path dir = clean_directory("historia");

	for (unsigned seed = 0; seed < 8; ++seed) {
		Chance chance(seed);
		History live, again;
		std::vector<json> states;
		Expedition::Options o;
		fs::path path = dir / (std::to_string(seed) + ".jsonl");
		auto now = [](const History &h) { return json{ h.now().state(), h.map(), h.descriptions(), h.now().sounds() }; };

		o.sync = false;
		o.seed = seed;
		o.checkpoint_every = 7;
		o.watch = [&](const Step &s) { live.step(s); };
		{
			Expedition e = Expedition::begin(path, o);
			auto submit = [&](const std::string &text) {
				auto pending = static_cast<adv_pending>(e.game().pending);

				if (pending == ADV_WAIT_MORE) {
					states.push_back(now(live));
					e.submit("", "", json::object());
				} else if (auto i = understand(text, pending, e.game().fixes)) {
					states.push_back(now(live));
					e.submit(i->line, i->said, json::object());
				}
			};

			for (const char *s : { "não", "casa", "pegar lâmpada", "xazzu", "acender lâmpada" })
				submit(s);
			for (int i = 0; i < 150 && e.game().pending != ADV_OVER; ++i) {
				if (!chance.below(9)) {
					std::size_t n = e.undo(1 + static_cast<std::size_t>(chance.below(5)),
							       json::object());

					states.resize(states.size() - n + 1);
					CHECK(now(live) == states.back());
					states.pop_back();
					continue;
				}
				submit(e.game().pending == ADV_WAIT_COMMAND
					       ? chance.below(3) ? chance.one(moves) : chance.one(acts)
					       : "sim");
			}
		}

		Expedition::Recovery info;
		o.watch = [&](const Step &s) { again.step(s); };
		auto e = Expedition::recover(path, o, info);

		CHECK(e && !info.diverged);
		CHECK(now(live) == now(again)); // o mapa inteiro volta depois de uma queda
	}

	// De um instantâneo, só se sabe o que está nas mãos
	Play p(1);
	History h;
	Reply reply{ "OK\n", {}, false, false };

	p.say("não");
	p.say("casa");
	p.say("pegar lâmpada");
	h.step({ Step::Kind::restored, "", reply, p.game, 0 });
	CHECK(h.now().state()["inventario"].size() == 1);
	CHECK(h.now().state()["lugar"].is_null() && h.now().state()["objetos"].empty());
	CHECK(h.map()["lugares"].empty());
}

// ---- servidor -----------------------------------------------------------------

using Headers = httplib::Headers;

struct Site {
	fs::path dir;
	std::mutex mutex;
	std::vector<std::string> commands;
	hud::Server server;

	Site(const fs::path &d, const fs::path &web, const fs::path &mine = {}, int port = 0)
		: dir(d), server({ port, web, mine, mine, mine, d, [this](std::string s) {
					  std::lock_guard lock(mutex);

					  commands.push_back(std::move(s));
				  }, {} })
	{
	}

	int get(const std::string &path, Headers headers = {}, std::string *body = nullptr)
	{
		httplib::Client c("127.0.0.1", server.port());
		auto r = c.Get(path, headers);

		if (r && body)
			*body = r->body;
		return r ? r->status : 0;
	}

	int post(const std::string &path, const std::string &body, Headers headers = {})
	{
		httplib::Client c("127.0.0.1", server.port());
		auto r = c.Post(path, headers, body, "application/json");

		return r ? r->status : 0;
	}
};

// Lê um fluxo até enough() ou uns segundos
std::string read_stream(int port, const std::string &path, Headers headers,
			const std::function<bool(const std::string &)> &enough)
{
	httplib::Client c("127.0.0.1", port);
	std::string all;

	c.set_read_timeout(8);
	c.Get(path, headers, [&](const char *data, std::size_t n) {
		all.append(data, n);
		return !enough(all);
	});
	return all;
}

void run_server(const fs::path &web)
{
	fs::path dir = clean_directory("servidor"), mine = dir / "minhas";
	std::string body;

	fs::create_directories(mine / "locais");
	replace_file(mine / "locais" / "vale.png", "minha imagem");
	{
		Site site(dir, web, mine);
		const std::string port = std::to_string(site.server.port());
		const Headers key = { { "X-Chave", site.server.key() } };

		CHECK(site.get("/hud") == 200 && site.get("/painel") == 200 && site.get("/mapa") == 200 &&
		      site.get("/texto") == 200);
		CHECK(site.get("/sons/passos") == 200 && site.get("/temas/noite.css") == 200);
		CHECK(site.get("/") == 302);
		CHECK(site.get("/js/hud.js") == 200 && site.get("/css/hud.css") == 200);
		CHECK(site.get("/imagens/locais/vale", {}, &body) == 200 && body == "minha imagem");
		CHECK(site.get("/imagens/locais/casa", {}, &body) == 200 && body.rfind("<svg", 0) == 0);

		// Nada fora do que é das páginas
		replace_file(dir / "segredo.js", "segredo");
		for (const char *path :
		     { "/js/../hud.html", "/js/%2e%2e/hud.js", "/imagens/locais/..%2f..%2fhud",
		       "/imagens/locais/nada", "/imagens/../painel.chave", "/painel.chave",
		       "/aparencia.json", "/js/hud.css", "/css/hud.js", "/js/", "/expedicao-0001.jsonl",
		       "/imagens/locais/vale.png", "/js/..%5chud.js", "/sons/manifest.json",
		       "/sons/../hud", "/sons/nada", "/temas/noite", "/temas/..%2fcss%2fhud.css",
		       "/imagens/manifest.json", "/imagens/sons/passos" })
			if (site.get(path) != 404) {
				std::printf("%s devia dar 404\n", path);
				++failures;
			}

		// Um site de fora, por outro nome ou pelo navegador de quem joga
		CHECK(site.get("/hud", { { "Host", "mau.example:" + port } }) == 403);
		CHECK(site.get("/hud", { { "Host", "localhost" } }) == 403);
		CHECK(site.get("/hud", { { "Host", "localhost:" + port } }) == 200);
		CHECK(site.get("/eventos", { { "Origin", "http://mau.example" } }) == 403);
		CHECK(site.get("/hud", { { "Origin", "null" } }) == 403);
		CHECK(site.get("/hud", { { "Origin", "https://localhost:" + port } }) == 403);
		CHECK(site.get("/hud", { { "Origin", "http://localhost:" + port } }) == 200);

		// Sem a chave, o painel não faz nada nem conta nada
		const std::string order = json{ { "texto", "!pausar" } }.dump();
		std::string wrong = site.server.key();

		wrong[0] = wrong[0] == '0' ? '1' : '0';
		CHECK(site.post("/painel/comando", order) == 401);
		CHECK(site.post("/painel/comando", order, { { "X-Chave", wrong } }) == 401);
		CHECK(site.post("/painel/comando", order, { { "X-Chave", "" } }) == 401);
		CHECK(site.post("/painel/aparencia", "{}") == 401 && site.post("/painel/nada", "{}") == 401 &&
		      site.post("/painel/nada", "{}", key) == 404);
		CHECK(site.get("/painel/eventos") == 401);
		CHECK(site.commands.empty());
		CHECK(site.post("/painel/comando", order, { { "X-Chave", site.server.key() },
							    { "Origin", "http://mau.example" } }) == 403);
		CHECK(site.post("/painel/comando", order, key) == 204);
		CHECK(site.commands == std::vector<std::string>{ "!pausar" });
		for (const char *bad : { "", "{", "[]", "{}", R"({"texto":1})", R"({"texto":""})",
					 R"({"texto":"a\nb"})", R"({"texto":"a\u0000b"})" })
			CHECK(site.post("/painel/comando", bad, key) == 400);
		CHECK(site.post("/painel/comando", json{ { "texto", std::string(501, 'a') } }.dump(), key) == 400);
		CHECK(site.post("/painel/comando", std::string(200'000, 'a'), key) >= 400);
		CHECK(site.commands.size() == 1);

		// A aparência
		json look = hud::default_look();
		look["tema"] = "contraste";
		look["horizontal"]["cena"]["ver"] = false;
		CHECK(site.post("/painel/aparencia", look.dump(), key) == 204);
		CHECK(json::parse(read_file(dir / "aparencia.json")) == look);
		look["tema"] = "url(http://mau.example)";
		CHECK(site.post("/painel/aparencia", look.dump(), key) == 400);

		// Os canais: o secreto só para quem tem a chave, e UTF-8 quebrado não derruba
		site.server.publish("estado", { { "texto", "a\xff" "b" } });
		site.server.publish("painel", { { "x", "SEGREDO" } }, true);
		auto has = [](const char *s) {
			return [s](const std::string &all) { return all.find(s) != std::string::npos; };
		};
		std::string open = read_stream(site.server.port(), "/eventos", {}, has("event: estado"));
		CHECK(open.find("SEGREDO") == std::string::npos && open.find("painel") == std::string::npos);
		CHECK(open.find("event: aparencia") != std::string::npos);
		CHECK(open.find("contraste") != std::string::npos);
		CHECK(read_stream(site.server.port(), "/painel/eventos", key, has("SEGREDO")).find("SEGREDO") !=
		      std::string::npos);

		// Chega sozinho quando muda, e só quando muda
		std::string later;
		std::thread reader([&] { later = read_stream(site.server.port(), "/eventos", {}, has("depois")); });
		std::this_thread::sleep_for(std::chrono::milliseconds(300));
		for (int i = 0; i < 3; ++i)
			site.server.publish("estado", { { "texto", "antes" } });
		std::this_thread::sleep_for(std::chrono::milliseconds(100));
		site.server.publish("painel", { { "x", "OUTRO" } }, true);
		site.server.publish("estado", { { "texto", "depois" } });
		reader.join();
		CHECK(later.find("depois") != std::string::npos && later.find("OUTRO") == std::string::npos);
		CHECK(later.find("antes") == later.rfind("antes"));

		// A mesma porta não serve a dois programas
		CHECK(throws([&] { Site(clean_directory("servidor-2"), web, {}, site.server.port()); }));

		// Quem abre fluxos demais fica sem, mas as páginas continuam
		std::this_thread::sleep_for(std::chrono::milliseconds(2500)); // saem os de cima
		std::vector<std::thread> readers;
		std::atomic<int> refused{ 0 };
		std::atomic<bool> stop{ false };
		for (int i = 0; i < 30; ++i)
			readers.emplace_back([&] {
				httplib::Client c("127.0.0.1", site.server.port());
				auto r = c.Get("/eventos", Headers{}, [&](const char *, std::size_t) { return !stop; });

				refused += r && r->status == 503;
			});
		std::this_thread::sleep_for(std::chrono::milliseconds(700));
		CHECK(refused == 30 - 24);
		CHECK(site.get("/hud") == 200);
		stop = true;
		site.server.publish("estado", { { "texto", "fim" } });
		for (auto &t : readers)
			t.join();
	}
	{ // a chave e a aparência continuam de uma vez para a outra
		std::string before = read_file(dir / "painel.chave");
		Site site(dir, web);

		CHECK(site.server.key() + "\n" == before && site.server.key().size() == 32);
		CHECK(read_stream(site.server.port(), "/eventos", {}, [](const std::string &s) {
			      return s.find("event: aparencia") != std::string::npos;
		      }).find("contraste") != std::string::npos);
#ifndef _WIN32
		CHECK((fs::status(dir / "painel.chave").permissions() & fs::perms(0077)) == fs::perms::none);
#endif
	}
	replace_file(dir / "aparencia.json", R"({"tema":"sumiu","letra":120})"); // o tema era um arquivo
	{
		Site site(dir, web);
		std::string all = read_stream(site.server.port(), "/eventos", {}, [](const std::string &s) {
			return s.find("event: aparencia") != std::string::npos;
		});

		CHECK(all.find("\"noite\"") != std::string::npos && all.find("120") != std::string::npos);
	}
	replace_file(dir / "aparencia.json", R"({"letra":5})");
	CHECK(throws([&] { Site site(dir, web); }));
	CHECK(throws([&] { Site site(clean_directory("servidor-3"), dir); }));
}

void run_look()
{
	json look = hud::default_look();
	auto check = [](const json &wanted) {
		return hud::check_look(wanted, [](const std::string &t) { return t == "noite" || t == "meu"; });
	};

	CHECK(check(look) == look && check(json::object()) == look);
	CHECK(check({ { "tema", "meu" } })["tema"] == "meu");
	CHECK(check({ { "som", { { "musica", 0 } } } })["som"]["efeitos"] == look["som"]["efeitos"]);
	// Cada formato tem os mesmos quadros, e nenhum sai da tela
	for (const char *format : { "horizontal", "vertical" }) {
		CHECK(look[format].size() == 11);
		for (const auto &[name, box] : look[format].items()) {
			CHECK(look["horizontal"].contains(name));
			CHECK(box["x"].get<int>() + box["l"].get<int>() <= 100);
			CHECK(box["y"].get<int>() + box["a"].get<int>() <= 100);
		}
	}
	CHECK(check({ { "horizontal", { { "mapa", { { "ver", false } } } } } })["horizontal"]["mapa"]["x"] ==
	      look["horizontal"]["mapa"]["x"]);
	const std::vector<json> bad = {
		1, json::array(), { { "tema", 3 } }, { { "tema", "x" } }, { { "letra", 5 } },
		{ { "letra", "100" } }, { { "movimento", 1 } }, { { "cor", "red" } },
		{ { "som", 5 } }, { { "som", { { "apito", 5 } } } }, { { "som", { { "musica", 101 } } } },
		{ { "horizontal", 1 } }, { { "horizontal", { { "x", json::object() } } } },
		{ { "horizontal", { { "mapa", 1 } } } },
		{ { "horizontal", { { "mapa", { { "x", -1 } } } } } },
		{ { "horizontal", { { "mapa", { { "l", 101 } } } } } },
		{ { "horizontal", { { "mapa", { { "x", "1;color:red" } } } } } },
		{ { "horizontal", { { "mapa", { { "ver", 1 } } } } } },
		{ { "horizontal", { { "mapa", { { "z", 1 } } } } } },
	};
	for (const auto &j : bad)
		if (!throws([&] { check(j); })) {
			std::printf("devia recusar %s\n", j.dump().c_str());
			++failures;
		}
}

// ---- imagens, sons e temas ----------------------------------------------------

template <class F> bool soon(F f)
{
	for (int i = 0; i < 100; ++i, std::this_thread::sleep_for(std::chrono::milliseconds(50)))
		if (f())
			return true;
	return false;
}

void run_media(const fs::path &web)
{
	const fs::path dir = clean_directory("midia"), mine = dir / "minhas";
	hud::Media media({ web, mine, mine, mine });
	Play p(1);
	json state = p.scene.state();
	state["fim"] = nullptr; // este é da sessão
	auto files = [&] {
		std::vector<std::string> list;

		for (const auto &c : media.scene(state))
			list.push_back(c["arquivo"]);
		return list;
	};
	using Files = std::vector<std::string>;

	CHECK(media.problem().empty() && !media.refresh());
	CHECK(media.themes().size() >= 6 && media.themes()[0].contains("nome"));

	// Todos os sons do jogo têm efeito e arquivo, e nada sobra na pasta
	std::set<std::string> used;
	for (const auto &name : Scene::all_sounds()) {
		json e = media.effects({ name });

		CHECK(e.size() == 1 && e[0]["som"] != "" && e[0]["legenda"] != "");
		if (e.size() == 1)
			used.insert(e[0]["som"].get<std::string>());
	}
	const json sounds = json::parse(read_file(web / "sons" / "manifest.json"));
	for (const char *part : { "ambientes", "musicas" })
		for (const auto &rule : sounds[part])
			if (rule.contains("arquivo")) {
				CHECK(media.sound(rule["arquivo"]) && rule.contains("legenda"));
				used.insert(rule["arquivo"].get<std::string>());
			}
	for (const auto &f : fs::directory_iterator(web / "sons"))
		CHECK(f.path().extension() == ".json" || used.count(to_utf8(f.path().stem())));

	// As camadas acompanham a situação, de baixo para cima
	state["lugar"] = { { "id", "vale" }, { "nome", "x" } };
	CHECK(files() == Files{ "locais/vale" });
	state["lampada"] = "fraca";
	state["fechando"] = true;
	state["objetos"] = json::array({ json({ { "id", "cobra" }, { "nome", "x" } }) });
	CHECK((files() == Files{ "locais/vale", "camadas/poeira", "objetos/cobra", "camadas/penumbra" }));
	state["lugar"] = nullptr;
	CHECK(files().front() != "locais/vale");

	// As próprias entram na frente. Uma variante só vale na situação dela.
	fs::create_directories(mine / "locais");
	replace_file(mine / "locais" / "vale-de-noite.png", "x");
	replace_file(mine / "manifest.json", R"({"camadas": [
		{"camada": "objetos", "arquivo": "objetos/cobra", "quando": {"maos": ["chaves"]}},
		{"camada": "fundo", "arquivo": "locais/some", "quando": {"lugar": ["vale"]}},
		{"camada": "fundo", "arquivo": "locais/vale-de-noite", "opacidade": 50, "quando": {"lugar": ["vale"], "fechando": true}},
		{"camada": "fundo", "arquivo": "locais/{lugar}"}]})");
	CHECK(media.refresh());
	std::printf("%s\n", media.problem().c_str());
	state["lugar"] = { { "id", "vale" }, { "nome", "x" } };
	CHECK(files() == Files{ "locais/vale-de-noite" } && media.scene(state)[0]["opacidade"] == 50);
	state["fechando"] = false;
	CHECK(files() == Files{ "locais/vale" });

	// Um manifesto estragado não derruba nada: fica o que valia
	for (const char *bad : {
		     "{", "[]", "{}", R"({"camadas": 1})", R"({"camadas": [], "x": 1})", R"({"camadas": [1]})",
		     R"({"camadas": [{"camada": "frente", "arquivo": "locais/vale"}]})",
		     R"({"camadas": [{"camada": "fundo"}]})",
		     R"({"camadas": [{"camada": "fundo", "arquivo": "locais/../../hud"}]})",
		     R"({"camadas": [{"camada": "fundo", "arquivo": "sons/passos"}]})",
		     R"({"camadas": [{"camada": "fundo", "arquivo": "vale"}]})",
		     R"({"camadas": [{"camada": "fundo", "arquivo": 3}]})",
		     R"({"camadas": [{"camada": 3, "arquivo": "locais/vale"}]})",
		     R"({"camadas": [{"camada": "fundo", "arquivo": "locais/vale", "x": 101}]})",
		     R"({"camadas": [{"camada": "fundo", "arquivo": "locais/vale", "x": 1.5}]})",
		     R"({"camadas": [{"camada": "fundo", "arquivo": "locais/vale", "cor": 1}]})",
		     R"({"camadas": [{"camada": "fundo", "arquivo": "locais/vale", "quando": 1}]})",
		     R"({"camadas": [{"camada": "fundo", "arquivo": "locais/vale", "quando": {"lugar": "vale"}}]})",
		     R"({"camadas": [{"camada": "fundo", "arquivo": "locais/vale", "quando": {"lugar": ["atlantida"]}}]})",
		     R"({"camadas": [{"camada": "fundo", "arquivo": "locais/vale", "quando": {"lampada": ["azul"]}}]})",
		     R"({"camadas": [{"camada": "fundo", "arquivo": "locais/vale", "quando": {"anoes": 2}}]})",
		     R"({"camadas": [{"camada": "fundo", "arquivo": "locais/vale", "quando": {"semente": [1]}}]})",
	     }) {
		replace_file(mine / "manifest.json", bad);
		media.refresh();
		if (media.problem().empty() || files() != Files{ "locais/vale" }) {
			std::printf("devia recusar %s\n", bad);
			++failures;
		}
	}

	// No programa: trocar a imagem, o som ou o tema aparece sozinho, sem reiniciar
	fs::remove(mine / "manifest.json");
	Site site(dir, web, mine);
	auto channel = [&](const char *path, const std::string &name, const Headers &headers = {}) {
		std::string all = read_stream(site.server.port(), path, headers, [&](const std::string &s) {
			auto at = s.find("event: " + name + "\n");

			return at != std::string::npos && s.find("\n\n", at) != std::string::npos;
		});
		auto at = all.find("event: " + name + "\n");

		if (at == std::string::npos)
			return json();
		at = all.find("data: ", at) + 6;
		return json::parse(all.substr(at, all.find('\n', at) - at), nullptr, false)["dados"];
	};
	std::string body;

	site.server.show(state, { "passos" });
	CHECK(channel("/eventos", "som")["efeitos"].size() == 1);
	const int before = channel("/eventos", "midia")["versao"];
	CHECK(site.get("/imagens/locais/vale", {}, &body) == 200 && body.rfind("<svg", 0) == 0);
	replace_file(mine / "locais" / "vale.png", "nova");
	CHECK(soon([&] { return channel("/eventos", "midia")["versao"] > before; }));
	CHECK(site.get("/imagens/locais/vale", {}, &body) == 200 && body == "nova");
	CHECK(channel("/eventos", "som")["efeitos"].empty()); // trocar um arquivo não repete os sons

	const Headers key = { { "X-Chave", site.server.key() } };
	auto has_theme = [&] {
		return channel("/painel/eventos", "arquivos", key)["temas"].dump().find("\"Meu tema\"") !=
		       std::string::npos;
	};
	CHECK(site.post("/painel/aparencia", R"({"tema": "meu"})", key) == 400 && !has_theme());
	replace_file(mine / "meu.css", "/* Meu tema */ :root { --texto: red; }");
	CHECK(soon(has_theme));
	CHECK(site.post("/painel/aparencia", R"({"tema": "meu"})", key) == 204);
	CHECK(site.get("/temas/meu.css") == 200);

	replace_file(mine / "manifest.json", "{");
	CHECK(soon([&] { return channel("/painel/eventos", "arquivos", key)["problema"] != ""; }));
	CHECK(channel("/eventos", "cena")[0]["arquivo"] == "locais/vale");
	fs::remove(mine / "manifest.json");
	CHECK(soon([&] { return channel("/painel/eventos", "arquivos", key)["problema"] == ""; }));
}

// ---- o tráfego ----------------------------------------------------------------

// O formato inteiro do que é público. Uma chave nova precisa entrar aqui, e aí alguém pensa se
// ela conta algo que o jogo não mostrou.
const json shapes = json::parse(R"({
	"estado": {
		"texto": "", "acao": "", "lugar": {"id": "", "nome": ""},
		"objetos": [{"id": "", "nome": ""}], "inventario": [{"id": "", "nome": ""}],
		"tesouros": [{"id": "", "nome": ""}], "lampada": "", "anoes": 0, "fechando": true,
		"pontos": {"valor": 0, "maximo": 0}, "expedicao": 0, "campanha": "", "fase": "", "modo": "", "vez": "",
		"fila": [""], "votos": [{"acao": "", "votos": 0, "nomes": [""]}], "restam": 0,
		"parado": true, "fim": "", "avisos": [{"n": 0, "texto": ""}]
	},
	"mapa": {
		"modo": "", "atual": 0,
		"lugares": [{
			"n": 0, "id": "", "nome": "", "apelido": "", "x": 0, "y": 0, "talvez": true,
			"unidos": [0], "notas": [{"n": 0, "texto": "", "autor": ""}], "marcas": [""],
			"sem_saida": [""]
		}],
		"caminhos": [{"de": 0, "para": 0, "tipo": "", "palavras": [""]}]
	},
	"cena": [{"camada": "", "arquivo": "", "x": 0, "y": 0, "l": 0, "opacidade": 0}],
	"som": {
		"n": 0, "efeitos": [{"som": "", "legenda": ""}],
		"ambiente": {"som": "", "legenda": ""}, "musica": {"som": "", "legenda": ""}
	},
	"auxilios": {},
	"midia": {"versao": 0},
	"conquistas": {
		"campanha": "", "secretas": 0,
		"obtidas": [{"id": "", "nome": "", "texto": "", "individual": true, "expedicao": 0, "acao": "",
			"quem": [""], "quantas": 0}],
		"faltam": [{"id": "", "nome": "", "texto": "", "individual": true}],
		"recentes": [{"n": 0, "id": "", "nome": "", "texto": "", "quem": [""]}]
	},
	"diario": {
		"campanha": "", "atual": 0, "versao": 0,
		"expedicoes": [{"n": 0, "acoes": 0, "lugares": 0, "mortes": 0, "votacoes": 0, "tesouros": [""],
			"fim": "", "pessoas": 0, "comeco": 0, "ultima": 0}]
	}
})");

// Um passo do diário: nem todos têm tudo, mas nenhum tem mais do que isto
const json step_shape = json::parse(R"({
	"tipo": "", "hora": 0, "n": 0, "acao": "", "origem": "", "quem": [""], "desfeita": true,
	"quantas": 0, "nome": "", "texto": "", "de": 0, "entre": [""], "fatos": [{"tipo": "", "texto": ""}]
})");

bool fits(const json &j, const json &shape, bool may_be_null = false)
{
	if (j.is_null())
		return may_be_null;
	if (shape.is_object()) {
		if (!j.is_object() || j.size() != shape.size())
			return false;
		for (const auto &[key, value] : j.items())
			if (!shape.contains(key) || !fits(value, shape[key], true))
				return false;
		return true;
	}
	if (shape.is_array()) {
		if (!j.is_array())
			return false;
		for (const auto &item : j)
			if (!fits(item, shape[0]))
				return false;
		return true;
	}
	return (shape.is_string() && j.is_string()) || (shape.is_boolean() && j.is_boolean()) ||
	       (shape.is_number() && j.is_number_integer());
}

void run_traffic(const fs::path &web)
{
	fs::path dir = clean_directory("trafego");
	hud::Hud page({ 0, web, {}, {}, {}, dir, {}, {} });
	std::string all;
	std::atomic<bool> stop{ false };
	std::thread reader([&] {
		all = read_stream(page.server().port(), "/eventos", {}, [&](const std::string &) { return stop.load(); });
	});
	Chance chance(7);
	Settings settings;
	Session::Hooks hooks;
	Millis now = 0;
	int count = 0, seen = 0;
	std::uint32_t seed = 4;

	settings.round = 5000;
	settings.restart = Restart::automatic;
	hooks.sync = false;
	hooks.seed = [&] { return ++seed; };

	Session session(settings, dir, hooks);
	auto show = [&] {
		auto said = session.take_output();

		// Os textos, só os que a sessão mostrou; o de um evento interno não tem como sair
		page.update(session, said);
	};
	auto say = [&](int who, const std::string &text, Role role = Role::everyone) {
		Message m;

		m.id = "m" + std::to_string(++count);
		m.user = "SEGREDO-ID" + std::to_string(who);
		m.login = "p" + std::to_string(who);
		m.name = who == 3 ? "<img src=x onerror=alert(1)>" : "P" + std::to_string(who) + "\xff";
		m.role = role;
		m.text = text;
		session.message(now += 50, m);
		show();
	};

	session.start(0);
	show();
	say(0, "!bloquear bloqueado_secreto", Role::streamer);
	say(0, "!proibir comida", Role::streamer);
	for (int i = 0; i < 500; ++i) {
		switch (chance.below(14)) {
		case 0:
			session.tick(now += 6000);
			show();
			break;
		case 1:
			say(0, chance.one<std::string>({ "!pausar", "!continuar", "!desfazer 2", "!apurar",
							 "!modo rodizio", "!modo democracia", "!votar",
							 "!modo sorteio", "!continuar" }),
			    Role::streamer);
			break;
		case 2:
			say(1 + chance.below(5), "!entrar");
			break;
		case 3:
			say(0, "!forcar " + chance.one(acts), Role::streamer);
			break;
		case 4:
			say(1 + chance.below(5),
			    chance.one<std::string>({ "!nota cuidado aqui", "!nome Sala <b>boa</b>", "!marcar perigo",
						      "!nota outra coisa\xff", "!lembrar", "!desmarcar perigo" }));
			break;
		case 5:
			say(0, chance.one<std::string>({ "!mapa manual", "!mapa assistido", "!mapa automatico" }),
			    Role::streamer);
			break;
		default:
			say(1 + chance.below(5),
			    session.expedition().game().pending == ADV_WAIT_COMMAND
				    ? chance.below(3) ? chance.one(moves) : chance.one(acts)
				    : "sim");
		}
		std::this_thread::sleep_for(std::chrono::milliseconds(2));
	}
	std::this_thread::sleep_for(std::chrono::milliseconds(300));
	stop = true;
	page.show(session.history(), session.memory(), true);
	reader.join();

	std::set<std::string> phases, modes, channels;
	bool heard = false, noted = false;

	for (std::size_t at = 0; (at = all.find("event: ", at)) != std::string::npos;) {
		std::size_t name_end = all.find('\n', at), end = all.find("\n\n", at);

		if (end == std::string::npos)
			break;

		std::string name = all.substr(at + 7, name_end - at - 7);
		json j = json::parse(all.substr(name_end + 7, end - name_end - 7), nullptr, false);

		at = end;
		++seen;
		CHECK(j.is_object() && j.size() == 2 && j["idade"].is_number_integer());
		if (name == "aparencia") {
			CHECK(!throws([&] { hud::check_look(j["dados"], [](const auto &) { return true; }); }));
			continue;
		}
		channels.insert(name);
		if (name == "lembrancas") { // as chaves são os lugares do mapa
			for (const auto &[place, text] : j["dados"].items())
				CHECK(known_picture("locais", place) && text.is_string());
			continue;
		}
		if (!shapes.contains(name) || !fits(j["dados"], shapes[name])) {
			std::printf("fora do formato: %s %s\n", name.c_str(), j["dados"].dump().c_str());
			++failures;
			break;
		}
		if (name == "estado")
			phases.insert(j["dados"]["fase"].get<std::string>());
		if (name == "som")
			heard = heard || !j["dados"]["efeitos"].empty();
		if (name == "mapa") {
			modes.insert(j["dados"]["modo"].get<std::string>());
			for (const auto &place : j["dados"]["lugares"])
				noted = noted || !place["notas"].empty();
		}
	}
	std::printf("%d avisos, %zu fases\n", seen, phases.size());
	CHECK(seen > 100 && phases.count("jogando") && phases.count("pausa"));
	CHECK(channels.size() == shapes.size() + 1 && modes.size() == 3 && heard && noted);
	for (const char *secret : { "SEGREDO-ID", "SEGREDO", "semente", "instantaneo" })
		CHECK(all.find(secret) == std::string::npos);
	CHECK(all.find(page.server().key()) == std::string::npos);
}

// ---- o diário -----------------------------------------------------------------

void run_diary(const fs::path &web)
{
	fs::path dir = clean_directory("diario");
	hud::Hud page({ 0, web, {}, {}, {}, dir, {}, {} });
	Settings settings;
	Session::Hooks hooks;
	Millis now = 0;
	std::int64_t clock = 1'700'000'000;
	int count = 0;

	settings.relics = true;
	settings.relic_chance = 100;
	settings.mode = Mode::direct;
	hooks.sync = false;
	hooks.seed = [] { return 3u; };
	hooks.wall = [&] { return clock += 7; };

	Session session(settings, dir, hooks);
	auto say = [&](const std::string &user, const std::string &text, Role role = Role::everyone) {
		session.message(now += 6'000, { "m" + std::to_string(++count), "SEGREDO-" + user, user, user, text, role, {} });
		page.update(session, session.take_output());
	};
	auto get = [&](const std::string &path, int status = 200) {
		httplib::Client c("127.0.0.1", page.server().port());
		auto r = c.Get(path);

		CHECK(r && r->status == status);
		return r ? r->body : "";
	};
	auto stream = [&](const char *path, const Headers &headers = {}) {
		return read_stream(page.server().port(), path, headers, [](const std::string &s) {
			return s.find("event: som\n") != std::string::npos; // o último canal
		});
	};
	const Headers key = { { "X-Chave", page.server().key() } };

	session.start(0);
	page.update(session, session.take_output());
	say("ana", "não");
	say("ana", "casa");
	say("bia", "pegar lâmpada");
	say("ana", "xazzu");
	for (int i = 0; i < 60 && !session.memory().fall(); ++i)
		say("bia", i % 2 ? "leste" : "oeste"); // no escuro, até cair
	CHECK(session.memory().fall().has_value());
	say("ana", "!epitafio texto ainda pendente");

	// Só o painel vê o que espera aprovação
	CHECK(session.memory().pending().size() == 1);
	CHECK(stream("/eventos").find("ainda pendente") == std::string::npos);
	CHECK(get("/diario/1.json").find("ainda pendente") == std::string::npos);
	CHECK(stream("/painel/eventos", key).find("ainda pendente") != std::string::npos);
	say("dono", "!aprovar tudo", Role::streamer);
	say("ana", "não"); // não quer voltar
	CHECK(session.expedition().game().pending == ADV_OVER);

	const json first = json::parse(get("/diario/1.json"));

	CHECK(first["n"] == 1 && first["fim"] == "ruim" && first["mortes"] == 1);
	CHECK(first["participantes"] == json({ "ana", "bia" }));
	CHECK(first["comeco"].is_number() && first["comeco"] < first["ultima"]);
	for (const auto &step : first["passos"]) {
		CHECK(step.contains("tipo") && step["fatos"].is_array());
		for (const auto &[name, value] : step.items())
			if (!step_shape.contains(name) || !fits(value, step_shape[name])) {
				if (name == "votos" && value.is_object())
					continue;
				std::printf("fora do formato: %s em %s\n", name.c_str(), step.dump().c_str());
				++failures;
			}
	}

	// Depois que outra começa, o diário da primeira vem do arquivo, e é o mesmo
	say("dono", "!reiniciar", Role::streamer);
	CHECK(session.expedition().number() == 2);

	const json again = json::parse(get("/diario/1.json"));

	CHECK(again == first);
	if (again != first)
		std::printf("%s\n%s\n", first.dump().c_str(), again.dump().c_str());
	say("caio", "não");
	say("caio", "casa");
	say("caio", "xazzu"); // a queda foi perto daqui, no último lugar que se reconhecia
	say("caio", "acender lâmpada");

	const std::string all = get("/diario/2.json") + get("/diario/1.json") + stream("/eventos") + get("/diario");

	CHECK(all.find("SEGREDO") == std::string::npos);
	get("/diario/3.json", 404);
	get("/diario/0.json", 404);
	get("/diario/99999999999.json", 404);
	get("/diario/..%2f1.json", 404);

	// Outra campanha tem outro diário
	say("dono", "!campanha nova Outra", Role::streamer);
	CHECK(json::parse(get("/diario/1.json"))["acoes"] == 0);
	get("/diario/2.json", 404);
	say("dono", "!campanha principal", Role::streamer);
	CHECK(json::parse(get("/diario/1.json")) == first);

	// Quem pediu para ser esquecido some das páginas
	say("ana", "!esquecer");
	say("ana", "!esquecer");
	for (const char *n : { "1", "2" }) {
		const json diary = json::parse(get("/diario/" + std::string(n) + ".json"));

		CHECK(diary.dump().find("\"ana\"") == std::string::npos);
		CHECK(diary["passos"].dump().find("alguém") != std::string::npos || *n == '2');
	}
	CHECK(json::parse(get("/diario/1.json"))["acoes"] == first["acoes"]);
}

} // namespace

int main(int argc, char **argv)
{
	std::string test = argc > 1 ? argv[1] : "";
	fs::path web = argc > 2 ? argv[2] : "";

	if (test == "nomes")
		run_names(web);
	else if (test == "cena" && argc > 3)
		run_scene(static_cast<unsigned>(std::atoi(argv[2])), static_cast<unsigned>(std::atoi(argv[3])));
	else if (test == "diario")
		run_diary(web);
	else if (test == "segredo" && argc > 3)
		run_secrecy(static_cast<unsigned>(std::atoi(argv[2])),
			    static_cast<unsigned>(std::atoi(argv[3])));
	else if (test == "mapa")
		run_map();
	else if (test == "historia")
		run_history();
	else if (test == "servidor")
		run_server(web);
	else if (test == "aparencia")
		run_look();
	else if (test == "midia")
		run_media(web);
	else if (test == "trafego")
		run_traffic(web);
	else
		return 2;
	return failures != 0;
}
