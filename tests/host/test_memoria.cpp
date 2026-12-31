// O que uma campanha lembra: vestígios, campanhas, resumos e o direito de ser esquecido.
// Uso: test_memoria <vestigios | campanhas | esquecer | nomes | anuncios | registro | dicas>
#include <cstdio>
#include <fstream>
#include <map>
#include <random>

#include "advent/host/file.hpp"
#include "advent/host/hints.hpp"
#include "advent/host/session.hpp"
#include "advent/game.h"
#include "advent/world.h"

using namespace advent;
using nlohmann::json;
namespace fs = std::filesystem;

namespace {

int failures;

#define CHECK(cond)                                                               \
	do {                                                                      \
		if (!(cond)) {                                                    \
			std::printf("%s:%d: falhou: %s\n", __FILE__, __LINE__, #cond); \
			++failures;                                               \
		}                                                                 \
	} while (0)

fs::path clean_directory(const std::string &name)
{
	fs::path dir = fs::current_path() / ("memoria-" + name);

	fs::remove_all(dir);
	fs::create_directories(dir);
	return dir;
}

Settings quick() // cada mensagem é uma ação
{
	Settings s;

	s.mode = Mode::direct;
	s.relics = true;
	s.relic_chance = 100;
	return s;
}

bool in(const std::string &text, const std::string &what) { return text.find(what) != std::string::npos; }

struct Chat {
	std::int64_t clock = 1'700'000'000;
	std::uint32_t seed = 3;
	std::optional<Session> session;
	Millis now = 0;
	int count = 0;
	std::string log; // o que só o streamer vê
	int last_words = 0;

	Chat(const Settings &settings, const fs::path &dir, const std::string &campaign = "", bool fresh = false)
	{
		Session::Hooks hooks;

		hooks.sync = false;
		hooks.seed = [this] { return seed; };
		hooks.wall = [this] { return clock; };
		session.emplace(settings, dir, hooks);
		session->start(0, fresh, campaign);
		opening = output();
	}
	std::string opening;

	std::string output()
	{
		std::string said;

		for (const auto &out : session->take_output())
			(out.kind == Output::Kind::log ? log : said) += out.text + "\n";
		last_words += in(said, "Últimas palavras?");
		return said;
	}
	std::string say(const std::string &user, const std::string &text, Role role = Role::everyone)
	{
		clock += 6;
		session->message(now += 6'000, { "m" + std::to_string(++count), "id-" + user, user, user, text, role, {} });
		return output();
	}
	std::string boss(const std::string &text) { return say("dono", text, Role::streamer); }

	// Entra no escuro sem lâmpada e anda até cair em um poço. O último lugar que se reconhecia
	// é a casa.
	void fall(const std::string &user = "ana", const std::vector<std::pair<std::string, std::string>> &writings = {})
	{
		say(user, "não");
		say(user, "casa");
		for (const auto &[who, text] : writings)
			say(who, text);
		say(user, "xazzu");
		for (int i = 0; i < 80 && !session->memory().fall(); ++i)
			say(user, i % 2 ? "leste" : "oeste");
		CHECK(session->memory().fall() && session->memory().fall()->place == "casa");
	}
	const Memory &memory() const { return session->memory(); }
	const adv_game &game() const { return session->expedition().game(); }
	int awards(const std::string &rule) const
	{
		int n = 0;

		for (const auto &a : memory().progress().awards())
			n += a.rule == rule;
		return n;
	}
};

std::string everything(const fs::path &dir) // o que está gravado, em todos os arquivos
{
	std::string all;

	for (const auto &entry : fs::recursive_directory_iterator(dir))
		if (entry.is_regular_file())
			all += read_file(entry.path());
	return all;
}

// ---- vestígios ----------------------------------------------------------------

void run_relics()
{
	const fs::path dir = clean_directory("vestigios");
	Chat c(quick(), dir);

	// Só depois de um desastre, e só quem estava lá
	CHECK(in(c.say("ana", "!epitafio oi"), "depois de um desastre"));
	c.fall();
	CHECK(c.last_words == 1); // o convite, uma vez
	CHECK(in(c.say("dora", "!epitafio oi"), "Só quem participou"));
	CHECK(in(c.say("ana", "!epitafio"), "Exemplo"));

	std::string said = c.say("ana", "!epitafio Podem ir para o norte. Tenho absoluta certeza.");

	CHECK(!in(said, "absoluta") && in(c.log, "absoluta")); // o chat não vê antes de aprovado
	said = c.say("ana", "!epitafio Pensando melhor, não.");
	CHECK(c.memory().pending().size() == 1 && c.memory().pending()[0].text == "Pensando melhor, não.");

	const std::string code = "1." + std::to_string(c.memory().pending()[0].n);

	CHECK(!in(c.say("ana", "!aprovar " + code), "aprovada")); // não é o streamer
	CHECK(c.memory().pending().size() == 1);
	CHECK(in(c.boss("!aprovar 9.9"), "Não há"));
	CHECK(in(c.boss("!aprovar #" + code), "1 inscrição aprovada"));
	CHECK(c.memory().pending().empty());

	// A mesma expedição não acha o que ela mesma escreveu
	c.say("ana", "não");
	CHECK(c.game().pending == ADV_OVER);
	c.boss("!reiniciar"); // o programa deixa a dele, para aprovar
	CHECK(c.memory().pending().size() == 1 && c.memory().pending()[0].author.empty());
	CHECK(in(c.memory().pending()[0].text, "a expedição nº 1 caiu em um poço"));
	CHECK(!in(c.memory().pending()[0].text, "ana"));

	const auto luck = adv_state_hash(&c.game());

	c.say("bia", "não");
	said = c.say("bia", "casa");
	CHECK(in(said, "Você encontra uma inscrição aparentemente recente") && in(said, "Pensando melhor, não.") &&
	      in(said, "ana, expedição nº 1, momentos antes do desastre"));
	CHECK(in(said, "🏆 ana: Lendo as paredes"));
	CHECK(c.awards("lendo-as-paredes") == 1);
	c.say("bia", "sair");
	CHECK(!in(c.say("bia", "casa"), "inscrição")); // uma vez só

	// O sorteio não é o do jogo: sem vestígios, a partida é idêntica
	{
		Settings off = quick();

		off.relics = false;

		Chat same(off, clean_directory("vestigios-desligados"));

		CHECK(adv_state_hash(&same.game()) == luck);
		for (const char *text : { "não", "casa", "sair", "casa" })
			CHECK(!in(same.say("bia", text), "inscrição"));
		CHECK(adv_state_hash(&same.game()) == adv_state_hash(&c.game()));
		CHECK(in(same.say("bia", "!epitafio oi"), "desligadas"));
	}

	// Rejeitar uma já aprovada, e bloquear quem escreveu
	CHECK(in(c.boss("!rejeitar " + code), "apagada"));
	c.fall("bia");
	c.say("bia", "!epitafio adeus");
	c.say("caio", "sim"); // volta à vida
	CHECK(in(c.say("bia", "!epitafio tarde demais"), "depois de um desastre"));
	CHECK(c.memory().pending().size() == 2);
	c.boss("!bloquear bia");
	CHECK(c.memory().pending().size() == 1);

	// Mensagem apagada no chat leva a inscrição junto
	Chat d(quick(), clean_directory("vestigios-apagados"));

	d.fall();
	d.say("ana", "!epitafio uma ofensa");
	CHECK(d.memory().pending().size() == 1);
	d.session->message_deleted(d.now, "m" + std::to_string(d.count));
	CHECK(d.memory().pending().empty());
	d.boss("!epitafio o streamer não espera");
	CHECK(d.memory().pending().empty() && d.memory().relic(1, 1));
	d.boss("!vestigios");
	CHECK(!d.session->settings().relics);
	d.session->close();
	d.session.reset();

	Chat e(quick(), fs::current_path() / "memoria-vestigios-apagados"); // o que o chat mudou fica

	CHECK(!e.session->settings().relics && e.memory().relic(1, 1));
}

// ---- campanhas ----------------------------------------------------------------

void run_campaigns()
{
	const fs::path dir = clean_directory("campanhas");
	std::uint64_t first;

	{
		Chat c(quick(), dir);

		c.say("ana", "não");
		c.say("ana", "casa");
		first = adv_state_hash(&c.game());
		CHECK(in(c.boss("!campanha"), "Campanha: Principal."));
		CHECK(!in(c.say("ana", "!campanha nova Bagunça"), "Bagunça")); // não é o streamer
		CHECK(in(c.boss("!campanha nova Terça à noite"), "Campanha: Terça à noite."));
		CHECK(c.session->campaign().id == 1 && c.session->expedition().number() == 1);
		CHECK(c.memory().progress().awards().empty());
		CHECK(in(c.boss("!campanha nova terca a noite"), "Já existe"));
		CHECK(in(c.boss("!campanha nada disso"), "Não há campanha"));
		c.say("bia", "sim");
		CHECK(in(c.boss("!campanha principal"), "retomada, com 2 ações"));
		CHECK(adv_state_hash(&c.game()) == first && c.memory().people().count("id-ana"));
		CHECK(!c.memory().people().count("id-bia"));
		CHECK(in(c.boss("!campanha terca a noite"), "retomada, com 1 ação"));
	}
	{
		Chat c(quick(), dir); // a última usada

		CHECK(c.session->campaign().name == "Terça à noite" && in(c.opening, "retomada"));
		CHECK(in(c.opening, "Até aqui: 1 ação"));
		c.session->close();
	}
	{
		Chat c(quick(), dir, "PRINCIPAL");

		CHECK(c.session->campaign().id == 0 && adv_state_hash(&c.game()) == first);
	}
	{
		Chat c(quick(), dir, "Terceira", true);

		CHECK(c.session->campaign().id == 2 && c.session->campaigns().size() == 3);

		// Uma campanha que não abre não derruba a de agora
		std::ofstream(dir / "campanhas" / "campanha-01" / "expedicao-0001.jsonl", std::ios::app)
			<< "isto não é JSON\n{}\n";
		CHECK(in(c.boss("!campanha terca a noite"), "Voltamos à anterior"));
		CHECK(c.session->campaign().id == 2 && c.session->expedition().number() == 1);
		CHECK(in(c.say("ana", "não"), "estrada"));
	}
}

// ---- ser esquecido ------------------------------------------------------------

void run_forget()
{
	const fs::path dir = clean_directory("esquecer");
	std::uint64_t hash;
	std::string awards;

	{
		Chat c(quick(), dir);

		c.fall("Zuleica", { { "Zuleica", "!nota a nota da Zu" },
				    { "Zuleica", "!nome Cantinho da Zu" },
				    { "bia", "!nota a nota da bia" } });
		CHECK(in(everything(dir), "a nota da Zu") && in(everything(dir), "Cantinho da Zu"));
		c.say("Zuleica", "!epitafio palavras da Zu");
		c.boss("!aprovar tudo");
		c.say("bia", "não");
		c.boss("!campanha nova Outra");
		c.say("Zuleica", "não");
		c.boss("!campanha principal");
		c.boss("!reiniciar");
		c.say("Zuleica", "não");
		c.say("bia", "casa");
		c.boss("!modo democracia");
		c.say("Zuleica", "norte"); // no meio de uma votação
		hash = adv_state_hash(&c.game());

		CHECK(in(everything(dir), "id-Zuleica") && in(everything(dir), "da Zu"));
		CHECK(in(c.say("Zuleica", "!esquecer"), "Não tem volta"));
		CHECK(in(everything(dir), "id-Zuleica")); // ainda não
		CHECK(in(c.say("Zuleica", "!esquecer"), "Pronto"));

		// De todas as campanhas, de todos os arquivos: o nome, o identificador e o que escreveu
		CHECK(!in(everything(dir), "Zuleica") && !in(everything(dir), "da Zu"));
		CHECK(in(everything(dir), "a nota da bia") && in(everything(dir), "id-bia"));
		CHECK(adv_state_hash(&c.game()) == hash && !c.memory().relic(1, 1));
		CHECK(c.memory().diary().dump().find("Zuleica") == std::string::npos);
		c.session->tick(c.now += 200'000);
		CHECK(!in(everything(dir), "Zuleica")); // nem pela votação que estava aberta
		c.say("bia", "!apurar");
		awards = c.memory().achievements().dump();
	}
	{
		Chat c(quick(), dir); // o registro reescrito ainda se repete, linha por linha

		CHECK(!in(c.log, "mudaram") && !in(c.log, "ficou de fora"));
		CHECK(c.memory().achievements().dump() == awards);

		// O streamer, por outra pessoa. E quem volta a falar é gente nova.
		CHECK(in(c.boss("!esquecer ninguem"), "Não encontrei"));
		c.boss("!esquecer bia");
		CHECK(in(c.boss("!esquecer @BIA"), "Pronto"));
		CHECK(!in(everything(dir), "id-bia") && !in(everything(dir), "da bia"));
		c.say("bia", "norte");
		c.boss("!apurar");
		CHECK(in(everything(dir), "id-bia"));
		CHECK(!in(c.say("ana", "!esquecer dono"), "dono"));
	}
	{
		// O programa morreu depois de aceitar o pedido, e antes de reescrever
		json state = json::parse(read_file(dir / "sessao.json"));

		CHECK(in(everything(dir), "id-bia"));
		state["esquecer"] = { "id-bia" };
		replace_file(dir / "sessao.json", state.dump());

		Chat c(quick(), dir);

		CHECK(!in(everything(dir), "id-bia"));
	}
	{
		// Um registro estragado não protege os outros, e o pedido continua de pé
		const fs::path broken = dir / "campanhas" / "campanha-01" / "expedicao-0001.jsonl";

		{
			Chat c(quick(), dir, "outra");

			c.say("caio", "casa");
			c.boss("!apurar");
		}
		std::string kept = read_file(broken);

		replace_file(broken, kept + "estragada\n");

		Chat c(quick(), dir, "principal");

		c.say("caio", "norte");
		c.boss("!apurar");
		c.say("caio", "!esquecer");
		CHECK(in(c.say("caio", "!esquecer"), "não pôde ser mudado"));
		CHECK(!in(read_file(dir / "expedicao-0002.jsonl"), "caio") && in(read_file(broken), "caio"));
		CHECK(in(c.say("dora", "!resumo"), "Até aqui")); // e a partida segue
		c.session.reset();
		replace_file(broken, kept);

		Chat again(quick(), dir);

		CHECK(!in(read_file(broken), "caio") && !in(read_file(dir / "sessao.json"), "caio"));
	}
}

// dias_de_nomes: os nomes antigos saem, o resto da história fica
void run_names()
{
	const fs::path dir = clean_directory("nomes");
	json before;

	{
		Chat c(quick(), dir);

		c.fall("ana", { { "ana", "!nota cuidado com o escuro" } });
		c.say("ana", "não");
		c.boss("!reiniciar");
		c.say("bia", "não");
		before = c.memory().summaries();
	}

	Settings settings = quick();
	auto open_after = [&](int days) {
		Session::Hooks hooks;

		hooks.sync = false;
		hooks.seed = [] { return 3u; };
		hooks.wall = [=] { return 1'700'000'000 + std::int64_t{ days } * 86'400; };

		Session s(settings, dir, hooks);

		s.start(0);
		return s.memory().summaries();
	};

	open_after(4000);
	CHECK(in(everything(dir), "id-ana")); // desligado
	settings.keep_names_days = 30;
	open_after(20);
	CHECK(in(everything(dir), "id-ana"));

	const json after = open_after(40);

	CHECK(!in(everything(dir), "id-ana") && !in(everything(dir), "\"ana\""));
	CHECK(in(everything(dir), "cuidado com o escuro"));
	CHECK(in(everything(dir), "id-bia")); // a última pode continuar
	CHECK(after[0] == before[0]);
	open_after(50); // outra vez não muda nada
	CHECK(in(everything(dir), "anonimo-1-1") && !in(everything(dir), "anonimo-1-9"));
}

// ---- anúncios -----------------------------------------------------------------

void run_announcements()
{
	const fs::path dir = clean_directory("anuncios");
	Settings settings;

	settings.round = 10'000;
	{
		Chat c(settings, dir);
		auto vote = [&](const std::string &text) {
			std::string said;

			for (const char *user : { "ana", "bia", "caio" })
				c.session->message(c.now += 100, { "m" + std::to_string(++c.count), std::string("id-") + user,
								   user, user, text, Role::everyone, {} });
			c.session->tick(c.now += 11'000);
			return c.output();
		};

		CHECK(!in(vote("não"), "🏆")); // a primeira de cada um é discreta
		CHECK(c.awards("primeiros-passos") == 1);
		CHECK(in(c.say("ana", "!conquistas"), "ana: 1 conquista: Primeiros passos."));
		CHECK(in(c.say("dora", "!conquistas"), "nenhuma conquista"));
		c.boss("!bloquear caio");
		vote("casa");

		const std::string said = vote("xazzu");

		CHECK(in(said, "🏆 Conquista da expedição: Com licença. Entrar na caverna pela primeira vez."));
		CHECK(said.find("🏆") > said.find("xazzu")); // depois do texto que a mostra

		// Forçar não dá conquista; desfazer não tira
		c.boss("!desfazer 1");
		CHECK(c.awards("com-licenca") == 1);
		CHECK(!in(vote("xazzu"), "Com licença")); // nem de novo
		c.boss("!forcar xazzu");

		std::string recap = c.say("ana", "!resumo");

		CHECK(in(recap, "Até aqui: ") && in(recap, "Últimas ações: ") && in(recap, "xazzu"));
		CHECK(in(c.say("ana", "!resumo 7"), "Não há expedição nº 7"));
		CHECK(in(c.say("ana", "!resumo x"), "Exemplo"));
	}

	// Regras novas valem para o que já aconteceu, e o arquivo errado é dito com o nome dele
	replace_file(dir / "conquistas.json", R"([
		{ "id": "sair-de-casa", "nome": "Turista", "tipo": "coletiva", "texto": "Conhecer dois lugares.",
		  "quando": { "fato": "lugar", "novo": true }, "vezes": 2 } ])");
	{
		Chat c(settings, dir);

		CHECK(in(c.opening, "Turista") && c.awards("sair-de-casa") == 1);
		CHECK(!in(c.opening, "Com licença"));
	}
	{
		Chat c(settings, dir);

		CHECK(!in(c.opening, "🏆")); // já anunciada
	}
	replace_file(dir / "conquistas.json", R"([{ "id": "com-licenca", "vezes": 0 }])");
	try {
		Chat c(settings, dir);

		CHECK(false);
	} catch (const RuleError &e) {
		CHECK(in(e.what(), "conquistas.json") && in(e.what(), "com-licenca"));
	}
	fs::remove(dir / "conquistas.json");
	settings.achievements = false;
	{
		Chat c(settings, dir, "", true);

		for (const char *text : { "não", "casa", "xazzu" })
			CHECK(!in(c.boss(std::string("!forcar ") + text), "🏆"));
	}
}

// ---- tudo sai do registro -----------------------------------------------------

// O diário, as conquistas e os vestígios são os mesmos com a sessão viva, ao reabrir, e sem as
// linhas que guardam as próprias conquistas
void run_journal()
{
	const char *const things[] = {
		"norte", "sul", "leste", "oeste", "casa", "xazzu", "descer", "subir", "pegar lâmpada", "acender lâmpada",
		"pegar chaves", "abrir grade", "inventário", "olhar", "sim", "não", "pegar gaiola", "entrar", "sair",
		"pontos", "!nota olha isto", "!marcar perigo", "!epitafio era por aqui", "!epitafio fui",
	};
	const char *const orders[] = { "!desfazer 1", "!desfazer 3", "!aprovar tudo", "!reiniciar", "!modo direto",
				       "!modo democracia", "!apurar", "!forcar olhar", "!forcar oeste", "!modo sorteio" };

	for (unsigned seed = 1; seed <= 12; ++seed) {
		const fs::path dir = clean_directory("registro");
		std::minstd_rand random(seed);
		Settings settings;
		json diary, summaries, achievements, relics;

		settings.relics = true;
		settings.round = 12'000;
		settings.restart = Restart::automatic;
		{
			Chat c(settings, dir);

			c.seed = seed;
			for (int i = 0; i < 400; ++i) {
				const std::string user = std::string("p") + static_cast<char>('0' + random() % 6);

				if (random() % 12 == 0)
					c.boss(orders[random() % std::size(orders)]);
				else
					c.say(user, things[random() % std::size(things)]);
			}
			diary = c.memory().diary();
			summaries = c.memory().summaries();
			achievements = c.memory().achievements();
			relics = c.memory().inscriptions();
			CHECK(!achievements["obtidas"].empty());
		}

		// Sem as conquistas gravadas, a conta chega às mesmas. A ordem entre as de uma mesma
		// ação é a única coisa que pode mudar.
		auto held = [](const json &a) {
			std::map<std::string, std::pair<json, json>> all;

			for (const auto &o : a["obtidas"])
				all[o["id"]] = { o["quantas"], o["expedicao"] };
			return all;
		};

		{
			Chat c(settings, dir);

			CHECK(c.memory().diary() == diary && c.memory().summaries() == summaries);
			CHECK(c.memory().achievements() == achievements && c.memory().inscriptions() == relics);
		}
		for (const auto &entry : fs::directory_iterator(dir)) {
			if (entry.path().extension() != ".jsonl")
				continue;

			std::ifstream file(entry.path(), std::ios::binary);
			std::string kept;

			for (std::string line; std::getline(file, line);)
				if (json::parse(line)["t"] != "conquista")
					kept += line + "\n";
			file.close();
			replace_file(entry.path(), kept);
		}

		Chat c(settings, dir);

		CHECK(held(c.memory().achievements()) == held(achievements));
	}
}

// ---- dicas --------------------------------------------------------------------

// Cada dica com o que a dá, e com o que falta para dar
void run_hint_rules()
{
	const std::vector<int> none, keys = { KEYS }, rod = { ROD }, bird = { BIRD }, snake = { SNAKE },
			       pyramid = { PYRAMID };
	auto given = [](const HintView &v) {
		const Hint *h = hint_for(v);

		return std::string(h ? h->id : "");
	};
	const int grate = hint_spot(8, 0), cage = hint_spot(13, 0), hall = hint_spot(19, 0),
		  maze = hint_spot(42, 0), plover = hint_spot(100, 0), end = hint_spot(108, 0);

	CHECK(given({ grate, 4, none, none, none, 0 }) == "grade");
	CHECK(given({ grate, 3, none, none, none, 0 }).empty() && given({ grate, 9, none, none, none, 1 }).empty());
	CHECK(given({ grate, 9, none, keys, none, 0 }).empty() && given({ grate, 9, keys, none, none, 0 }).empty());

	CHECK(given({ cage, 5, bird, rod, none, 0 }) == "passarinho");
	CHECK(given({ cage, 4, bird, rod, none, 0 }).empty() && given({ cage, 9, bird, none, none, 0 }).empty());
	CHECK(given({ cage, 9, none, rod, none, 0 }).empty());

	CHECK(given({ hall, 8, snake, none, none, 0 }) == "cobra");
	CHECK(given({ hall, 7, snake, none, none, 0 }).empty() && given({ hall, 9, none, none, none, 0 }).empty());
	CHECK(given({ hall, 9, snake, bird, none, 0 }).empty());

	CHECK(given({ maze, 25, none, none, none, 0 }) == "labirinto");
	CHECK(given({ maze, 24, none, none, none, 0 }).empty());
	CHECK(hint_spot(46, maze) == maze && !hint_spot(46, 0) && !hint_spot(46, grate));

	CHECK(hint_spot(99, 0) == plover && hint_spot(101, 0) == plover);
	CHECK(given({ plover, 25, none, none, none, 0 }) == "tarambola");
	CHECK(given({ plover, 24, none, none, none, 0 }).empty() && given({ plover, 99, none, none, pyramid, 0 }).empty());

	CHECK(given({ end, 20, none, none, none, 0 }) == "fim-da-picada");
	CHECK(given({ end, 19, none, none, none, 0 }).empty());

	for (const Hint &h : all_hints())
		CHECK(question_of(h).ends_with("?") && !answer_of(h).empty());
}

void run_hints()
{
	const fs::path dir = clean_directory("dicas");
	const std::string ask = "Você está tentando entrar na caverna?", hint = "Dica: A grade é muito sólida";
	Settings settings = quick();

	run_hint_rules();
	settings.hints = true;
	{
		Chat c(settings, dir);

		c.say("ana", "não");
		CHECK(in(c.say("ana", "!dica"), "Nenhuma dica agora"));
		for (const char *way : { "sul", "sul", "sul" })
			c.say("ana", way);
		for (int i = 0; i < 3; ++i)
			CHECK(!in(c.say("ana", "olhar"), ask));
		CHECK(in(c.say("ana", "olhar"), ask + " !dica"));
		CHECK(!in(c.say("ana", "olhar"), ask)); // uma vez só

		const std::uint64_t hash = adv_state_hash(&c.game());

		CHECK(in(c.say("bia", "!dica"), hint) && in(c.say("ana", "!dica"), hint));
		CHECK(adv_state_hash(&c.game()) == hash); // o jogo não fica sabendo
		CHECK(c.session->history().hinted().count("grade"));

		const json diary = c.memory().diary();
		int told = 0;

		for (const auto &step : diary["passos"])
			told += step["tipo"] == "dica" && step["quem"] == json::array({ "bia" });
		CHECK(told == 1); // só a primeira entra no diário

		c.boss("!desfazer 3"); // volta também a conta
		CHECK(in(c.say("ana", "!dica"), "Nenhuma dica agora"));
		c.say("ana", "norte");
		c.say("ana", "sul");
		CHECK(!c.session->history().now().hint());
	}
	{
		Chat c(settings, dir); // reaberta: a dica continua dada, e a conta é a mesma

		CHECK(c.session->history().hinted().count("grade"));
		for (int i = 0; i < 6; ++i)
			CHECK(!in(c.say("ana", "olhar"), ask));
		CHECK(in(c.say("ana", "!dica"), hint));
		c.boss("!dicas");
		CHECK(in(c.say("ana", "!dica"), "desligadas"));
	}
	{
		Chat c(settings, dir); // o que o streamer mudou no chat fica

		CHECK(!c.session->settings().hints);
		c.boss("!reiniciar");
		c.boss("!reiniciar");
		CHECK(c.session->history().hinted().empty());
	}

	Chat off(quick(), clean_directory("dicas-desligadas")); // o padrão

	off.say("ana", "não");
	for (const char *way : { "sul", "sul", "sul", "olhar", "olhar", "olhar", "olhar", "olhar" })
		CHECK(!in(off.say("ana", way), ask));
	CHECK(in(off.boss("!dicas"), ask)); // ligou quando já fazia falta
}

} // namespace

int main(int argc, char **argv)
{
	const std::string test = argc > 1 ? argv[1] : "";

	if (test == "vestigios")
		run_relics();
	else if (test == "campanhas")
		run_campaigns();
	else if (test == "esquecer")
		run_forget();
	else if (test == "nomes")
		run_names();
	else if (test == "anuncios")
		run_announcements();
	else if (test == "registro")
		run_journal();
	else if (test == "dicas")
		run_hints();
	else
		return 2;
	return failures != 0;
}
