#include "advent/host/aids.hpp"

#include <algorithm>
#include <cstring>
#include <vector>

#include "advent/text_pt_BR.h"
#include "advent/world.h"

namespace advent {

using nlohmann::json;

namespace {

const std::pair<Aid, const char *> aids[] = {
	{ Aid::values, "valores" },
	{ Aid::rooms, "salas" },
	{ Aid::exits, "saidas" },
};

// Só as direções. As outras palavras de cada lugar entregariam enigmas.
const char *const directions[] = { "north", "south", "east", "west", "ne", "se",
				   "sw",    "nw",    "up",   "down", "in", "out" };

} // namespace

const char *name_of(Aid aid)
{
	for (const auto &[value, name] : aids)
		if (value == aid)
			return name;
	return "";
}

bool parse_aid(const std::string &s, Aid &aid)
{
	for (const auto &[value, name] : aids) {
		if (s == name) {
			aid = value;
			return true;
		}
	}
	return false;
}

void Aids::arrived(const Map &map, const adv_game &game)
{
	if (!map.current())
		return;

	auto [at, fresh] = locs_.insert({ map.current(), game.loc });

	if (!fresh && at->second != game.loc)
		at->second = 0;
}

void Aids::forget_after(const Map &map)
{
	std::erase_if(locs_, [&](const auto &l) { return l.first >= map.next(); });
}

json Aids::show(const std::set<Aid> &on, const Map &map, const adv_game &game) const
{
	json j = json::object();

	if (on.count(Aid::values))
		j["valores"] = { { "lampada", std::max(0, static_cast<int>(game.limit)) },
				 { "pontos", adv_points(&game) } };
	if (on.count(Aid::rooms)) {
		std::map<int, std::vector<int>> same;

		j["salas"] = json::array();
		for (const auto &[place, loc] : locs_)
			if (loc && map.find(place))
				same[loc].push_back(place);
		for (const auto &[_, places] : same)
			if (places.size() > 1)
				j["salas"].push_back(places);
	}
	if (on.count(Aid::exits)) {
		std::set<std::string> tried;

		j["saidas"] = json::array();
		if (const Map::Place *p = map.find(map.current()))
			tried = p->dead_ends;
		for (const auto &w : map.ways())
			if (w.from == map.current())
				tried.insert(w.words.begin(), w.words.end());
		if (game.loc < 1 || game.loc > ADV_MAXLOC || !map.current())
			return j;
		for (const char *word : directions) {
			const adv_form *form = adv_lexicon_main(&adv_lexicon_pt_BR, word);
			const int motion = adv_vocab_code(word, 0);
			const adv_trav *t = adv_map[game.loc];

			while (t->dest != -1 && t->verb != motion)
				++t;
			if (t->dest != -1 && form && !tried.count(form->show))
				j["saidas"].push_back(form->show);
		}
	}
	return j;
}

} // namespace advent
