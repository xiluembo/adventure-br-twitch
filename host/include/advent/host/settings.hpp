// O que o streamer configura. Em arquivo, é um JSON com os nomes de docs/SESSAO.md.
#pragma once

#include <cstdint>
#include <map>
#include <set>
#include <stdexcept>
#include <string>
#include <vector>

#include <nlohmann/json.hpp>

#include "advent/host/aids.hpp"
#include "advent/host/chart.hpp"
#include "advent/rules.h"

namespace advent {

using Millis = std::int64_t;

enum class Mode { democracy, direct, rotation, lottery, streamer };
enum class Tie { first, draw, streamer, again, nothing };
enum class Restart { streamer, vote, automatic };
enum class Role { everyone, subscriber, vip, moderator, streamer };

// Os comandos "!". Quem pode usar cada um está em Settings::roles.
enum class Order {
	help, votes, where, join, leave, queue,
	pause, resume, veto, close, save, block, unblock, forbid, allow, mode, time,
	choose, force, undo, restart, call_vote, confirm, refuse,
	// o mapa
	name_place, note, mark, unmark, remember, erase, sketch, link, cut, unite, separate, move,
	charting, aid,
	// a memória da comunidade
	achievements, recap, epitaph, approve, reject, relics, campaign, forget,
	hint, hints
};

struct Settings {
	std::uint32_t fixes = ADV_RULES_FIXED;
	Mode mode = Mode::democracy;
	Tie tie = Tie::first;
	Restart restart = Restart::streamer;

	Millis round = 20'000;          // votação comum e perguntas de sim ou não
	Millis resurrect_round = 40'000;
	Millis confirm = 60'000;        // espera pelo streamer: desistência e desempate
	Millis restart_delay = 30'000;  // no reinício automático
	Millis direct_interval = 3'000; // entre dois comandos, na execução direta
	Millis turn = 30'000;           // a vez de cada um, no rodízio
	Millis control = 120'000;       // quanto dura o controle sorteado
	Millis active = 300'000;        // quem falou há menos que isso entra no sorteio
	int min_votes = 1;

	Millis user_interval = 1'000;   // entre duas mensagens da mesma pessoa
	int max_length = 60;            // letras
	int min_account_days = 0;
	std::string prefix;             // se não for vazio, só vale mensagem que começa assim
	bool word_list = false;         // "ajuda ajuda", que mostra as palavras mágicas

	Charting charting = Charting::automatic;
	std::set<Aid> aids;
	int max_note = 120;             // letras de uma nota no mapa
	std::vector<std::string> banned_text; // não entra em nomes e notas

	bool achievements = true;
	bool relics = false;            // inscrições de expedições que acabaram mal
	int relic_chance = 50;          // de cada 100 vezes que se passa por uma
	bool hints = false;             // as dicas do jogo original, com !dica
	int keep_names_days = 0;        // depois disso, os nomes saem do registro; 0: nunca

	int checkpoint_every = 25;
	std::map<Order, Role> roles;    // só o que muda do padrão

	Role role_for(Order order) const;

	nlohmann::json to_json() const; // com todos os valores
	// O que faltar fica no padrão. Nome ou valor desconhecido é SettingsError.
	static Settings from_json(const nlohmann::json &json);
};

struct SettingsError : std::runtime_error {
	using std::runtime_error::runtime_error;
};

// Os nomes usados no arquivo e no chat; nullptr/false se não existir
const char *name_of(Mode mode);
const char *name_of(Order order);
const char *name_of(Role role);
bool parse_mode(const std::string &folded, Mode &mode);
bool parse_order(const std::string &folded, Order &order);
bool parse_role(const std::string &folded, Role &role);

} // namespace advent
