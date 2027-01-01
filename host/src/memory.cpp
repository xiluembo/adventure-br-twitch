#include "advent/host/memory.hpp"

#include <algorithm>
#include <atomic>

#include "advent/host/hints.hpp"
#include "advent/host/names.hpp"
#include "advent/world.h"
#include "words.hpp"

namespace advent {

using nlohmann::json;

namespace {

constexpr std::size_t shown_names = 12, shown_awards = 8;

std::string text_of(const json &j, const char *key)
{
	return j.contains(key) && j[key].is_string() ? j[key].get<std::string>() : "";
}

int number_of(const json &j, const char *key)
{
	return j.contains(key) && j[key].is_number_integer() ? j[key].get<int>() : 0;
}

std::string title_of_place(const std::string &id)
{
	for (int look = 0; look <= ADV_LOOK_MAX; ++look)
		if (const Name *n = place_name(look); n && id == n->id)
			return n->title;
	return id;
}

std::string title_of_object(const std::string &id)
{
	for (int i = 1; i < ADV_MAXOBJ; ++i)
		if (object_id(i) == id)
			if (const Name *n = carried_name(i, 0))
				return n->title;
	return id;
}

std::string death_text(const std::string &cause)
{
	if (cause == "poco")
		return "Queda em um poço, no escuro";
	if (cause == "faca")
		return "Faca de anão";
	if (cause == "ponte")
		return "A ponte cedeu";
	if (cause == "anoes-acordados")
		return "Os anões acordaram";
	return "Ninguém sabe como";
}

std::string end_text(const std::string &end)
{
	return end == "vitoria" ? "Vitória" : end == "ruim" ? "Final ruim" : "Desistência";
}

// O que um fato diz no diário: tipo e texto. nullopt se não vale contar.
std::optional<std::pair<const char *, std::string>> tell(const Fact &f)
{
	const std::string what = text_of(f, "fato");

	if (what == "lugar" && f["novo"])
		return { { "lugar", title_of_place(f["lugar"]) } };
	if (what == "tesouro_achado")
		return { { "tesouro", "Tesouro: " + title_of_object(f["objeto"]) } };
	if (what == "tesouro_guardado")
		return { { "tesouro", "Tesouros na casa: " + std::to_string(f["total"].get<int>()) } };
	if (what == "morte")
		return { { "desastre", "Morte: " + death_text(f["causa"]) } };
	if (what == "ressurreicao")
		return { { "volta", "A expedição voltou à vida" } };
	if (what == "pirata_roubou")
		return { { "desastre", "O pirata levou os tesouros" } };
	if (what == "anao_morreu")
		return { { "feito", "Um anão a menos" } };
	if (what == "lampada_gasta")
		return { { "desastre", "A lâmpada acabou" } };
	if (what == "caverna_fechando")
		return { { "marco", "A caverna avisou que vai fechar" } };
	if (what == "caverna_fechou")
		return { { "marco", "A caverna fechou" } };
	if (what == "fim")
		return { { "marco", "Fim: " + end_text(f["final"]) } };
	if (what == "empate")
		return { { "votacao", "Empate" } };
	return std::nullopt;
}

} // namespace

void Memory::changed()
{
	static std::atomic<int> last;

	version_ = ++last;
}

void Memory::step(const Step &step)
{
	const std::vector<Fact> facts = observer_.step(step);
	static const json nothing = json::object();
	const json &line = step.line ? *step.line : nothing;

	changed();
	switch (step.kind) {
	case Step::Kind::began:
		expeditions_.push_back({});
		now().number = observer_.expedition();
		past_.clear();
		entries_ = json::array();
		seen_.clear();
		progress_.begin(observer_.expedition());
		break;
	case Step::Kind::played:
		past_.push_back(now());
		if (past_.size() > Expedition::undo_limit)
			past_.erase(past_.begin());
		if (!step.label.empty())
			++now().actions;
		break;
	case Step::Kind::undone: {
		const std::set<std::string> people = now().people; // estiveram aqui de qualquer jeito

		if (step.back <= past_.size()) {
			now() = past_[past_.size() - step.back];
			past_.resize(past_.size() - step.back);
			now().people = people;
		}
		progress_.undo(step.back);
		break;
	}
	case Step::Kind::restored:
		past_.clear();
		break;
	case Step::Kind::noted: {
		const std::string type = text_of(line, "t");

		if (type == "pessoa")
			names_[text_of(line, "id")] = text_of(line, "nome");
		else if (type == "vestigio")
			relic_line(line);
		else if (type == "conquista")
			progress_.granted(line);
		break;
	}
	}
	if (step.kind != Step::Kind::noted && line.contains("hora") && line["hora"].is_number_integer()) {
		now().last = line["hora"];
		if (!now().began)
			now().began = now().last;
	}
	count(facts);
	now().people.insert(observer_.people().begin(), observer_.people().end());

	// O que o streamer forçou acontece, mas não conta para conquistas
	if (step.kind == Step::Kind::played)
		progress_.act(text_of(line, "origem") == "forcado" ? std::vector<Fact>() : facts, step.label,
			      observer_.people());
	else if (step.kind == Step::Kind::noted)
		progress_.note(facts, observer_.people());
	write(step, facts);
}

void Memory::count(const std::vector<Fact> &facts)
{
	for (const Fact &f : facts) {
		const std::string what = text_of(f, "fato");

		if (what == "lugar" && f["novo"]) {
			++now().places;
		} else if (what == "tesouro_achado") {
			const std::string title = title_of_object(f["objeto"]);
			auto &list = now().treasures;

			if (std::find(list.begin(), list.end(), title) == list.end())
				list.push_back(title);
		} else if (what == "morte") {
			++now().deaths;
		} else if (what == "fim") {
			now().end = f["final"];
		} else if (what == "acao" && f.contains("votantes")) {
			++now().votes;
		}
	}
}

// Uma linha no diário, com identificadores: diary() os troca pelos nomes
void Memory::write(const Step &step, const std::vector<Fact> &facts)
{
	static const json nothing = json::object();
	const json &line = step.line ? *step.line : nothing;
	const std::string type = text_of(line, "t");
	json entry = { { "fatos", json::array() } };

	for (const Fact &f : facts)
		if (auto told = tell(f))
			entry["fatos"].push_back({ { "tipo", told->first }, { "texto", told->second } });
	if (line.contains("hora"))
		entry["hora"] = line["hora"];

	switch (step.kind) {
	case Step::Kind::began:
		entry["tipo"] = "comeco";
		break;
	case Step::Kind::played:
		if (step.label.empty()) {
			if (entry["fatos"].empty())
				return;
			entry["tipo"] = "continuacao";
			break;
		}
		entry["tipo"] = "acao";
		entry["n"] = now().actions;
		entry["acao"] = step.label;
		entry["origem"] = text_of(line, "origem");
		if (line.contains("quem"))
			entry["quem"] = line["quem"];
		if (line.contains("votos") && line["votos"].is_object()) {
			std::map<std::string, int> counts;

			for (const auto &[_, option] : line["votos"].items())
				if (option.is_string())
					++counts[option.get<std::string>()];
			entry["votos"] = counts;
		}
		break;
	case Step::Kind::undone: {
		std::size_t left = step.back;

		for (std::size_t i = entries_.size(); left && i--;)
			if ((entries_[i]["tipo"] == "acao" || entries_[i]["tipo"] == "continuacao") &&
			    !entries_[i].contains("desfeita")) {
				entries_[i]["desfeita"] = true;
				--left;
			}
		entry["tipo"] = "desfazer";
		entry["quantas"] = step.back;
		if (line.contains("quem"))
			entry["quem"] = line["quem"];
		break;
	}
	case Step::Kind::restored:
		entry["tipo"] = "salto";
		break;
	case Step::Kind::noted:
		if (type == "conquista") {
			const Rule *rule = progress_.rules().find(text_of(line, "id"));

			if (!rule || rule->quiet) // seria uma linha por pessoa nova
				return;
			entry["tipo"] = "conquista";
			entry["nome"] = rule->name;
			entry["texto"] = rule->text;
			if (rule->individual)
				entry["quem"] = line.value("quem", json::array());
		} else if (type == "vestigio" && text_of(line, "faz") == "acha") {
			const Relic *found = relic(number_of(line, "expedicao"), number_of(line, "n"));

			if (!found) // foi apagado depois
				return;
			entry["tipo"] = "vestigio";
			entry["texto"] = found->text;
			entry["de"] = found->expedition;
			if (!found->author.empty())
				entry["quem"] = json::array({ found->author });
		} else if (type == "dica") {
			const auto &all = all_hints();
			auto hint = std::find_if(all.begin(), all.end(),
						 [&](const Hint &h) { return text_of(line, "qual") == h.id; });

			if (hint == all.end())
				return;
			entry["tipo"] = "dica";
			entry["texto"] = answer_of(*hint);
			entry["quem"] = json::array({ text_of(line, "quem") });
		} else if (type == "empate") {
			entry["tipo"] = "empate";
			if (line.contains("entre"))
				entry["entre"] = line["entre"];
		} else {
			return;
		}
		break;
	}
	entries_.push_back(std::move(entry));
}

// ---- vestígios ----------------------------------------------------------------

void Memory::relic_line(const json &line)
{
	const std::string what = text_of(line, "faz");
	const int n = number_of(line, "n");
	int expedition = number_of(line, "expedicao");

	if (!expedition)
		expedition = observer_.expedition();

	auto old = std::find_if(relics_.begin(), relics_.end(), [&](const Relic &r) {
		return r.expedition == expedition && r.n == n;
	});

	if (what == "escreve")
		relics_.push_back({ expedition, n, text_of(line, "lugar"), text_of(line, "texto"),
				    text_of(line, "quem"), false });
	else if (what == "esquece")
		std::erase_if(relics_, [&](const Relic &r) { return r.author == text_of(line, "quem"); });
	else if (what == "acha")
		seen_.insert({ expedition, n });
	else if (old != relics_.end() && what == "aprova")
		old->approved = true;
	else if (old != relics_.end() && what == "apaga")
		relics_.erase(old);
}

std::vector<Relic> Memory::pending() const
{
	std::vector<Relic> all;

	for (const Relic &r : relics_)
		if (!r.approved)
			all.push_back(r);
	return all;
}

const Relic *Memory::relic(int expedition, int n) const
{
	for (const Relic &r : relics_)
		if (r.expedition == expedition && r.n == n)
			return &r;
	return nullptr;
}

int Memory::next_relic() const
{
	int n = 0;

	for (const Relic &r : relics_)
		if (r.expedition == observer_.expedition())
			n = std::max(n, r.n);
	return n + 1;
}

bool Memory::wrote_relics(const std::string &user) const
{
	return std::any_of(relics_.begin(), relics_.end(),
			   [&](const Relic &r) { return r.author == user; });
}

std::vector<Relic> Memory::relics_at(const std::string &place) const
{
	std::vector<Relic> all;

	for (const Relic &r : relics_)
		if (r.approved && r.place == place && r.expedition != observer_.expedition() &&
		    !seen_.count({ r.expedition, r.n }))
			all.push_back(r);
	return all;
}

// ---- para mostrar -------------------------------------------------------------

std::string Memory::name(const std::string &user) const
{
	auto n = names_.find(user);

	return n == names_.end() ? "alguém" : n->second;
}

std::string Memory::find_person(const std::string &folded) const
{
	for (const auto &[user, name] : names_)
		if (fold(name) == folded && !user.starts_with("anonimo-"))
			return user;
	return "";
}

json Memory::names(const json &users) const
{
	json list = json::array();

	for (const auto &user : users)
		if (user.is_string())
			list.push_back(name(user));
	return list;
}

json Memory::summary(const Summary &e) const
{
	json j = { { "n", e.number },	     { "acoes", e.actions },
		   { "lugares", e.places },  { "mortes", e.deaths },
		   { "votacoes", e.votes },  { "tesouros", e.treasures },
		   { "fim", e.end.empty() ? json() : json(e.end) },
		   { "pessoas", e.people.size() } };

	j["comeco"] = e.began ? json(*e.began) : json();
	j["ultima"] = e.last ? json(*e.last) : json();
	return j;
}

json Memory::diary() const
{
	json j = json::object();

	if (expeditions_.empty())
		return j;
	j = summary(expeditions_.back());
	j["participantes"] = names(json(expeditions_.back().people));
	j["passos"] = entries_;
	for (auto &entry : j["passos"])
		if (entry.contains("quem"))
			entry["quem"] = names(entry["quem"]);
	return j;
}

json Memory::summaries() const
{
	json all = json::array();

	for (const auto &e : expeditions_)
		all.push_back(summary(e));
	return all;
}

// Cada conquista uma vez, com quem a obteve por último: numa live grande, são muitos nomes
json Memory::achievements() const
{
	json j = { { "obtidas", json::array() },
		   { "faltam", json::array() },
		   { "recentes", json::array() },
		   { "secretas", 0 } };
	std::map<std::string, std::vector<const Award *>> held;
	auto last = [&](const std::vector<std::string> &people) {
		json list = json::array();

		for (std::size_t i = people.size() - std::min(people.size(), shown_names); i < people.size(); ++i)
			list.push_back(name(people[i]));
		return list;
	};

	for (const Award &a : progress_.awards()) {
		const Rule &rule = *progress_.rules().find(a.rule);

		held[a.rule].push_back(&a);
		if (!rule.quiet)
			j["recentes"].push_back({ { "n", a.n },
						  { "id", rule.id },
						  { "nome", rule.name },
						  { "texto", rule.text },
						  { "quem", rule.individual ? last(a.people) : json::array() } });
	}
	while (j["recentes"].size() > shown_awards)
		j["recentes"].erase(j["recentes"].begin());

	for (const Rule &rule : progress_.rules().all()) {
		json shown = { { "id", rule.id },
			       { "nome", rule.name },
			       { "texto", rule.text },
			       { "individual", rule.individual } };
		auto h = held.find(rule.id);

		if (h != held.end()) {
			std::vector<std::string> people;

			for (const Award *a : h->second)
				people.insert(people.end(), a->people.begin(), a->people.end());
			shown["expedicao"] = h->second.front()->expedition;
			shown["acao"] = h->second.front()->action;
			shown["quem"] = last(people);
			shown["quantas"] = people.size();
			j["obtidas"].push_back(std::move(shown));
		} else if (rule.secret) {
			j["secretas"] = j["secretas"].get<int>() + 1;
		} else {
			j["faltam"].push_back(std::move(shown));
		}
	}
	return j;
}

json Memory::inscriptions() const
{
	json all = json::array();

	for (const Relic &r : relics_)
		all.push_back({ { "codigo", std::to_string(r.expedition) + "." + std::to_string(r.n) },
				{ "texto", r.text },
				{ "quem", r.author.empty() ? "" : name(r.author) },
				{ "lugar", title_of_place(r.place) },
				{ "aprovada", r.approved } });
	return all;
}

std::string Memory::recap(int number) const
{
	for (const Summary &e : expeditions_) {
		if (e.number != number)
			continue;

		std::string text = plural(static_cast<std::size_t>(e.actions), "ação", "ações") + ", " +
				   plural(static_cast<std::size_t>(e.places), "lugar visto", "lugares vistos");

		if (e.deaths)
			text += ", " + plural(static_cast<std::size_t>(e.deaths), "morte", "mortes");
		if (!e.people.empty())
			text += ", " + plural(e.people.size(), "participante", "participantes");
		text += ".";
		if (!e.treasures.empty()) {
			text += " Tesouros vistos: ";
			for (std::size_t i = 0; i < e.treasures.size() && i < 5; ++i)
				text += (i ? ", " : "") + e.treasures[i];
			if (e.treasures.size() > 5)
				text += " e mais " + std::to_string(e.treasures.size() - 5);
			text += ".";
		}
		if (!e.end.empty())
			text += " " + end_text(e.end) + ".";
		return text;
	}
	return "";
}

std::string Memory::last_actions(std::size_t count) const
{
	std::vector<std::string> last;
	std::string text;

	for (std::size_t i = entries_.size(); i-- && last.size() < count;)
		if (entries_[i]["tipo"] == "acao" && !entries_[i].contains("desfeita"))
			last.push_back(entries_[i]["acao"]);
	for (auto a = last.rbegin(); a != last.rend(); ++a)
		text += (text.empty() ? "" : ", ") + *a;
	return text;
}

std::string Memory::earned_by(const std::string &user) const
{
	std::vector<std::string> list;
	std::string text;

	for (const Award &a : progress_.awards())
		if (std::find(a.people.begin(), a.people.end(), user) != a.people.end())
			list.push_back(progress_.rules().find(a.rule)->name);
	for (std::size_t i = 0; i < list.size() && i < 12; ++i)
		text += (i ? ", " : "") + list[i];
	if (list.size() > 12)
		text += " e mais " + std::to_string(list.size() - 12);
	return list.empty() ? "" : plural(list.size(), "conquista: ", "conquistas: ") + text;
}

Memory Memory::reader() const
{
	Memory empty(rules_);

	empty.names_ = names_;
	empty.relics_ = relics_;
	return empty;
}

json read_diary(const std::filesystem::path &path, const Memory &reader)
{
	Memory memory = reader;
	Expedition::Options options;
	Expedition::Recovery info;

	options.watch = [&](const Step &step) { memory.step(step); };
	return Expedition::look(path, options, info) ? memory.diary() : json::object();
}

} // namespace advent
