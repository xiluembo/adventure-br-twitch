#include "advent/hud/scene.hpp"

#include <algorithm>

#include "advent/world.h"
#include "names.hpp"

namespace advent::hud {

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

void Scene::play(const std::string &label, const std::string &text,
		 const std::vector<adv_event> &events)
{
	int motion = 0;
	std::optional<int> arriving; // só o último lugar descrito conta: os outros são passagem
	bool described = false;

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
			described = true;
			things_.clear();
			break;
		case ADV_EV_OBJECT_SEEN:
			add(things_, e.a);
			states_[e.a] = e.b;
			break;
		case ADV_EV_OBJECT_STATE:
			states_[e.a] = e.b;
			break;
		case ADV_EV_OBJECT_TAKEN:
			std::erase(things_, e.a);
			add(carried_, e.a);
			break;
		case ADV_EV_OBJECT_DROPPED:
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
			add(treasures_, e.a);
			break;
		case ADV_EV_LAMP_LOW:
			lamp_weak_ = true;
			break;
		case ADV_EV_LAMP_OUT:
			lamp_spent_ = true;
			break;
		case ADV_EV_LAMP_RECHARGED:
			lamp_weak_ = lamp_spent_ = false;
			break;
		case ADV_EV_DWARF_FIRST:
			dwarves_ = 1;
			break;
		case ADV_EV_DWARF_NEAR:
			dwarves_ = e.a;
			break;
		case ADV_EV_DWARF_KILLED:
			dwarves_ = std::max(0, dwarves_ - 1);
			break;
		case ADV_EV_CAVE_CLOSING:
			closing_ = true;
			break;
		case ADV_EV_DEATH: // o último lugar descrito, se houve, foi o da queda
			arriving.reset();
			map_.lose();
			things_.clear();
			motion = 0;
			break;
		case ADV_EV_RESURRECTED:
		case ADV_EV_CAVE_CLOSED:
			arrive();
			map_.lose();
			things_.clear();
			break;
		case ADV_EV_SCORE_SHOWN:
			score_ = { e.a, e.b };
			break;
		default:
			break;
		}
	}
	if (!described && motion && motion != LOOK && motion != BACK && !label.empty())
		map_.blocked(label);
	arrive();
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

json Scene::map() const
{
	json places = json::array(), ways = json::array();

	for (const auto &p : map_.places()) {
		json place = name_json(place_name(p.look));

		place["n"] = p.id;
		place["x"] = p.x;
		place["y"] = p.y;
		place["talvez"] = Map::ambiguous(p.look);
		place["sem_saida"] = p.dead_ends;
		places.push_back(std::move(place));
	}
	for (const auto &w : map_.ways())
		ways.push_back({ { "de", w.from }, { "para", w.to }, { "palavras", w.words } });
	return { { "lugares", places }, { "caminhos", ways }, { "atual", map_.current() } };
}

void History::step(const Step &step)
{
	switch (step.kind) {
	case Step::Kind::began:
		past_.clear();
		now_ = {};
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
		break;
	case Step::Kind::restored:
		past_.clear();
		now_.resume(step.game, step.reply.text);
		break;
	}
}

} // namespace advent::hud
