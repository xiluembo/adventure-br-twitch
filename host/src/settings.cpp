#include "advent/host/settings.hpp"

#include <cmath>
#include <vector>

#include "advent/host/intent.hpp"

namespace advent {

using nlohmann::json;

namespace {

template <class T> struct Name {
	T value;
	const char *name;
};

const std::vector<Name<Mode>> modes = {
	{ Mode::democracy, "democracia" }, { Mode::direct, "direto" },
	{ Mode::rotation, "rodizio" },     { Mode::lottery, "sorteio" },
	{ Mode::streamer, "streamer" },
};
const std::vector<Name<Tie>> ties = {
	{ Tie::first, "primeiro" }, { Tie::draw, "sorteio" }, { Tie::streamer, "streamer" },
	{ Tie::again, "nova" },     { Tie::nothing, "nada" },
};
const std::vector<Name<Restart>> restarts = {
	{ Restart::streamer, "streamer" },
	{ Restart::vote, "votacao" },
	{ Restart::automatic, "automatico" },
};
const std::vector<Name<Role>> role_names = {
	{ Role::everyone, "todos" },      { Role::subscriber, "inscrito" }, { Role::vip, "vip" },
	{ Role::moderator, "moderador" }, { Role::streamer, "streamer" },
};

struct OrderInfo {
	Order order;
	const char *name;
	Role role;
};
const std::vector<OrderInfo> orders = {
	{ Order::help, "ajuda", Role::everyone },
	{ Order::votes, "votos", Role::everyone },
	{ Order::where, "onde", Role::everyone },
	{ Order::join, "entrar", Role::everyone },
	{ Order::leave, "deixar", Role::everyone },
	{ Order::queue, "fila", Role::everyone },
	{ Order::pause, "pausar", Role::moderator },
	{ Order::resume, "continuar", Role::moderator },
	{ Order::veto, "vetar", Role::moderator },
	{ Order::close, "apurar", Role::moderator },
	{ Order::save, "salvar", Role::moderator },
	{ Order::block, "bloquear", Role::moderator },
	{ Order::unblock, "desbloquear", Role::moderator },
	{ Order::forbid, "proibir", Role::moderator },
	{ Order::allow, "permitir", Role::moderator },
	{ Order::mode, "modo", Role::streamer },
	{ Order::time, "tempo", Role::streamer },
	{ Order::choose, "escolher", Role::streamer },
	{ Order::force, "forcar", Role::streamer },
	{ Order::undo, "desfazer", Role::streamer },
	{ Order::restart, "reiniciar", Role::streamer },
	{ Order::call_vote, "votar", Role::streamer },
	{ Order::confirm, "confirmar", Role::streamer },
	{ Order::refuse, "recusar", Role::streamer },
	{ Order::name_place, "nome", Role::everyone },
	{ Order::note, "nota", Role::everyone },
	{ Order::mark, "marcar", Role::everyone },
	{ Order::unmark, "desmarcar", Role::everyone },
	{ Order::remember, "lembrar", Role::everyone },
	{ Order::erase, "apagar", Role::everyone },
	{ Order::sketch, "desenhar", Role::everyone },
	{ Order::link, "ligar", Role::everyone },
	{ Order::unite, "unir", Role::everyone },
	{ Order::cut, "cortar", Role::moderator },
	{ Order::separate, "separar", Role::moderator },
	{ Order::move, "mover", Role::moderator },
	{ Order::charting, "mapa", Role::streamer },
	{ Order::aid, "auxilio", Role::streamer },
	{ Order::achievements, "conquistas", Role::everyone },
	{ Order::recap, "resumo", Role::everyone },
	{ Order::epitaph, "epitafio", Role::everyone },
	{ Order::approve, "aprovar", Role::streamer },
	{ Order::reject, "rejeitar", Role::streamer },
	{ Order::relics, "vestigios", Role::streamer },
	{ Order::campaign, "campanha", Role::streamer },
	{ Order::forget, "esquecer", Role::everyone },
	{ Order::hint, "dica", Role::everyone },
	{ Order::hints, "dicas", Role::streamer },
};

template <class T> const char *find_name(const std::vector<Name<T>> &names, T value)
{
	for (const auto &n : names)
		if (n.value == value)
			return n.name;
	return nullptr;
}

template <class T>
bool find_value(const std::vector<Name<T>> &names, const std::string &name, T &value)
{
	for (const auto &n : names) {
		if (name == n.name) {
			value = n.value;
			return true;
		}
	}
	return false;
}

[[noreturn]] void bad(const std::string &key, const std::string &why)
{
	throw SettingsError("configuração \"" + key + "\": " + why);
}

template <class T>
void read_name(const std::string &key, const json &v, const std::vector<Name<T>> &names, T &out)
{
	if (v.is_string() && find_value(names, v.get<std::string>(), out))
		return;

	std::string options;

	for (const auto &n : names)
		options += (options.empty() ? "" : ", ") + std::string(n.name);
	bad(key, "use um destes: " + options);
}

void read_seconds(const std::string &key, const json &v, Millis min, Millis &out)
{
	double s = v.is_number() ? v.get<double>() : -1;

	if (!(s * 1000 >= static_cast<double>(min) && s <= 86'400))
		bad(key, "use segundos, de " + std::to_string(min / 1000) + " a 86400");
	out = std::llround(s * 1000);
}

void read_int(const std::string &key, const json &v, int min, int max, int &out)
{
	if (!v.is_number_integer() || v.get<std::int64_t>() < min || v.get<std::int64_t>() > max)
		bad(key, "use um número inteiro, de " + std::to_string(min) + " a " +
				 std::to_string(max));
	out = v.get<int>();
}

struct TimeField {
	const char *name;
	Millis Settings::*field;
	Millis min;
};
const std::vector<TimeField> times = {
	{ "rodada", &Settings::round, 1000 },
	{ "rodada_ressurreicao", &Settings::resurrect_round, 1000 },
	{ "espera_streamer", &Settings::confirm, 1000 },
	{ "espera_reinicio", &Settings::restart_delay, 0 },
	{ "intervalo_direto", &Settings::direct_interval, 0 },
	{ "vez", &Settings::turn, 1000 },
	{ "controle", &Settings::control, 1000 },
	{ "participacao_recente", &Settings::active, 1000 },
	{ "intervalo_por_pessoa", &Settings::user_interval, 0 },
};

struct IntField {
	const char *name;
	int Settings::*field;
	int min, max;
};
const std::vector<IntField> ints = {
	{ "votos_minimos", &Settings::min_votes, 1, 1000 },
	{ "tamanho_maximo", &Settings::max_length, 10, 500 },
	{ "tamanho_da_nota", &Settings::max_note, 10, 300 },
	{ "dias_de_conta", &Settings::min_account_days, 0, 3650 },
	{ "instantaneo_a_cada", &Settings::checkpoint_every, 1, 1000 },
	{ "chance_de_vestigio", &Settings::relic_chance, 1, 100 },
	{ "dias_de_nomes", &Settings::keep_names_days, 0, 36500 },
};

} // namespace

const char *name_of(Mode mode) { return find_name(modes, mode); }
const char *name_of(Role role) { return find_name(role_names, role); }
bool parse_mode(const std::string &s, Mode &mode)
{
	return find_value(modes, s == "direta" ? "direto" : s, mode);
}
bool parse_role(const std::string &s, Role &role) { return find_value(role_names, s, role); }

const char *name_of(Order order)
{
	for (const auto &o : orders)
		if (o.order == order)
			return o.name;
	return nullptr;
}

bool parse_order(const std::string &s, Order &order)
{
	for (const auto &o : orders) {
		if (s == o.name) {
			order = o.order;
			return true;
		}
	}
	return false;
}

Role Settings::role_for(Order order) const
{
	auto changed = roles.find(order);

	if (changed != roles.end())
		return changed->second;
	for (const auto &o : orders)
		if (o.order == order)
			return o.role;
	return Role::streamer;
}

json Settings::to_json() const
{
	char rules[ADV_RULES_TEXT];
	json j;

	adv_rules_format(fixes, rules);
	j["regras"] = rules;
	j["modo"] = find_name(modes, mode);
	j["empate"] = find_name(ties, tie);
	j["reinicio"] = find_name(restarts, restart);
	for (const auto &t : times)
		j[t.name] = static_cast<double>(this->*t.field) / 1000;
	for (const auto &i : ints)
		j[i.name] = this->*i.field;
	j["prefixo"] = prefix;
	j["lista_de_palavras"] = word_list;
	j["conquistas"] = achievements;
	j["vestigios"] = relics;
	j["dicas"] = hints;
	j["mapa"] = advent::name_of(charting);
	j["auxilios"] = json::array();
	for (Aid aid : aids)
		j["auxilios"].push_back(advent::name_of(aid));
	j["textos_vetados"] = banned_text;
	for (const auto &o : orders)
		j["permissoes"][o.name] = name_of(role_for(o.order));
	return j;
}

Settings Settings::from_json(const json &j)
{
	Settings s;

	if (!j.is_object())
		throw SettingsError("a configuração precisa ser um objeto JSON");
	for (const auto &[key, v] : j.items()) {
		bool found = false;

		for (const auto &t : times) {
			if (key == t.name) {
				read_seconds(key, v, t.min, s.*t.field);
				found = true;
			}
		}
		for (const auto &i : ints) {
			if (key == i.name) {
				read_int(key, v, i.min, i.max, s.*i.field);
				found = true;
			}
		}
		if (found)
			continue;
		if (key == "regras") {
			if (!v.is_string() ||
			    !adv_rules_parse(v.get<std::string>().c_str(), &s.fixes))
				bad(key, "use corrigido ou legado, com ajustes como corrigido,-B08");
		} else if (key == "modo") {
			read_name(key, v, modes, s.mode);
		} else if (key == "empate") {
			read_name(key, v, ties, s.tie);
		} else if (key == "reinicio") {
			read_name(key, v, restarts, s.restart);
		} else if (key == "prefixo") {
			if (!v.is_string() || v.get<std::string>().size() > 8 ||
			    v.get<std::string>().starts_with("!"))
				bad(key, "use até 8 letras, sem começar com \"!\"");
			s.prefix = v.get<std::string>();
		} else if (key == "lista_de_palavras" || key == "conquistas" || key == "vestigios" ||
			   key == "dicas") {
			if (!v.is_boolean())
				bad(key, "use true ou false");
			(key == "conquistas"  ? s.achievements
			 : key == "vestigios" ? s.relics
			 : key == "dicas"     ? s.hints
					      : s.word_list) = v.get<bool>();
		} else if (key == "mapa") {
			if (!v.is_string() || !parse_charting(fold(v.get<std::string>()), s.charting))
				bad(key, "use um destes: automatico, assistido, manual");
		} else if (key == "auxilios") {
			if (!v.is_array())
				bad(key, "use uma lista, como [\"valores\"]");
			for (const auto &item : v) {
				Aid aid;

				if (!item.is_string() || !parse_aid(fold(item.get<std::string>()), aid))
					bad(key, "use estes: valores, salas, saidas");
				s.aids.insert(aid);
			}
		} else if (key == "textos_vetados") {
			if (!v.is_array())
				bad(key, "use uma lista de textos");
			for (const auto &item : v) {
				if (!item.is_string() || fold(item.get<std::string>()).empty())
					bad(key, "use uma lista de textos");
				s.banned_text.push_back(item.get<std::string>());
			}
		} else if (key == "permissoes") {
			if (!v.is_object())
				bad(key, "use um objeto, como {\"pausar\": \"vip\"}");
			for (const auto &[name, role] : v.items()) {
				Order order;

				if (!parse_order(name, order))
					bad(key + "." + name, "não existe esse comando");
				read_name(key + "." + name, role, role_names, s.roles[order]);
			}
		} else {
			bad(key, "não existe");
		}
	}
	return s;
}

} // namespace advent
