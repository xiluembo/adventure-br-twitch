#include "advent/host/map.hpp"

#include <algorithm>
#include <cstdlib>
#include <tuple>
#include <utility>

#include "advent/world.h"

namespace advent {
namespace {

// As duas florestas e as duas janelas têm textos longos diferentes e um curto igual
enum { ALIKE = 42, DEAD_END = 46, CANYON = 119, FOREST = 141, WINDOW = 142 };

int short_of(int look)
{
	return look == 5 || look == 6 ? FOREST : look == 35 || look == 110 ? WINDOW : look;
}

// Pode ser o mesmo lugar, pelo que cada texto diz?
bool compatible(int a, int b)
{
	return a == b || (short_of(a) == short_of(b) && (a > ADV_MAXLOC || b > ADV_MAXLOC));
}

std::pair<int, int> direction(int motion)
{
	switch (motion) {
	case 45: return { 0, -1 };
	case 46: return { 0, 1 };
	case 43: return { 1, 0 };
	case 44: return { -1, 0 };
	case 47: return { 1, -1 };
	case 48: return { 1, 1 };
	case 49: return { -1, 1 };
	case 50: return { -1, -1 };
	case 29: return { 1, -1 }; // para cima e para baixo não há lugar em um desenho plano
	case 30: return { -1, 1 };
	}
	return { 1, 0 };
}

} // namespace

std::pair<int, int> nearest_free(int x, int y, const std::function<bool(int, int)> &taken)
{
	int cx = x, cy = y;

	for (int r = 1; taken(x, y); ++r) {
		int best = -1;

		for (int j = -r; j <= r; ++j) {
			for (int i = -r; i <= r; ++i) {
				int far = i * i + j * j;

				if (std::max(std::abs(i), std::abs(j)) != r ||
				    taken(cx + i, cy + j) || (best >= 0 && far >= best))
					continue;
				best = far;
				x = cx + i;
				y = cy + j;
			}
		}
	}
	return { x, y };
}

bool Map::may_be_same(int a, int b) { return !a || !b || compatible(a, b); }

int Map::resolve(int id) const
{
	for (auto next = became_.find(id); next != became_.end(); next = became_.find(id))
		id = next->second;
	return find(id) ? id : 0;
}

bool Map::ambiguous(int look)
{
	return look == 0 || look == ALIKE || look == DEAD_END || look == CANYON ||
	       look == FOREST || look == WINDOW;
}

const Map::Place *Map::find(int id) const
{
	auto p = std::find_if(places_.begin(), places_.end(),
			      [&](const Place &q) { return q.id == id; });

	return p == places_.end() ? nullptr : &*p;
}

Map::Place *Map::find(int id)
{
	auto p = std::find_if(places_.begin(), places_.end(),
			      [&](const Place &q) { return q.id == id; });

	return p == places_.end() ? nullptr : &*p;
}

// O lugar que só pode ser este, ou 0
int Map::known(int look) const
{
	int found = 0, count = 0;

	if (look == FOREST || look == WINDOW) {
		for (const auto &p : places_) {
			if (p.look == look)
				return p.id; // "uma das duas", já no mapa
			if (short_of(p.look) == look) {
				found = p.id;
				++count;
			}
		}
		return count == 1 ? found : 0; // o texto curto só aparece em lugar já visto
	}
	if (ambiguous(look))
		return 0;
	for (const auto &p : places_)
		if (p.look == look)
			return p.id;
	return 0;
}

int Map::add(int look, int from, int motion)
{
	auto taken = [&](int x, int y) {
		return std::any_of(places_.begin(), places_.end(),
				   [&](const Place &p) { return p.x == x && p.y == y; });
	};
	int x = 0, y = 0;

	if (places_.size() >= max_places)
		return 0;
	if (const Place *p = find(from)) {
		auto [dx, dy] = direction(motion);

		x = p->x + dx;
		y = p->y + dy;
		for (int i = 0; i < 2 && taken(x, y); ++i) {
			x += dx;
			y += dy;
		}
	} else if (!places_.empty()) { // um pedaço solto, ao lado do resto
		for (const auto &q : places_)
			x = std::max(x, q.x + 3);
	}
	std::tie(x, y) = nearest_free(x, y, taken);
	places_.push_back({ next_, look, x, y, {} });
	return next_++;
}

void Map::link(int from, const std::string &word, int to)
{
	auto w = std::find_if(ways_.begin(), ways_.end(),
			      [&](const Way &q) { return q.from == from && q.to == to; });

	if (!from || !to)
		return;
	if (from == to) { // andou e continuou no mesmo lugar
		find(from)->dead_ends.insert(word);
		return;
	}
	if (w == ways_.end())
		w = ways_.insert(ways_.end(), { from, to, {} });
	w->words.insert(word);
}

// Desfaz um palpite. O lugar que ficar sem nenhuma ligação sai do mapa.
void Map::unlink(int from, const std::string &word, int to)
{
	auto w = std::find_if(ways_.begin(), ways_.end(),
			      [&](const Way &q) { return q.from == from && q.to == to; });

	if (w != ways_.end()) {
		w->words.erase(word);
		if (w->words.empty())
			ways_.erase(w);
	}
	if (std::none_of(ways_.begin(), ways_.end(),
			 [&](const Way &q) { return q.from == to || q.to == to; }))
		std::erase_if(places_, [&](const Place &p) { return p.id == to; });
}

void Map::arrive(int id, int from, const std::string &word)
{
	previous_ = from;
	current_ = id;
	origin_ = from;
	word_ = word;
}

void Map::walk(const std::string &word, int motion, int look)
{
	int from = current_, to = 0;

	if (!find(from)) {
		jump(look);
		return;
	}
	if (motion == BACK) { // não é uma saída com nome: só volta
		const Place *p = find(previous_);

		if (p && (compatible(p->look, look) || !look || !p->look)) {
			to = p->id;
			current_ = to;
			previous_ = from;
			origin_ = 0;
			if (p->look != look)
				look_again(look);
			return;
		}
		jump(look);
		previous_ = from;
		return;
	}
	auto same = [&](int id) {
		auto s = same_.find(id);

		return s == same_.end() ? id : s->second;
	};

	for (const auto &w : ways_) { // da outra vez, o mesmo caminho deu aqui
		const Place *p = find(w.to);

		if (same(w.from) != same(from) || !w.words.count(word))
			continue;
		if (p->look == look || !look || (compatible(p->look, look) && !to))
			to = p->id;
		if (p->look == look)
			break;
	}
	if (!to)
		to = known(look);
	if (!to)
		to = add(look, from, motion);
	link(from, word, to);
	arrive(to, from, word);
}

void Map::look_again(int look)
{
	Place *p = find(current_);

	if (!p) {
		jump(look);
		return;
	}
	if (!look || p->look == look || short_of(p->look) == look)
		return;
	if (p->look && !compatible(p->look, look)) {
		jump(look);
		return;
	}

	// O texto agora diz mais: era o escuro, ou "uma das duas"
	int old = p->id, from = origin_, to = known(look);
	std::string word = word_;

	if (!to) {
		if (p->look == 0) {
			p->look = look;
			return;
		}
		to = add(look, from, 0);
		if (!to)
			return;
	}
	if (from) {
		link(from, word, to);
		unlink(from, word, old);
	} else {
		unlink(0, "", old);
	}
	if (!find(old))
		became_[old] = to;
	arrive(to, from, word);
}

void Map::blocked(const std::string &word)
{
	if (Place *p = find(current_))
		p->dead_ends.insert(word);
}

void Map::jump(int look)
{
	int to = known(look);

	arrive(to ? to : add(look, 0, 0), 0, "");
}

void Map::lose() { arrive(0, 0, ""); }

} // namespace advent
