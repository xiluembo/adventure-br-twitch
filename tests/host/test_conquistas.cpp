// Cada conquista de data/conquistas.json, com um caso que a concede e outro que chega perto. Quem
// responde é o motor de verdade: só a cena é montada à mão.
// Uso: test_conquistas <regras | arquivo | vitoria partida-350.txt>
#include <cstdio>
#include <functional>
#include <map>
#include <sstream>

#include "advent/host/memory.hpp"
#include "advent/text_pt_BR.h"
#include "advent/world.h"

using namespace advent;
using nlohmann::json;

namespace {

int failures;
std::string testing;

#define CHECK(cond)                                                                            \
	do {                                                                                   \
		if (!(cond)) {                                                                 \
			std::printf("%s:%d: %s: falhou: %s\n", __FILE__, __LINE__, testing.c_str(), \
				    #cond);                                                    \
			++failures;                                                            \
		}                                                                              \
	} while (0)

using Votes = std::vector<std::pair<std::string, std::string>>; // na ordem em que votaram

// Uma mesa de jogo: o motor, o que a campanha lembra, e as linhas que iriam para o registro
struct Table {
	adv_game game{};
	Memory memory{ Rules::make() };
	int number = 0;
	bool raw = false; // aceita até o que o jogo não conhece

	explicit Table(std::uint32_t seed = 1, const std::string &first = "não") { begin(seed, first); }

	void begin(std::uint32_t seed = 1, const std::string &first = "não")
	{
		step(Step::Kind::began, "", { { "t", "inicio" }, { "expedicao", ++number } },
		     [&](const adv_out &out) {
			     adv_init(&game);
			     adv_setup(&game, ADV_RULES_FIXED, seed);
			     adv_start(&game, &out, 0);
		     });
		act(first);
	}

	void step(Step::Kind kind, const std::string &label, const json &line,
		  const std::function<void(const adv_out &)> &run)
	{
		static const adv_language language = { "pt_BR", &adv_text_pt_BR, &adv_lexicon_pt_BR };
		Reply reply;
		const adv_out out = {
			[](void *ctx, const adv_speech *speech) {
				adv_language_render(
					&language, nullptr, speech,
					[](void *to, const char *s, std::size_t n) {
						static_cast<Reply *>(to)->text.append(s, n);
					},
					ctx);
			},
			[](void *ctx, const adv_event *e) {
				static_cast<Reply *>(ctx)->events.push_back(*e);
			},
			&reply
		};

		run(out);
		memory.step({ kind, label, reply, game, 0, &line });
	}

	// A mais votada é text. Sem votos, três pessoas votam nela.
	void act(const std::string &text, Votes votes = {}, const std::string &origin = "votacao",
		 const json &switched = nullptr)
	{
		const auto intent = understand(text, static_cast<adv_pending>(game.pending), game.fixes);
		json line = { { "t", "entrada" }, { "origem", origin }, { "quem", json::array() } };

		if (!intent && raw) { // o que a sessão barraria
			adv_heard heard;

			adv_hear(&adv_lexicon_pt_BR, static_cast<adv_pending>(game.pending), text.c_str(), &heard);
			step(Step::Kind::played, "", line,
			     [&](const adv_out &out) { adv_submit(&game, &out, heard.line); });
			return;
		}
		if (!intent) {
			std::printf("%s: não entendi \"%s\"\n", testing.c_str(), text.c_str());
			++failures;
			return;
		}
		if (votes.empty())
			votes = { { "ana", text }, { "bia", text }, { "caio", text } };
		for (const auto &[user, choice] : votes) {
			const auto i = understand(choice, static_cast<adv_pending>(game.pending), game.fixes);

			line["votos"][user] = i ? i->label : choice;
			if (choice == text)
				line["quem"].push_back(user);
		}
		if (origin != "votacao" && origin != "desempate")
			line.erase("votos");
		if (!switched.is_null())
			line["trocas"] = switched;
		step(Step::Kind::played, intent->label, line,
		     [&](const adv_out &out) { adv_submit(&game, &out, intent->line.c_str()); });
	}
	void times(int n, const std::string &text, const Votes &votes = {})
	{
		for (int i = 0; i < n; ++i)
			act(text, votes);
	}
	void note(json line)
	{
		step(Step::Kind::noted, "", line, [](const adv_out &) {});
	}
	void undo(std::size_t n) // só o que a memória vê
	{
		Reply reply;
		const json line = { { "t", "desfazer" } };

		memory.step({ Step::Kind::undone, "", reply, game, n, &line });
	}

	// Muda a cena, e olha em volta
	void at(int loc, const std::vector<int> &carried = {})
	{
		game.loc = game.newloc = game.oldloc = game.oldloc2 = loc;
		for (int i : carried) {
			game.holding += game.place[i] != -1;
			game.place[i] = -1;
			game.fixed[i] = 0;
			if (i >= FIRST_TREASURE)
				game.prop[i] = 0;
		}
		act("olhar", { { "zeca", "olhar" } }, "forcado");
	}
	void light()
	{
		game.prop[LAMP] = 1;
		game.holding += game.place[LAMP] != -1;
		game.place[LAMP] = -1;
	}
	void bridge(bool bear) // paga, e com a luz acesa
	{
		light();
		at(117, bear ? std::vector<int>{ BEAR } : std::vector<int>{});
		game.prop[TROLL] = game.place[TROLL] = game.fixed[TROLL] = 0; // pago, saiu da frente
		if (bear)
			game.prop[BEAR] = 2;
	}
	void home(int count) // tantos tesouros já na casa
	{
		for (int i = 0; i < count; ++i) {
			game.place[FIRST_TREASURE + i] = 3;
			game.fixed[FIRST_TREASURE + i] = 0;
			game.prop[FIRST_TREASURE + i] = 0;
		}
	}

	bool has(const std::string &rule, const std::string &user = "") const
	{
		return memory.progress().has(rule, user);
	}
};

// 24 lugares da caverna em que se para: com o do começo, 25. Outros só levam adiante.
std::vector<int> stops()
{
	std::vector<int> all;

	for (int loc = 9; all.size() < 24; ++loc)
		if (adv_cond[loc] != 2)
			all.push_back(loc);
	return all;
}

struct Case {
	std::function<void(Table &)> right, near;
	std::string user; // quem ganha, nas individuais
};

const std::map<std::string, Case> &cases()
{
	static const std::map<std::string, Case> all = {
	{ "confia-em-mim", {
		[](Table &t) { t.act("casa", { { "ana", "casa" } }); },
		[](Table &t) {
			t.act("casa", { { "ana", "casa" }, { "bia", "casa" } }); // duas pessoas
			t.act("sair", { { "ana", "sair" } });                       // sozinha, mas nada novo
		}, "ana" } },
	{ "democracia-funciona", {
		[](Table &t) { t.bridge(true); t.act("atravessar"); CHECK(t.memory.fall().has_value()); },
		[](Table &t) {
			t.bridge(true);
			t.act("atravessar", { { "ana", "atravessar" }, { "bia", "atravessar" }, { "caio", "olhar" } });
			CHECK(t.has("peso-maximo"));
		}, "" } },
	{ "ja-estivemos-aqui", {
		[](Table &t) {
			for (int i = 0; i < 3; ++i) {
				CHECK(!t.has("ja-estivemos-aqui"));
				t.act("depressão");
				t.act("inventário"); // não é passagem
				t.act("norte");
				t.act("casa");
			}
		},
		[](Table &t) {
			for (int i = 0; i < 12; ++i) // vai e vem não é um círculo
				t.act(i % 2 ? "oeste" : "leste");
			for (int i = 0; i < 2; ++i) {
				t.act("depressão");
				t.act("norte");
				t.act("casa");
			}
			t.act("leste");
			t.act("oeste");
			t.act("depressão");
			t.act("norte");
			t.act("casa");
		}, "" } },
	{ "cartografo", {
		[](Table &t) {
			t.light();
			for (int loc : stops()) {
				CHECK(!t.has("cartografo", "ana"));
				t.game.loc = t.game.newloc = loc;
				t.game.visited[loc] = 0;
				t.act("olhar");
			}
		},
		[](Table &t) {
			t.light();
			for (int loc : stops()) {
				t.game.loc = t.game.newloc = loc == stops().back() ? 9 : loc; // repetido
				t.act("olhar", { { "ana", "olhar" }, { "bia", "olhar" }, { "dora", "norte" } });
			}
			CHECK(!t.has("cartografo", "dora"));
		}, "ana" } },
	{ "prometeu-e-cumpriu", {
		[](Table &t) {
			t.light();
			t.game.loc = t.game.newloc = 18;
			t.act("olhar");
			CHECK(!t.has("prometeu-e-cumpriu", "bia"));
		},
		[](Table &t) {
			t.light();
			t.game.loc = t.game.newloc = 18;
			t.act("olhar", { { "ana", "olhar" }, { "bia", "olhar" } }); // só duas pessoas
			t.act("olhar");                                              // já conhecido
		}, "ana" } },
	{ "medo-do-escuro", {
		[](Table &t) { t.times(38, "olhar"); CHECK(!t.has("medo-do-escuro")); t.act("olhar"); },
		[](Table &t) {
			t.times(38, "olhar");
			t.at(11);
			t.act("olhar");
			t.at(1);
			t.times(39, "olhar");
		}, "" } },
	{ "isso-estava-escrito", {
		[](Table &t) { t.light(); t.at(11); t.act("xazzu"); },
		[](Table &t) {
			t.at(3);
			t.act("dizer xazzu"); // funciona, mas ninguém tinha lido
			t.at(3);
			t.act("xazzu");
			t.at(1);
			t.light();
			t.at(11); // agora leram
			t.at(1);
			t.act("xazzu"); // e aqui não faz nada
		}, "" } },
	{ "de-novo-nao", {
		[](Table &t) {
			for (int i = 0; i < 2; ++i) {
				CHECK(!t.has("de-novo-nao"));
				t.bridge(true);
				t.act("atravessar");
				if (!i)
					t.begin();
			}
		},
		[](Table &t) {
			t.bridge(true);
			t.act("atravessar");
			t.begin(); // uma expedição sem mortes no meio
			t.begin();
			t.bridge(true);
			t.act("atravessar");
		}, "" } },

	{ "com-licenca", {
		[](Table &t) { t.game.prop[GRATE] = 1; t.at(8); t.act("descer"); CHECK(t.game.loc == 9); },
		[](Table &t) { t.at(8); t.act("descer"); }, "" } }, // a grade está trancada
	{ "faca-se-a-luz", {
		[](Table &t) { t.at(11, { LAMP }); t.act("acender lâmpada"); },
		[](Table &t) {
			t.at(1, { LAMP });
			t.act("acender lâmpada"); // de dia
			t.at(11);
			t.act("acender lâmpada"); // já estava acesa
		}, "" } },
	{ "passarinho-valente", {
		[](Table &t) {
			t.light(); t.at(19, { BIRD, CAGE }); t.game.prop[BIRD] = 1;
			t.act("largar passarinho");
		},
		[](Table &t) {
			t.light(); t.at(18, { BIRD, CAGE }); t.game.prop[BIRD] = 1;
			t.act("largar passarinho"); // sem cobra
			t.at(19);
		}, "" } },
	{ "de-maos-vazias", {
		[](Table &t) { t.light(); t.at(119); t.act("matar dragão"); t.act("sim"); },
		[](Table &t) { t.light(); t.at(119); t.act("matar dragão"); t.act("não"); }, "" } },
	{ "pedagio", {
		[](Table &t) { t.bridge(false); t.act("atravessar"); CHECK(t.game.loc == 122); },
		[](Table &t) {
			t.bridge(false);
			t.at(122); // chegou lá sem atravessar
			t.act("atravessar");
			CHECK(t.game.loc == 117);
		}, "" } },
	{ "amigo-urso", {
		[](Table &t) {
			t.light(); t.at(130); t.game.prop[BEAR] = 1; t.game.fixed[BEAR] = 0;
			t.act("pegar urso");
		},
		[](Table &t) { t.light(); t.at(130); t.act("pegar urso"); }, "" } }, // ainda acorrentado
	{ "jardineiro", {
		[](Table &t) {
			t.light(); t.at(25, { BOTTLE, WATER }); t.game.prop[BOTTLE] = 0; t.game.prop[PLANT] = 2;
			t.act("regar planta");
			CHECK(t.game.prop[PLANT] == 4);
		},
		[](Table &t) {
			t.light(); t.at(25, { BOTTLE, WATER }); t.game.prop[BOTTLE] = 0;
			t.act("regar planta");
			CHECK(t.game.prop[PLANT] == 2);
		}, "" } },
	{ "primeira-pepita", {
		[](Table &t) { t.at(3, { NUGGET }); t.act("largar pepita"); },
		[](Table &t) { t.at(1, { NUGGET }); t.act("largar pepita"); }, "" } },
	{ "colecionador", {
		[](Table &t) { t.home(4); t.at(3, { PEARL }); t.act("largar pérola"); },
		[](Table &t) { t.home(3); t.at(3, { PEARL }); t.act("largar pérola"); }, "" } },
	{ "nada-ficou-para-tras", {
		[](Table &t) { t.home(15); t.at(3, { PEARL }); t.act("largar pérola"); },
		[](Table &t) { t.home(14); t.at(3, { PEARL }); t.act("largar pérola"); }, "" } },
	{ "hora-de-fechar", {
		[](Table &t) { t.light(); t.at(18); t.game.tally = 0; t.game.clock1 = 1; t.act("olhar"); },
		[](Table &t) { t.light(); t.at(18); t.game.tally = 0; t.game.clock1 = 9; t.act("olhar"); }, "" } },
	{ "por-do-sol", {
		[](Table &t) {
			t.at(116); t.game.closed = t.game.closing = 1; t.game.prop[ROD2] = 0;
			t.game.place[ROD2] = 115;
			t.act("explodir");
		},
		[](Table &t) {
			t.at(115); t.game.closed = t.game.closing = 1; t.game.prop[ROD2] = 0;
			t.game.place[ROD2] = 116;
			t.act("explodir");
			CHECK(t.game.pending == ADV_OVER);
		}, "" } },

	{ "olha-o-degrau", {
		[](Table &t) {
			for (int i = 0; i < 60 && t.game.pending == ADV_WAIT_COMMAND; ++i) {
				t.game.loc = t.game.newloc = 11;
				t.act("oeste");
			}
		},
		[](Table &t) {
			t.light();
			for (int i = 0; i < 60; ++i) {
				t.game.loc = t.game.newloc = 11;
				t.act("oeste");
			}
		}, "" } },
	{ "mira-de-anao", {
		[](Table &t) {
			t.light();
			for (int i = 0; i < 300 && t.game.pending == ADV_WAIT_COMMAND; ++i) {
				t.game.dflag = 4;
				t.game.loc = t.game.newloc = 18;
				for (int d = 1; d <= 5; ++d)
					t.game.dloc[d] = t.game.odloc[d] = 18, t.game.dseen[d] = 1;
				t.act("olhar");
			}
		},
		[](Table &t) {
			t.light();
			t.game.dflag = 1; // o primeiro anão só joga o machado
			t.game.loc = t.game.newloc = 18;
			for (int i = 0; i < 200 && t.game.dflag == 1; ++i)
				t.act("olhar");
			CHECK(t.game.dflag == 2 && t.game.pending == ADV_WAIT_COMMAND);
		}, "" } },
	{ "peso-maximo", {
		[](Table &t) { t.bridge(true); t.act("atravessar"); },
		[](Table &t) { t.bridge(false); t.act("atravessar"); }, "" } },
	{ "tesouro-alheio", {
		[](Table &t) {
			t.light();
			t.at(18, { NUGGET });
			for (int i = 0; i < 200 && t.game.place[NUGGET] == -1; ++i) {
				t.game.dflag = 2;
				t.game.loc = t.game.newloc = 18;
				t.game.dloc[6] = t.game.odloc[6] = 18, t.game.dseen[6] = 1;
				t.act("olhar");
			}
		},
		[](Table &t) {
			t.light();
			t.at(18, { NUGGET });
			t.act("largar pepita"); // saiu das mãos, mas não foi o pirata
		}, "" } },
	{ "delicadeza", {
		[](Table &t) { t.light(); t.at(97, { VASE }); t.act("largar vaso"); },
		[](Table &t) {
			t.light(); t.game.place[PILLOW] = 97; t.at(97, { VASE }); t.act("largar vaso");
			CHECK(t.game.prop[VASE] == 0);
		}, "" } },
	{ "sem-pilha", {
		[](Table &t) { t.light(); t.at(18); t.game.limit = 1; t.act("olhar"); },
		[](Table &t) { t.light(); t.at(18); t.game.limit = 20; t.act("olhar"); }, "" } }, // só fraca
	{ "fumaca-laranja", {
		[](Table &t) { t.bridge(true); t.act("atravessar"); t.act("sim"); },
		[](Table &t) { t.bridge(true); t.act("atravessar"); t.act("não"); }, "" } },
	{ "expedicao-relampago", {
		[](Table &t) { t.bridge(true); t.times(25, "olhar"); t.act("atravessar"); t.act("não"); },
		[](Table &t) {
			t.bridge(true); t.times(26, "olhar"); t.act("atravessar"); t.act("não");
			CHECK(t.game.pending == ADV_OVER);
			t.begin();
			t.act("desistir"); // acabou logo, mas não foi um desastre
			t.act("sim");
		}, "" } },

	{ "primeiros-passos", {
		[](Table &t) { t.act("olhar", { { "bia", "olhar" }, { "caio", "olhar" }, { "dora", "norte" } }); },
		[](Table &t) {
			t.act("olhar", { { "dora", "olhar" } }, "forcado");
			t.act("olhar", { { "dora", "olhar" } }, "direto"); // não foi um voto
		}, "dora" } },
	{ "voz-do-povo", {
		[](Table &t) {
			const Votes won = { { "bia", "olhar" }, { "dora", "olhar" }, { "caio", "norte" } };

			t.times(5, "olhar", won);
			t.act("olhar"); // sem dora: nem conta, nem zera
			t.times(4, "olhar", won);
			CHECK(!t.has("voz-do-povo", "dora"));
			t.act("olhar", won);
		},
		[](Table &t) {
			const Votes won = { { "bia", "olhar" }, { "dora", "olhar" }, { "caio", "norte" } };

			t.times(9, "olhar", won);
			t.act("olhar", { { "ana", "olhar" }, { "bia", "olhar" }, { "dora", "norte" } });
			t.times(9, "olhar", won);
			t.times(9, "olhar", { { "bia", "olhar" }, { "dora", "olhar" } }); // só duas pessoas
		}, "dora" } },
	{ "do-contra", {
		[](Table &t) {
			t.times(10, "olhar", { { "ana", "olhar" }, { "bia", "olhar" }, { "dora", "norte" } });
		},
		[](Table &t) {
			const Votes lost = { { "ana", "olhar" }, { "bia", "olhar" }, { "dora", "norte" } };

			t.times(9, "olhar", lost);
			t.act("olhar", { { "ana", "olhar" }, { "bia", "olhar" }, { "dora", "olhar" } });
			t.times(9, "olhar", lost);
		}, "dora" } },
	{ "mudei-de-ideia", {
		[](Table &t) {
			t.act("olhar", { { "bia", "olhar" }, { "caio", "norte" }, { "dora", "olhar" } }, "votacao",
			      { { "dora", "norte" } });
			CHECK(!t.has("mudei-de-ideia", "bia"));
		},
		[](Table &t) {
			// trocou, mas do outro jeito seria um empate
			t.act("olhar", { { "bia", "olhar" }, { "caio", "norte" }, { "dora", "olhar" } }, "votacao",
			      { { "dora", "sul" } });
			// trocou, e a ação ganharia de qualquer jeito
			t.act("olhar",
			      { { "ana", "olhar" }, { "bia", "olhar" }, { "caio", "norte" }, { "dora", "olhar" } },
			      "votacao", { { "dora", "norte" } });
		}, "dora" } },
	{ "voto-de-minerva", {
		[](Table &t) {
			t.act("olhar", { { "bia", "olhar" }, { "caio", "norte" }, { "dora", "olhar" } });
			CHECK(!t.has("voto-de-minerva", "bia"));
		},
		[](Table &t) {
			t.act("olhar",
			      { { "ana", "olhar" }, { "bia", "olhar" }, { "caio", "norte" }, { "dora", "olhar" } });
			t.act("olhar", { { "bia", "olhar" }, { "caio", "olhar" }, { "dora", "olhar" } });
		}, "dora" } },
	{ "no-fio-da-navalha", {
		[](Table &t) {
			for (int i = 0; i < 3; ++i) {
				CHECK(!t.has("no-fio-da-navalha"));
				t.note({ { "t", "empate" } });
				t.act("olhar", { { "ana", "olhar" }, { "bia", "norte" } });
			}
		},
		[](Table &t) {
			for (int i = 0; i < 4; ++i) {
				t.note({ { "t", "empate" } });
				t.act("olhar", { { "ana", "olhar" }, { "bia", "norte" } });
				if (i == 1)
					t.act("olhar");
			}
		}, "" } },
	{ "fala-que-eu-te-escuto", {
		[](Table &t) { t.act("casa", { { "ana", "casa" } }, "sorteio"); },
		[](Table &t) {
			t.act("casa", { { "ana", "casa" } }, "rodizio");
			t.act("sair", { { "ana", "sair" } }, "sorteio"); // nada novo
		}, "ana" } },
	{ "veterano", {
		[](Table &t) {
			for (int i = 0; i < 4; ++i) {
				CHECK(!t.has("veterano", "ana"));
				t.begin();
			}
		},
		[](Table &t) {
			for (int i = 0; i < 3; ++i)
				t.begin();
			t.times(9, "olhar");
			t.note({ { "t", "inicio" } }); // outra coisa qualquer
		}, "ana" } },
	{ "memoria-boa", {
		[](Table &t) {
			for (int i = 0; i < 9; ++i)
				t.note({ { "t", "mapa" }, { "faz", "nota" }, { "lugar", 1 }, { "quem", "dora" } });
			CHECK(!t.has("memoria-boa", "dora"));
			t.begin(); // a conta continua
			t.note({ { "t", "mapa" }, { "faz", "nome" }, { "lugar", 1 }, { "quem", "dora" } });
		},
		[](Table &t) {
			const json name = { { "t", "mapa" }, { "faz", "nome" }, { "lugar", 1 }, { "quem", "dora" } };

			for (int i = 0; i < 20; ++i) // o mesmo nome, de novo
				t.note(name);
			for (int i = 0; i < 8; ++i)
				t.note({ { "t", "mapa" }, { "faz", "nota" }, { "lugar", 1 }, { "quem", "dora" } });
			t.note({ { "t", "mapa" }, { "faz", "apaga" }, { "nota", 3 }, { "quem", "mod" } });
			t.note({ { "t", "mapa" }, { "faz", "nota" }, { "lugar", 1 }, { "quem", "dora" } });
		}, "dora" } },
	{ "lendo-as-paredes", {
		[](Table &t) {
			t.note({ { "t", "vestigio" }, { "faz", "escreve" }, { "n", 1 }, { "lugar", "casa" },
				 { "texto", "oi" }, { "quem", "dora" } });
			t.begin();
			t.note({ { "t", "vestigio" }, { "faz", "acha" }, { "expedicao", 1 }, { "n", 1 },
				 { "autor", "dora" } });
		},
		[](Table &t) {
			t.note({ { "t", "vestigio" }, { "faz", "escreve" }, { "n", 1 }, { "lugar", "casa" },
				 { "texto", "oi" }, { "quem", "dora" } });
			t.begin();
			t.note({ { "t", "vestigio" }, { "faz", "aprova" }, { "expedicao", 1 }, { "n", 1 } });
			t.note({ { "t", "vestigio" }, { "faz", "acha" }, { "expedicao", 1 }, { "n", 2 } });
		}, "dora" } },
	};

	return all;
}

void run_rules()
{
	const auto rules = Rules::make();

	CHECK(rules->all().size() == 38 && cases().size() == 38);
	for (const Rule &rule : rules->all()) {
		auto c = cases().find(rule.id);

		testing = rule.id;
		CHECK(c != cases().end());
		if (c == cases().end())
			continue;

		Table right, near;

		CHECK(rule.individual == !c->second.user.empty());
		CHECK(!right.has(rule.id, c->second.user) || rule.id == "primeiros-passos");
		c->second.right(right);
		CHECK(right.has(rule.id, c->second.user));
		c->second.near(near);
		CHECK(!near.has(rule.id, c->second.user));

		// Anunciada uma vez só, a quem de direito, e o que o streamer força não conta
		int announced = 0;

		for (const Award &a : right.memory.progress().awards())
			if (a.rule == rule.id) {
				announced += !rule.individual ||
					     std::find(a.people.begin(), a.people.end(), c->second.user) !=
						     a.people.end();
				CHECK(std::find(a.people.begin(), a.people.end(), "zeca") == a.people.end());
			}
		CHECK(announced == 1);
	}
}

// Desfazer volta a conta, e não o que já se ganhou
void run_undo()
{
	testing = "desfazer";

	Table t;

	t.times(38, "olhar"); // com o "não" do começo, 39
	t.undo(5);
	t.times(5, "olhar");
	CHECK(!t.has("medo-do-escuro"));
	t.act("olhar");
	CHECK(t.has("medo-do-escuro"));
	t.undo(20);
	CHECK(t.has("medo-do-escuro"));
	t.times(45, "olhar");

	// Muito depois do que se pode desfazer, a conta ainda é a mesma
	Table far;

	far.home(3);
	for (int i = 0; i < 9; ++i)
		far.note({ { "t", "mapa" }, { "faz", "nota" }, { "lugar", 1 }, { "quem", "dora" } });
	far.times(130, "olhar");
	far.undo(50);
	far.times(3, "olhar");
	CHECK(!far.has("memoria-boa", "dora"));
	far.note({ { "t", "mapa" }, { "faz", "nota" }, { "lugar", 1 }, { "quem", "dora" } });
	CHECK(far.has("memoria-boa", "dora"));

	int count = 0;

	for (const Award &a : t.memory.progress().awards())
		count += a.rule == "medo-do-escuro";
	CHECK(count == 1);

	const json shown = t.memory.achievements();

	CHECK(shown["obtidas"].size() + shown["faltam"].size() + shown["secretas"].get<std::size_t>() == 38);
	CHECK(shown.dump().find("Passarinho") == std::string::npos); // secreta, e ainda por obter
}

// Mudar, desligar e criar, sem recompilar; e recusar o que não faz sentido
void run_file()
{
	testing = "arquivo";

	auto fails = [](const std::string &text) {
		try {
			Rules::make(json::parse(text));
		} catch (const RuleError &e) {
			return std::string(e.what()).size() > 10;
		}
		return false;
	};
	const auto rules = Rules::make(json::parse(R"([
		{ "id": "olha-o-degrau", "ativa": false },
		{ "id": "colecionador", "nome": "Três é demais", "quando": { "fato": "tesouro_guardado", "total": { "min": 3 } } },
		{ "id": "meia-noite", "nome": "Meia-noite", "texto": "Ver doze lugares.", "tipo": "coletiva",
		  "quando": { "fato": "lugar", "novo": true }, "vezes": 12 }
	])"));

	CHECK(rules->all().size() == 38);
	CHECK(!rules->find("olha-o-degrau") && rules->find("meia-noite")->times == 12);
	CHECK(rules->find("colecionador")->name == "Três é demais" &&
	      rules->find("colecionador")->text == Rules::make()->find("colecionador")->text);

	for (const char *text : {
		     "{}", "[1]", R"([{"nome": "sem id"}])", R"([{"id": "Com Espaço", "ativa": false}])",
		     R"([{"id": "nova"}])", R"([{"id": "colecionador", "vezes": 0}])",
		     R"([{"id": "colecionador", "vezes": "3"}])", R"([{"id": "colecionador", "tipo": "dupla"}])",
		     R"([{"id": "colecionador", "conta": "sempre"}])", R"([{"id": "colecionador", "ativa": 1}])",
		     R"([{"id": "colecionador", "quando": {"fato": "voo"}}])",
		     R"([{"id": "colecionador", "quando": {"fato": "morte", "cor": 1}}])",
		     R"([{"id": "colecionador", "quando": {"fato": "acao", "quem": "votantes"}}])",
		     R"([{"id": "veterano", "quando": {"fato": "acao"}}])",
		     R"([{"id": "veterano", "quando": {"fato": "acao", "quem": "todos"}}])",
		     R"([{"id": "veterano", "distintos": "cor"}])",
		     R"([{"id": "colecionador", "quando": {"fato": "tesouro_guardado", "total": {"mais": 1}}}])",
		     R"([{"id": "colecionador", "zera": {"fato": "voo"}}])", R"([{"id": "colecionador", "cor": 1}])" })
		if (!fails(text)) {
			std::printf("devia recusar: %s\n", text);
			++failures;
		}
}

// Tudo o que docs/CONQUISTAS.md promete existe, e nada ficou de fora
void run_documented(const char *file)
{
	testing = "documentado";

	const std::string text = read_file(file);
	auto needs = [&](const std::string &what) {
		if (text.find("`" + what + "`") == std::string::npos) {
			std::printf("falta em docs/CONQUISTAS.md: %s\n", what.c_str());
			++failures;
		}
	};

	const auto rules = Rules::make();

	for (const Rule &r : rules->all())
		if (text.find("| **" + r.name + "**") == std::string::npos) {
			std::printf("falta em docs/CONQUISTAS.md: %s\n", r.name.c_str());
			++failures;
		}
	for (const auto &[name, info] : all_facts()) {
		needs(name);
		for (const auto &value : info.values)
			needs(value);
		for (const auto &group : info.people)
			needs(group);
	}
	for (int i = 1; i <= ADV_NAMED; ++i)
		if (!object_id(i).empty())
			needs(object_id(i));
}

// A partida de 350 pontos, com três pessoas votando: a hora certa de cada conquista
void run_victory(const char *file)
{
	testing = "vitoria";

	std::istringstream lines(read_file(file));
	std::string line;
	std::map<std::string, std::string> when;

	auto next = [&] {
		const bool more = static_cast<bool>(std::getline(lines, line));

		if (!line.empty() && line.back() == '\r')
			line.pop_back();
		return more;
	};

	next();

	Table t(3, line);

	t.raw = true;
	while (next() && t.game.pending != ADV_OVER)
		t.act(line);
	CHECK(t.game.end == ADV_END_BLAST_VICTORY);
	for (const Award &a : t.memory.progress().awards())
		when.emplace(a.rule, a.action);
	for (const auto &[rule, action] : when)
		std::printf("%s: %s\n", rule.c_str(), action.c_str());

	const std::map<std::string, std::string> expected = {
		{ "passarinho-valente", "largar passarinho" }, { "de-maos-vazias", "sim" },
	};

	for (const auto &[rule, action] : expected)
		CHECK(when.count(rule) && when[rule] == action);
	for (const char *rule : { "com-licenca", "pedagio", "amigo-urso", "jardineiro", "primeira-pepita",
				  "colecionador", "nada-ficou-para-tras", "hora-de-fechar", "por-do-sol",
				  "isso-estava-escrito", "cartografo", "voz-do-povo", "prometeu-e-cumpriu" })
		CHECK(when.count(rule));
	for (const char *rule : { "delicadeza", "peso-maximo", "olha-o-degrau", "fumaca-laranja", "sem-pilha",
				  "expedicao-relampago", "do-contra", "mudei-de-ideia", "veterano" })
		CHECK(!when.count(rule));
}

} // namespace

int main(int argc, char **argv)
{
	const std::string test = argc > 1 ? argv[1] : "";

	if (test == "regras") {
		run_rules();
		run_undo();
	} else if (test == "arquivo") {
		run_file();
	} else if (test == "vitoria" && argc > 2) {
		run_victory(argv[2]);
	} else if (test == "documentado" && argc > 2) {
		run_documented(argv[2]);
	} else {
		return 2;
	}
	return failures != 0;
}
