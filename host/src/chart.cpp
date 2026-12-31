#include "advent/host/chart.hpp"

#include <algorithm>
#include <cstdlib>
#include <set>
#include <tuple>

#include "advent/host/names.hpp"

namespace advent {

using nlohmann::json;

namespace {

const std::pair<Charting, const char *> chartings[] = {
	{ Charting::automatic, "automatico" },
	{ Charting::assisted, "assistido" },
	{ Charting::manual, "manual" },
};

// Quem representa cada lugar. Quem não foi unido a nenhum representa a si mesmo.
struct Roots {
	const Map &map;
	std::map<int, int> groups;

	int operator()(int id) const
	{
		int now = map.resolve(id);
		auto g = groups.find(now);

		return g == groups.end() ? now : g->second;
	}
};

int integer(const json &change, const char *key)
{
	auto v = change.find(key);

	return v != change.end() && v->is_number_integer() ? v->get<int>() : 0;
}

std::string text(const json &change, const char *key)
{
	auto v = change.find(key);

	return v != change.end() && v->is_string() ? v->get<std::string>() : "";
}

bool known_mark(const std::string &mark)
{
	return std::any_of(Chart::marks().begin(), Chart::marks().end(),
			   [&](const auto &m) { return m.first == mark; });
}

} // namespace

const char *name_of(Charting charting)
{
	for (const auto &[value, name] : chartings)
		if (value == charting)
			return name;
	return "";
}

bool parse_charting(const std::string &s, Charting &charting)
{
	std::string word = s == "automatica" ? "automatico" : s == "assistida" ? "assistido" : s;

	for (const auto &[value, name] : chartings) {
		if (word == name) {
			charting = value;
			return true;
		}
	}
	return false;
}

const std::vector<std::pair<std::string, std::string>> &Chart::marks()
{
	static const std::vector<std::pair<std::string, std::string>> all = {
		{ "perigo", "perigo" },   { "tesouro", "tesouro" }, { "agua", "água" },
		{ "saida", "saída" },     { "magica", "mágica" },   { "voltar", "voltar aqui" },
		{ "duvida", "dúvida" },
	};

	return all;
}

template <class F> void Chart::each_place(F f)
{
	std::erase_if(titles_, [&](const Title &t) { return f(t.place); });
	std::erase_if(notes_, [&](const Note &n) { return f(n.place); });
	std::erase_if(marks_, [&](const Mark &m) { return f(m.place); });
	std::erase_if(lines_, [&](const Line &l) { return f(l.from) || f(l.to); });
	std::erase_if(cuts_, [&](const Cut &c) { return f(c.from); });
	std::erase_if(pairs_, [&](const Pair &p) { return f(p.a) || f(p.b); });
	std::erase_if(spots_, [&](const Spot &s) { return f(s.place); });
	std::erase_if(drawn_, [&](const auto &d) { return f(d.first); });
}

void Chart::forget_after(const Map &map)
{
	each_place([&](int place) { return place >= map.next(); });
}

std::map<int, int> Chart::groups(const Map &map) const
{
	std::map<int, int> leader;
	std::map<int, std::vector<int>> members;
	auto find = [&](int id) {
		auto at = leader.find(id);

		return at == leader.end() ? id : at->second;
	};

	for (const Pair &p : pairs_) {
		int a = find(map.resolve(p.a)), b = find(map.resolve(p.b));

		if (!a || !b || a == b)
			continue;
		if (members[a].empty())
			members[a] = { a };
		if (members[b].empty())
			members[b] = { b };

		// Um palpite no escuro pode ter virado outra coisa depois
		bool possible = true;

		for (int i : members[a])
			for (int j : members[b])
				possible &= Map::may_be_same(map.find(i)->look, map.find(j)->look);
		if (!possible)
			continue;
		for (int id : members[b]) {
			members[a].push_back(id);
			leader[id] = a;
		}
		leader[a] = a;
		members.erase(b);
	}

	// Representa o que diz mais: um texto que só serve para ele, depois qualquer texto
	auto worth = [&](int id) {
		const Map::Place *p = map.find(id);

		return std::pair(!p->look ? 2 : Map::ambiguous(p->look) ? 1 : 0, id);
	};
	std::map<int, int> roots;

	for (const auto &[_, all] : members) {
		if (all.size() < 2)
			continue;
		int root = *std::min_element(all.begin(), all.end(),
					     [&](int a, int b) { return worth(a) < worth(b); });

		for (int id : all)
			roots[id] = root;
	}
	return roots;
}

std::string Chart::refuse(const json &change, const Map &map) const
{
	const std::string what = text(change, "faz");
	Roots root{ map, groups(map) };
	auto missing = [&](const char *key) { return !map.resolve(integer(change, key)); };
	const char *const no_place = "Não há lugar com esse número no mapa.";

	if (what == "modo") {
		Charting c;

		return parse_charting(text(change, "modo"), c)
			       ? ""
			       : "Modos do mapa: automático, assistido e manual.";
	}
	if (what == "esquece")
		return "";
	if (what == "apaga")
		return author_of_note(integer(change, "nota")).empty() ? "Não há nota com esse número."
								       : "";
	if (what == "liga") {
		if (missing("de") || missing("para"))
			return no_place;
		if (text(change, "palavra").empty())
			return "Falta a palavra do caminho.";
		return lines_.size() < max_lines ? "" : "O mapa já tem caminhos demais.";
	}
	if (what == "corta")
		return missing("de")                       ? no_place
		       : text(change, "palavra").empty() ? "Falta a palavra do caminho."
							   : "";
	if (missing("lugar"))
		return no_place;

	const int place = root(integer(change, "lugar"));

	if (what == "nome" || what == "nota") {
		if (text(change, "texto").empty())
			return "Falta o texto.";
		if (what == "nome")
			return "";
		if (notes_.size() >= max_notes)
			return "O mapa já tem notas demais.";
		return std::count_if(notes_.begin(), notes_.end(),
				     [&](const Note &n) { return root(n.place) == place; }) <
				       static_cast<std::ptrdiff_t>(max_notes_here)
			       ? ""
			       : "Este lugar já tem notas demais.";
	}
	if (what == "marca" || what == "desmarca") {
		std::string list;

		if (known_mark(text(change, "marca")))
			return "";
		for (const auto &[_, name] : marks())
			list += (list.empty() ? "" : ", ") + name;
		return "Marcas: " + list + ".";
	}
	if (what == "une") {
		if (missing("com"))
			return no_place;

		const int other = root(integer(change, "com"));

		if (place == other)
			return "Já são o mesmo lugar no mapa.";
		for (const auto &p : map.places())
			for (const auto &q : map.places())
				if (root(p.id) == place && root(q.id) == other &&
				    !Map::may_be_same(p.look, q.look))
					return "O jogo descreve os dois de jeitos diferentes.";
		return "";
	}
	if (what == "separa")
		return root.groups.count(map.resolve(integer(change, "lugar")))
			       ? ""
			       : "Este lugar não foi unido a nenhum outro.";
	if (what == "move")
		return std::abs(integer(change, "x")) <= max_distance &&
				       std::abs(integer(change, "y")) <= max_distance
			       ? ""
			       : "Longe demais.";
	if (what == "apaga_nome")
		return title(place, map).empty() ? "Este lugar não tem nome dado por vocês." : "";
	return what == "desenha" ? "" : "Não conheço essa mudança.";
}

bool Chart::apply(const json &change, const Map &map)
{
	if (!change.is_object() || !refuse(change, map).empty())
		return false;

	const std::string what = text(change, "faz"), user = text(change, "quem");
	const int place = map.resolve(integer(change, "lugar"));
	Roots root{ map, groups(map) };
	auto here = [&](int id) { return root(id) == root(place); };

	if (what == "modo") {
		parse_charting(text(change, "modo"), charting_);
	} else if (what == "nome") {
		std::erase_if(titles_, [&](const Title &t) { return here(t.place); });
		titles_.push_back({ place, text(change, "texto"), user });
	} else if (what == "apaga_nome") {
		std::erase_if(titles_, [&](const Title &t) { return here(t.place); });
	} else if (what == "nota") {
		notes_.push_back({ next_note_++, place, text(change, "texto"), user });
	} else if (what == "apaga") {
		std::erase_if(notes_, [&](const Note &n) { return n.n == integer(change, "nota"); });
	} else if (what == "marca" || what == "desmarca") {
		std::string mark = text(change, "marca");

		std::erase_if(marks_, [&](const Mark &m) { return here(m.place) && m.mark == mark; });
		if (what == "marca")
			marks_.push_back({ place, mark, user });
	} else if (what == "desenha") {
		if (std::none_of(drawn_.begin(), drawn_.end(),
				 [&](const auto &d) { return here(d.first); }))
			drawn_.push_back({ place, user });
	} else if (what == "liga" || what == "corta") {
		const int from = map.resolve(integer(change, "de")), to = map.resolve(integer(change, "para"));
		const std::string word = text(change, "palavra");

		std::erase_if(cuts_, [&](const Cut &c) {
			return root(c.from) == root(from) && c.word == word;
		});
		std::erase_if(lines_, [&](const Line &l) {
			return root(l.from) == root(from) && l.word == word &&
			       (what == "corta" || root(l.to) == root(to));
		});
		if (what == "liga")
			lines_.push_back({ from, to, word, user });
		else
			cuts_.push_back({ from, word, user });
	} else if (what == "une") {
		pairs_.push_back({ place, map.resolve(integer(change, "com")), user });
	} else if (what == "separa") {
		std::vector<int> rest;
		std::string who;

		for (const auto &[id, leader] : root.groups)
			if (leader == root(place) && id != place)
				rest.push_back(id);
		std::erase_if(pairs_, [&](const Pair &p) {
			bool gone = here(p.a);

			if (gone)
				who = p.user;
			return gone;
		});
		for (std::size_t i = 1; i < rest.size(); ++i) // os outros continuam juntos
			pairs_.push_back({ rest[0], rest[i], who });
	} else if (what == "move") {
		std::erase_if(spots_, [&](const Spot &s) { return here(s.place); });
		spots_.push_back({ place, integer(change, "x"), integer(change, "y") });
	} else if (what == "esquece") {
		auto theirs = [&](const auto &x) { return x.user == user; };

		std::erase_if(titles_, theirs);
		std::erase_if(notes_, theirs);
		std::erase_if(marks_, theirs);
		std::erase_if(lines_, theirs);
		std::erase_if(cuts_, theirs);
		std::erase_if(pairs_, theirs);
		std::erase_if(drawn_, [&](const auto &d) { return d.second == user; });
	}
	return true;
}

std::string Chart::title(int place, const Map &map) const
{
	Roots root{ map, groups(map) };

	for (const Title &t : titles_)
		if (root(t.place) == root(place))
			return t.text;
	return "";
}

std::string Chart::author_of_title(int place, const Map &map) const
{
	Roots root{ map, groups(map) };

	for (const Title &t : titles_)
		if (root(t.place) == root(place))
			return t.user;
	return "";
}

std::string Chart::author_of_note(int note) const
{
	for (const Note &n : notes_)
		if (n.n == note)
			return n.user;
	return "";
}

std::vector<std::string> Chart::notes(int place, const Map &map) const
{
	Roots root{ map, groups(map) };
	std::vector<std::string> all;

	for (const Note &n : notes_)
		if (root(n.place) == root(place))
			all.push_back(n.text);
	return all;
}

json Chart::draw(const Map &map, const std::map<std::string, std::string> &names) const
{
	struct Shown {
		json place;
		std::set<std::string> dead_ends;
		int x = 0, y = 0;
		bool moved = false;
	};
	Roots root{ map, groups(map) };
	std::map<int, Shown> shown; // em ordem de número
	const bool manual = charting_ == Charting::manual;
	auto name = [&](const std::string &user) {
		auto n = names.find(user);

		return n == names.end() ? "?" : n->second;
	};

	if (manual) {
		auto show = [&](int id) {
			if (int r = root(id))
				shown[r];
		};

		for (const auto &d : drawn_)
			show(d.first);
		for (const Title &t : titles_)
			show(t.place);
		for (const Note &n : notes_)
			show(n.place);
		for (const Mark &m : marks_)
			show(m.place);
		for (const Line &l : lines_) {
			show(l.from);
			show(l.to);
		}
	} else {
		for (const auto &p : map.places())
			shown[root(p.id)];
	}

	for (const auto &p : map.places()) {
		auto at = shown.find(root(p.id));

		if (at == shown.end())
			continue;
		Shown &s = at->second;

		if (p.id == at->first) {
			const Name *n = place_name(p.look);

			s.place = { { "n", p.id },
				    { "id", n->id },
				    { "nome", n->title },
				    { "apelido", "" },
				    { "talvez", Map::ambiguous(p.look) },
				    { "unidos", json::array() },
				    { "notas", json::array() },
				    { "marcas", json::array() } };
			s.x = p.x;
			s.y = p.y;
		}
		if (!manual)
			s.dead_ends.insert(p.dead_ends.begin(), p.dead_ends.end());
	}
	for (const auto &[id, leader] : root.groups)
		if (id != leader && shown.count(leader))
			shown[leader].place["unidos"].push_back(id);
	for (const Title &t : titles_)
		if (auto s = shown.find(root(t.place)); s != shown.end())
			s->second.place["apelido"] = t.text;
	for (const Note &n : notes_)
		if (auto s = shown.find(root(n.place)); s != shown.end())
			s->second.place["notas"].push_back(
				{ { "n", n.n }, { "texto", n.text }, { "autor", name(n.user) } });
	for (const Mark &m : marks_)
		if (auto s = shown.find(root(m.place)); s != shown.end()) {
			auto &list = s->second.place["marcas"];

			if (std::find(list.begin(), list.end(), m.mark) == list.end())
				list.push_back(m.mark);
		}
	for (const Spot &p : spots_)
		if (auto s = shown.find(root(p.place)); s != shown.end()) {
			s->second.x = p.x;
			s->second.y = p.y;
			s->second.moved = true;
		}

	// Quem foi arrastado fica onde puseram; os outros dão lugar
	std::set<std::pair<int, int>> taken;

	for (bool moved : { true, false }) {
		for (auto &[_, s] : shown) {
			if (s.moved != moved)
				continue;
			std::tie(s.x, s.y) = nearest_free(s.x, s.y, [&](int x, int y) {
				return taken.count({ x, y }) > 0;
			});
			taken.insert({ s.x, s.y });
		}
	}

	// Cada resultado de cada palavra: a mesma pode ter dado em lugares diferentes
	using Key = std::tuple<int, int, std::string>;
	std::set<Key> seen, wanted;
	std::map<std::tuple<int, int, std::string>, std::set<std::string>> ways;
	auto was_cut = [&](int from, const std::string &word) {
		return std::any_of(cuts_.begin(), cuts_.end(), [&](const Cut &c) {
			return root(c.from) == from && c.word == word;
		});
	};

	for (const auto &w : map.ways())
		for (const auto &word : w.words)
			seen.insert({ root(w.from), root(w.to), word });
	for (const Line &l : lines_)
		if (root(l.from) && root(l.to))
			wanted.insert({ root(l.from), root(l.to), l.word });
	for (const auto &[from, to, word] : wanted)
		ways[{ from, to, seen.count({ from, to, word }) ? "visto" : "palpite" }].insert(word);
	if (!manual)
		for (const auto &[from, to, word] : seen)
			if (!wanted.count({ from, to, word }) && !was_cut(from, word))
				ways[{ from, to,
				       charting_ == Charting::assisted ? "esboco" : "visto" }]
					.insert(word);

	json places = json::array(), paths = json::array();
	const int current = root(map.current());

	for (auto &[id, s] : shown) {
		s.place["x"] = s.x;
		s.place["y"] = s.y;
		s.place["sem_saida"] = s.dead_ends;
		places.push_back(std::move(s.place));
	}
	for (const auto &[way, words] : ways) {
		const auto &[from, to, kind] = way;

		paths.push_back({ { "de", from }, { "para", to }, { "tipo", kind }, { "palavras", words } });
	}
	return { { "modo", name_of(charting_) },
		 { "lugares", places },
		 { "caminhos", paths },
		 { "atual", shown.count(current) ? current : 0 } };
}

} // namespace advent
