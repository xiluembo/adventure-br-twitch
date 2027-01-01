#include "advent/host/scene.hpp"

#include <algorithm>

#include "advent/world.h"
#include "advent/host/names.hpp"
#include "advent/text_pt_BR.h"
#include "words.hpp"

namespace advent {

using nlohmann::json;

namespace {

void add(std::vector<int> &list, int object)
{
	if (std::find(list.begin(), list.end(), object) == list.end())
		list.push_back(object);
}

json name_json(const Name *n) { return { { "id", n->id }, { "nome", n->title } }; }

} // namespace

int Scene::state_of(int object) const
{
	auto s = states_.find(object);

	return s == states_.end() ? 0 : s->second;
}

const std::vector<std::string> &Scene::all_sounds()
{
	static const std::vector<std::string> all = {
		"passos", "pegar", "largar", "tesouro", "ferro", "lampada-acesa", "lampada-apagada",
		"lampada-fraca", "anao", "faca", "golpe", "pirata", "roubo", "sino", "clarao",
		"morte", "fumaca", "vitoria", "fim", "conquista",
	};

	return all;
}

void Scene::play(const std::string &label, const std::string &text,
		 const std::vector<adv_event> &events)
{
	int motion = 0;
	std::optional<int> arriving; // só o último lugar descrito conta: os outros são passagem
	bool described = false;
	auto hear = [&](const char *sound) {
		if (std::find(sounds_.begin(), sounds_.end(), sound) == sounds_.end())
			sounds_.push_back(sound);
	};

	if (!label.empty()) // uma continuação soma os seus
		sounds_.clear();

	bool known = true; // onde se está
	auto arrive = [&] {
		if (!arriving)
			return;
		if (!map_.current())
			map_.jump(*arriving);
		else if (motion && motion != LOOK && !label.empty())
			map_.walk(label, motion, *arriving);
		else
			map_.look_again(*arriving);
		arriving.reset();
		motion = 0;
	};

	if (label.empty() && !text_.empty()) { // continuação automática do texto
		text_ += text;
	} else {
		action_ = label;
		if (text.find_first_not_of(" \n") != std::string::npos) // ou nada mudou
			text_ = text;
	}
	dwarves_ = 0;

	for (const auto &e : events) {
		if (!e.visible)
			continue;
		switch (e.kind) {
		case ADV_EV_COMMAND:
			motion = e.c;
			break;
		case ADV_EV_LOCATION_DESCRIBED:
			look_ = arriving = e.a;
			known = true;
			if (e.b == ADV_LOOK_LONG)
				read_.insert(e.a);
			if (motion && motion != LOOK && !described)
				hear("passos");
			described = true;
			things_.clear();
			break;
		case ADV_EV_OBJECT_SEEN:
			add(things_, e.a);
			states_[e.a] = e.b;
			break;
		case ADV_EV_OBJECT_STATE:
			if (e.a == LAMP)
				hear(e.b ? "lampada-acesa" : "lampada-apagada");
			else if (e.a == GRATE || e.a == DOOR)
				hear("ferro");
			states_[e.a] = e.b;
			break;
		case ADV_EV_OBJECT_TAKEN:
			hear("pegar");
			std::erase(things_, e.a);
			add(carried_, e.a);
			break;
		case ADV_EV_OBJECT_DROPPED:
			hear("largar");
			std::erase(carried_, e.a);
			add(things_, e.a);
			break;
		case ADV_EV_OBJECT_LOST:
			std::erase(carried_, e.a);
			break;
		case ADV_EV_OBJECT_APPEARED:
			add(things_, e.a);
			break;
		case ADV_EV_OBJECT_VANISHED:
			std::erase(things_, e.a);
			break;
		case ADV_EV_TREASURE_FOUND:
			hear("tesouro");
			add(treasures_, e.a);
			break;
		case ADV_EV_LAMP_LOW:
			hear("lampada-fraca");
			lamp_weak_ = true;
			break;
		case ADV_EV_LAMP_OUT:
			hear("lampada-apagada");
			lamp_spent_ = true;
			break;
		case ADV_EV_LAMP_RECHARGED:
			lamp_weak_ = lamp_spent_ = false;
			break;
		case ADV_EV_DWARF_FIRST:
			hear("anao");
			dwarves_ = 1;
			break;
		case ADV_EV_DWARF_NEAR:
			hear("anao");
			dwarves_ = e.a;
			break;
		case ADV_EV_DWARF_ATTACK:
			hear("faca");
			break;
		case ADV_EV_PIRATE_NOISE:
			hear("pirata");
			break;
		case ADV_EV_PIRATE_STOLE:
			hear("roubo");
			break;
		case ADV_EV_DWARF_KILLED:
			hear("golpe");
			dwarves_ = std::max(0, dwarves_ - 1);
			break;
		case ADV_EV_CAVE_CLOSING:
			hear("sino");
			closing_ = true;
			break;
		case ADV_EV_DEATH: // o último lugar descrito, se houve, foi o da queda
			hear("morte");
			arriving.reset();
			known = false;
			map_.lose();
			things_.clear();
			motion = 0;
			break;
		case ADV_EV_RESURRECTED:
		case ADV_EV_CAVE_CLOSED:
			hear(e.kind == ADV_EV_RESURRECTED ? "fumaca" : "clarao");
			arrive();
			known = false;
			map_.lose();
			things_.clear();
			break;
		case ADV_EV_SCORE_SHOWN:
			score_ = { e.a, e.b };
			break;
		case ADV_EV_GAME_ENDED:
			if (e.b != ADV_CLASS_NONE)
				hear(e.b == ADV_CLASS_GOOD ? "vitoria" : "fim");
			break;
		default:
			break;
		}
	}
	if (!described && motion && motion != LOOK && motion != BACK && !label.empty())
		map_.blocked(label);
	arrive();

	const int spot = known && look_ ? hint_spot(*look_, spot_) : 0;

	if (spot != spot_)
		waited_ = 0;
	else if (!label.empty())
		++waited_;
	spot_ = spot;
}

const Hint *Scene::hint() const
{
	return hint_for({ spot_, waited_, things_, carried_, treasures_, state_of(GRATE) });
}

void Scene::resume(const adv_game &game, const std::string &text)
{
	*this = {};
	text_ = text;
	for (int i = 1; i < ADV_MAXOBJ; ++i)
		if (game.place[i] == -1)
			carried_.push_back(i);
	if (game.place[LAMP] == -1)
		states_[LAMP] = game.prop[LAMP];
}

json Scene::state() const
{
	json j = { { "texto", text_ },
		   { "acao", action_ },
		   { "lugar", nullptr },
		   { "objetos", json::array() },
		   { "inventario", json::array() },
		   { "tesouros", json::array() },
		   { "lampada", "ausente" },
		   { "anoes", dwarves_ },
		   { "fechando", closing_ },
		   { "pontos", nullptr } };

	if (look_)
		if (const Name *n = place_name(*look_))
			j["lugar"] = name_json(n);
	for (int i : things_)
		if (const Name *n = scene_name(i, state_of(i)))
			j["objetos"].push_back(name_json(n));
	for (int i : carried_)
		if (const Name *n = carried_name(i, state_of(i)))
			j["inventario"].push_back(name_json(n));
	for (int i : treasures_)
		if (const Name *n = carried_name(i, 0))
			j["tesouros"].push_back(name_json(n));
	if (std::find(carried_.begin(), carried_.end(), LAMP) != carried_.end() ||
	    std::find(things_.begin(), things_.end(), LAMP) != things_.end())
		j["lampada"] = lamp_spent_        ? "gasta"
			       : !state_of(LAMP) ? "apagada"
			       : lamp_weak_      ? "fraca"
						 : "acesa";
	if (score_)
		j["pontos"] = { { "valor", score_->first }, { "maximo", score_->second } };
	return j;
}

std::string Scene::description(int look) const
{
	const char *text = !look                ? nullptr
			   : look <= ADV_MAXLOC && read_.count(look)
				   ? adv_text_pt_BR.place_long[look]
				   : nullptr;

	for (int loc = 1; look && !text && loc <= ADV_MAXLOC; ++loc)
		if (adv_place_look(loc, ADV_LOOK_SHORT) == look)
			text = adv_text_pt_BR.place_short[loc];
	return one_line(text ? text : "");
}

void History::step(const Step &step)
{
	switch (step.kind) {
	case Step::Kind::began:
		*this = {};
		now_.play("", step.reply.text, step.reply.events);
		break;
	case Step::Kind::played:
		past_.push_back(now_);
		if (past_.size() > Expedition::undo_limit)
			past_.pop_front();
		now_.play(step.label, step.reply.text, step.reply.events);
		break;
	case Step::Kind::undone:
		if (step.back > past_.size()) // não acontece: a partida guarda o mesmo tanto
			break;
		now_ = past_[past_.size() - step.back];
		past_.resize(past_.size() - step.back);
		chart_.forget_after(now_.map());
		aids_.forget_after(now_.map());
		break;
	case Step::Kind::restored: // o mapa recomeça, e as notas não têm mais onde ficar
		past_.clear();
		now_.resume(step.game, step.reply.text);
		chart_ = {};
		aids_ = {};
		break;
	case Step::Kind::noted:
		if (!step.line)
			return;
		if (step.line->at("t") == "pessoa")
			names_[step.line->at("id")] = step.line->at("nome");
		else if (step.line->at("t") == "dica")
			hinted_.insert(step.line->at("qual").get<std::string>());
		else if (step.line->at("t") == "mapa" && chart_.apply(*step.line, now_.map()))
			now_.same(chart_.groups(now_.map()));
		return;
	}
	now_.same(chart_.groups(now_.map()));
	aids_.arrived(now_.map(), step.game);
	if (step.kind == Step::Kind::played && !now_.sounds().empty())
		++heard_;
}

json History::descriptions() const
{
	json all = json::object();

	for (const auto &p : now_.map().places())
		if (std::string text = now_.description(p.look); !text.empty())
			all[place_name(p.look)->id] = text;
	return all;
}

std::string History::label(int place) const
{
	const Map &map = now_.map();
	const auto groups = chart_.groups(map);
	int id = map.resolve(place);

	if (auto g = groups.find(id); g != groups.end())
		id = g->second;
	if (!id)
		return "";

	std::string title = chart_.title(id, map);

	return "nº " + std::to_string(id) + ", " +
	       (title.empty() ? place_name(map.find(id)->look)->title : title);
}

} // namespace advent
