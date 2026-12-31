#include "advent/host/facts.hpp"

#include <algorithm>
#include <array>

#include "advent/host/map.hpp"
#include "advent/host/names.hpp"
#include "advent/world.h"

namespace advent {

using nlohmann::json;

namespace {

// O que cada objeto é, em qualquer situação
const std::pair<int, const char *> objects[] = {
	{ KEYS, "chaves" }, { LAMP, "lampada" }, { GRATE, "grade" }, { CAGE, "gaiola" },
	{ ROD, "vara-com-estrela" }, { ROD2, "vara-com-marca" }, { STEPS, "degraus" },
	{ BIRD, "passarinho" }, { DOOR, "porta" }, { PILLOW, "almofada" }, { SNAKE, "cobra" },
	{ FISSURE, "ponte-de-cristal" }, { TABLET, "lapide" }, { CLAM, "mexilhao" },
	{ OYSTER, "ostra" }, { MAGAZINE, "revistas" }, { FOOD, "comida" }, { BOTTLE, "garrafa" },
	{ WATER, "agua" }, { OIL, "oleo" }, { PLANT, "planta" }, { AXE, "machado" },
	{ DRAGON, "dragao" }, { CHASM, "ponte-de-madeira" }, { TROLL, "troll" }, { BEAR, "urso" },
	{ MESSAGE, "mensagem" }, { VEND, "maquina-de-vendas" }, { BATTERIES, "pilhas" },
	{ NUGGET, "pepita" }, { 51, "diamantes" }, { 52, "prata" }, { 53, "joias" },
	{ COINS, "moedas" }, { CHEST, "bau" }, { EGGS, "ovos" }, { TRIDENT, "tridente" },
	{ VASE, "vaso" }, { EMERALD, "esmeralda" }, { PYRAMID, "piramide" }, { PEARL, "perola" },
	{ RUG, "tapete" }, { SPICES, "especiarias" }, { CHAIN, "corrente" },
};

constexpr int last_treasure = CHAIN; // os números depois dele não são usados
constexpr int house = 3;

// Eventos que viram um fato sem nada além do que eles dizem
struct Plain {
	adv_event_kind kind;
	const char *name;
	const char *value; // nome do campo a, ou "" se ele não importa; "objeto" vira nome
};
const Plain plain[] = {
	{ ADV_EV_OBJECT_SEEN, "objeto_visto", "objeto" },
	{ ADV_EV_TREASURE_FOUND, "tesouro_achado", "objeto" },
	{ ADV_EV_OBJECT_TAKEN, "objeto_pego", "objeto" },
	{ ADV_EV_OBJECT_DROPPED, "objeto_largado", "objeto" },
	{ ADV_EV_OBJECT_LOST, "objeto_perdido", "objeto" },
	{ ADV_EV_OBJECT_VANISHED, "objeto_sumiu", "objeto" },
	{ ADV_EV_OBJECT_APPEARED, "objeto_surgiu", "objeto" },
	{ ADV_EV_OBJECT_STATE, "objeto_mudou", "objeto" },
	{ ADV_EV_LAMP_LOW, "lampada_fraca", "" },
	{ ADV_EV_LAMP_OUT, "lampada_gasta", "" },
	{ ADV_EV_LAMP_RECHARGED, "lampada_recarregada", "" },
	{ ADV_EV_DWARF_FIRST, "anao_surgiu", "" },
	{ ADV_EV_DWARF_NEAR, "anao_perto", "quantos" },
	{ ADV_EV_DWARF_ATTACK, "anao_atacou", "facas" },
	{ ADV_EV_DWARF_BLOCKED, "anao_bloqueou", "" },
	{ ADV_EV_DWARF_KILLED, "anao_morreu", "total" },
	{ ADV_EV_PIRATE_NOISE, "pirata_ouvido", "" },
	{ ADV_EV_PIRATE_STOLE, "pirata_roubou", "" },
	{ ADV_EV_PIRATE_HID_CHEST, "pirata_escondeu", "" },
	{ ADV_EV_CAVE_CLOSING, "caverna_fechando", "" },
	{ ADV_EV_CAVE_CLOSED, "caverna_fechou", "" },
	{ ADV_EV_RESURRECTED, "ressurreicao", "mortes" },
	{ ADV_EV_SCORE_SHOWN, "pontos", "valor" },
};

const char *cause_name(int cause)
{
	switch (cause) {
	case ADV_DEATH_PIT: return "poco";
	case ADV_DEATH_KNIFE: return "faca";
	case ADV_DEATH_BRIDGE: return "ponte";
	case ADV_DEATH_WOKEN: return "anoes-acordados";
	}
	return "sumico";
}

// Os finais ruins que não são uma morte contada pelo jogo
const char *cause_of_end(int end)
{
	switch (end) {
	case ADV_END_LAMP_OUT: return "sem-luz";
	case ADV_END_BLAST_LAVA: return "lava";
	case ADV_END_BLAST_SELF: return "explosao";
	case ADV_END_DWARVES: return "anoes-acordados";
	}
	return "sumico";
}

const char *end_name(int end)
{
	switch (adv_end_class(end)) {
	case ADV_CLASS_GOOD: return "vitoria";
	case ADV_CLASS_BAD: return "ruim";
	case ADV_CLASS_NEUTRAL: return "desistencia";
	case ADV_CLASS_NONE: break;
	}
	return "";
}

std::string place_id(int look)
{
	const Name *n = place_name(look);

	return n ? n->id : "";
}

// Os textos da floresta e da janela que a descrição curta confunde não têm luz própria no mapa
bool dark(int look)
{
	return look == 0 || (look == 142 || (look <= ADV_MAXLOC && !(adv_cond[look] & LIGHT)));
}

bool inside(int look) { return look == 0 || (look > 8 && look != 141); }

// Só se passa por eles: a caverna leva dali para outro lugar sem perguntar
bool only_passing(int look) { return look <= ADV_MAXLOC && adv_cond[look] == 2; }

// As palavras mágicas que o texto pode ensinar
constexpr std::array words = { "xazzu", "pluft", "tarambola", "fi fa fo fu" };

std::string one_space(const std::string &text)
{
	std::string out;

	for (char c : fold(text))
		if (c != ' ' && c != '\n')
			out += c;
		else if (!out.empty() && out.back() != ' ')
			out += ' ';
	return out;
}

std::string without_say(std::string label)
{
	label = fold(label);
	return label.starts_with("dizer ") ? label.substr(6) : label;
}

int treasures_home(const adv_game &game)
{
	int n = 0;

	for (int i = FIRST_TREASURE; i <= last_treasure; ++i)
		n += game.place[i] == house && game.prop[i] == 0;
	return n;
}

std::vector<std::string> list_of(const json &line, const char *key)
{
	std::vector<std::string> all;

	if (line.contains(key) && line[key].is_array())
		for (const auto &item : line[key])
			if (item.is_string())
				all.push_back(item);
	return all;
}

std::string text_of(const json &line, const char *key)
{
	return line.contains(key) && line[key].is_string() ? line[key].get<std::string>() : "";
}

int number_of(const json &line, const char *key)
{
	return line.contains(key) && line[key].is_number_integer() ? line[key].get<int>() : 0;
}

} // namespace

std::string object_id(int object)
{
	for (const auto &[number, id] : objects)
		if (number == object)
			return id;
	return "";
}

const std::map<std::string, FactInfo> &all_facts()
{
	static const auto all = [] {
		std::map<std::string, FactInfo> f;

		for (const auto &p : plain)
			f[p.name] = { *p.value ? std::set<std::string>{ p.value }
					       : std::set<std::string>{},
				      {} };
		f["objeto_mudou"].values = { "objeto", "estado", "antes", "no_escuro" };
		f["lugar"] = { { "lugar", "novo", "dentro", "escuro" }, {} };
		f["passagem"] = { { "de", "para" }, {} };
		f["circuito"] = { { "voltas", "passagens" }, {} };
		f["tesouro_guardado"] = { { "total", "faltam" }, {} };
		f["morte"] = { { "causa", "repetida", "lugar" }, {} };
		f["fim"] = { { "final", "acoes" }, {} };
		f["empate"] = { {}, {} };
		f["escrita"] = { { "tipo", "chave" }, { "autor" } };
		f["vestigio_achado"] = { { "de" }, { "autor" } };
		f["acao"] = { { "acao", "origem", "votantes", "apoio", "unanime", "diferenca", "empatada",
				"descoberta", "lugares", "tesouro", "palavra", "morte", "escuro", "dentro",
				"magia", "magia_lida", "expedicao" },
			      { "participantes", "votantes", "apoiadores", "primeiro", "ultimo",
				"perdedores", "viradas" } };
		for (auto &[_, info] : f)
			info.values.insert("expedicao");
		return f;
	}();

	return all;
}

std::vector<Fact> Observer::step(const Step &step)
{
	std::vector<Fact> facts;
	static const json nothing = json::object();
	const json &line = step.line ? *step.line : nothing;

	switch (step.kind) {
	case Step::Kind::began:
		causes_before_ = std::move(now_.causes);
		now_ = {};
		past_.clear();
		people_.clear();
		writings_.clear();
		notes_ = 0;
		expedition_ = number_of(line, "expedicao");
		play(step, facts);
		break;
	case Step::Kind::played:
		past_.push_back(now_);
		if (past_.size() > Expedition::undo_limit)
			past_.pop_front();
		play(step, facts);
		break;
	case Step::Kind::undone:
		if (step.back > past_.size())
			break;
		now_ = past_[past_.size() - step.back];
		past_.resize(past_.size() - step.back);
		now_.arrived.clear();
		now_.tied = false;
		break;
	case Step::Kind::restored: // o que veio antes não se sabe
		past_.clear();
		now_ = {};
		now_.home = treasures_home(step.game);
		now_.eggs = step.game.place[EGGS];
		now_.actions = 1000; // o bastante para nenhum fim parecer rápido
		break;
	case Step::Kind::noted:
		write(line, facts);
		break;
	}
	for (auto &f : facts)
		f["expedicao"] = expedition_;
	return facts;
}

void Observer::play(const Step &step, std::vector<Fact> &facts)
{
	const Track before = now_;
	const bool started = step.kind == Step::Kind::began;
	const bool acted = !started && !step.label.empty(); // e não a continuação de um texto
	std::vector<std::string> places;
	int motion = 0;
	bool described = false, died = false, treasure = false, learned = false;

	if (acted)
		++now_.actions;
	now_.arrived.clear();

	for (const auto &e : step.reply.events) {
		if (!e.visible)
			continue;
		for (const auto &p : plain) {
			if (p.kind != e.kind)
				continue;

			Fact f = { { "fato", p.name } };

			if (std::string(p.value) == "objeto") {
				const std::string id = object_id(e.a);

				if (id.empty())
					break;
				f["objeto"] = id;
			} else if (*p.value) {
				f[p.value] = e.a;
			}
			if (e.kind == ADV_EV_OBJECT_STATE) {
				f["estado"] = e.b;
				f["antes"] = e.c;
				f["no_escuro"] = before.look == 0;
			}
			facts.push_back(std::move(f));
			break;
		}
		switch (e.kind) {
		case ADV_EV_COMMAND:
			motion = e.c;
			break;
		case ADV_EV_LOCATION_DESCRIBED: {
			const bool fresh = e.a && e.a <= ADV_MAXLOC && now_.looks.insert(e.a).second;

			now_.look = e.a;
			now_.fall.reset();
			described = true;
			if (fresh && !started)
				places.push_back(place_id(e.a));
			now_.arrived = fresh && !only_passing(e.a) ? place_id(e.a) : "";
			if (!Map::ambiguous(e.a) && !only_passing(e.a))
				now_.landmark = place_id(e.a);
			facts.push_back({ { "fato", "lugar" },
					  { "lugar", place_id(e.a) },
					  { "novo", fresh },
					  { "dentro", inside(e.a) },
					  { "escuro", dark(e.a) } });
			break;
		}
		case ADV_EV_TREASURE_FOUND:
			treasure = now_.treasures.insert(e.a).second;
			break;
		case ADV_EV_DEATH: {
			const std::string cause = cause_name(e.a);

			died = true;
			now_.fall = Fall{ now_.landmark, cause, step.label };
			now_.causes.insert(cause);
			now_.trail.clear();
			now_.look.reset();
			now_.arrived.clear();
			facts.push_back({ { "fato", "morte" },
					  { "causa", cause },
					  { "repetida", causes_before_.count(cause) > 0 },
					  { "lugar", now_.landmark } });
			break;
		}
		case ADV_EV_RESURRECTED:
		case ADV_EV_CAVE_CLOSED:
			now_.look.reset();
			now_.trail.clear();
			break;
		case ADV_EV_GAME_ENDED:
			if (e.b == ADV_CLASS_NONE)
				break;
			// Quem recusou voltar morreu na ação anterior
			if (e.b == ADV_CLASS_BAD && !now_.fall)
				now_.fall = Fall{ now_.landmark, cause_of_end(e.a), step.label };
			facts.push_back({ { "fato", "fim" },
					  { "final", end_name(e.a) },
					  { "acoes", now_.actions } });
			break;
		default:
			break;
		}
	}

	// Palavras mágicas: o eco do que alguém disse não ensina nada
	const std::string text = one_space(step.reply.text), said = without_say(step.label);
	const std::string folded = fold(step.label);

	for (const char *word : words)
		if (text.find(word) != std::string::npos && folded.find(word) == std::string::npos)
			learned |= now_.words.insert(word).second && !started;

	std::string magic;

	if (acted && now_.look && before.look && now_.look != before.look &&
	    std::find(words.begin(), words.end() - 1, said) != words.end() - 1)
		magic = said;
	if (acted && said == "fu" && now_.eggs != step.game.place[EGGS])
		magic = "fi fa fo fu";
	now_.eggs = step.game.place[EGGS];

	// Passagens. Sem saber onde se está, a trilha recomeça.
	if (described && now_.look && !started) { // morrer na mesma ação apaga o lugar
		const int look = *now_.look;

		if (motion && motion != LOOK && before.look && *before.look && look && !died)
			facts.push_back({ { "fato", "passagem" },
					  { "de", place_id(*before.look) },
					  { "para", place_id(look) } });
		if (Map::ambiguous(look))
			now_.trail.clear();
		else if (now_.trail.empty() || (motion && motion != LOOK))
			now_.trail.push_back(look);
		if (now_.trail.size() > 100)
			now_.trail.erase(now_.trail.begin());
		if (const int size = loops())
			facts.push_back({ { "fato", "circuito" }, { "voltas", 3 }, { "passagens", size } });
	} else if (started && now_.look && !Map::ambiguous(*now_.look)) {
		now_.trail = { *now_.look };
	}

	const int home = treasures_home(step.game);

	if (home > now_.home)
		facts.push_back({ { "fato", "tesouro_guardado" },
				  { "total", home },
				  { "faltam", last_treasure - FIRST_TREASURE + 1 - home } });
	now_.home = home;

	if (!acted)
		return;

	Fact action = { { "fato", "acao" },
			{ "acao", step.label },
			{ "descoberta", !places.empty() || treasure || learned },
			{ "lugares", places },
			{ "tesouro", treasure },
			{ "palavra", learned },
			{ "morte", died },
			{ "escuro", now_.look ? dark(*now_.look) : before.look && dark(*before.look) },
			{ "dentro", now_.look ? inside(*now_.look) : before.look && inside(*before.look) },
			{ "empatada", now_.tied } };

	if (!magic.empty()) {
		action["magia"] = magic;
		action["magia_lida"] = before.words.count(magic) > 0;
	}
	now_.tied = false;
	if (step.line)
		votes(*step.line, action);
	facts.push_back(std::move(action));
}

// Quem quis o quê. "quem" e "votos" estão no registro; "quem" vem em ordem de voto.
void Observer::votes(const json &line, Fact &action)
{
	const std::string origin = text_of(line, "origem");
	const auto winners = list_of(line, "quem");
	std::set<std::string> everyone;
	json &groups = action["pessoas"] = json::object();

	action["origem"] = origin;
	if (origin != "forcado" && origin != "automatico")
		everyone.insert(winners.begin(), winners.end());

	if (line.contains("votos") && line["votos"].is_object() && !winners.empty()) {
		std::map<std::string, int> counts;
		std::vector<std::string> voters, losers, turned;
		const json &votes = line["votos"];
		const std::string winner = text_of(votes, winners[0].c_str());

		for (const auto &[user, option] : votes.items()) {
			voters.push_back(user);
			++counts[option.get<std::string>()];
			if (option != winner)
				losers.push_back(user);
		}

		int second = 0;

		for (const auto &[option, n] : counts)
			if (option != winner)
				second = std::max(second, n);

		// Com o voto onde estava antes, outra opção teria ganhado?
		if (line.contains("trocas") && line["trocas"].is_object())
			for (const auto &[user, before] : line["trocas"].items()) {
				auto without = counts;

				if (!votes.contains(user))
					continue;
				--without[votes[user].get<std::string>()];
				++without[before.get<std::string>()];
				if (std::any_of(without.begin(), without.end(), [&](const auto &o) {
					    return o.first != winner && o.second > without[winner];
				    }))
					turned.push_back(user);
			}

		action["votantes"] = voters.size();
		action["apoio"] = winners.size();
		action["unanime"] = losers.empty();
		if (second)
			action["diferenca"] = static_cast<int>(winners.size()) - second;
		groups["votantes"] = voters;
		groups["perdedores"] = losers;
		groups["viradas"] = turned;
		if (origin != "forcado")
			everyone.insert(voters.begin(), voters.end());
	}
	groups["apoiadores"] = winners;
	if (!winners.empty()) {
		groups["primeiro"] = json::array({ winners.front() });
		groups["ultimo"] = json::array({ winners.back() });
	}
	groups["participantes"] = everyone;
	people_.insert(everyone.begin(), everyone.end());
}

// Três voltas iguais no fim da trilha: quantas passagens tem cada uma, ou 0
int Observer::loops() const
{
	const auto &t = now_.trail;

	for (std::size_t size = 3; size * 3 < t.size(); ++size) {
		const std::size_t from = t.size() - 1 - size * 3;
		std::set<int> places;
		bool same = true;

		for (std::size_t i = from; same && i + size < t.size(); ++i)
			same = t[i] == t[i + size];
		for (std::size_t i = from; same && i < from + size; ++i)
			same = places.insert(t[i]).second;
		if (same)
			return static_cast<int>(size);
	}
	return 0;
}

// As linhas do registro que não são da partida
void Observer::write(const json &line, std::vector<Fact> &facts)
{
	const std::string type = text_of(line, "t"), what = text_of(line, "faz"),
			  who = text_of(line, "quem");
	const std::string mine = std::to_string(expedition_) + ":";
	auto drop = [&](const std::string &key) {
		for (auto &[_, keys] : writings_)
			keys.erase(key);
		facts.push_back({ { "fato", "escrita_apagada" }, { "tira", json::array({ key }) } });
	};
	auto keep = [&](const char *kind, const std::string &key) {
		writings_[who].insert(key);
		facts.push_back({ { "fato", "escrita" },
				  { "tipo", kind },
				  { "chave", key },
				  { "pessoas", { { "autor", json::array({ who }) } } } });
	};

	if (type == "empate") {
		now_.tied = true;
		facts.push_back({ { "fato", "empate" } });
	} else if (type == "vestigio" && what == "acha") {
		Fact f = { { "fato", "vestigio_achado" },
			   { "de", number_of(line, "expedicao") },
			   { "pessoas", json::object() } };

		if (const std::string author = text_of(line, "autor"); !author.empty())
			f["pessoas"]["autor"] = json::array({ author });
		facts.push_back(std::move(f));
	} else if (type == "mapa" && what == "nota") {
		keep("nota", mine + "nota:" + std::to_string(++notes_));
	} else if (type == "mapa" && what == "nome") {
		const std::string key = mine + "nome:" + std::to_string(number_of(line, "lugar"));

		drop(key); // o nome que estava ali saiu
		keep("nome", key);
	} else if (type == "mapa" && what == "apaga") {
		drop(mine + "nota:" + std::to_string(number_of(line, "nota")));
	} else if (type == "mapa" && what == "apaga_nome") {
		drop(mine + "nome:" + std::to_string(number_of(line, "lugar")));
	} else if (type == "mapa" && what == "esquece") {
		if (auto mine = writings_.find(who); mine != writings_.end()) {
			facts.push_back({ { "fato", "escrita_apagada" }, { "tira", mine->second } });
			writings_.erase(mine);
		}
	}
}

} // namespace advent
