#include "advent/host/achievements.hpp"

#include <algorithm>

namespace advent {

using nlohmann::json;

extern const unsigned char standard_achievements[];
extern const std::size_t standard_achievements_size;

namespace {

[[noreturn]] void bad(const std::string &id, const std::string &why)
{
	throw RuleError("conquista \"" + id + "\": " + why);
}

std::string text_of(const json &j, const char *key)
{
	return j.contains(key) && j[key].is_string() ? j[key].get<std::string>() : "";
}

void check_condition(const std::string &id, const json &c, bool individual)
{
	if (!c.is_object() || !c.contains("fato"))
		bad(id, "a condição precisa ser um objeto com \"fato\"");

	const std::string name = text_of(c, "fato");
	const auto fact = all_facts().find(name);

	if (fact == all_facts().end())
		bad(id, "não existe o fato \"" + name + "\"");
	for (const auto &[key, wanted] : c.items()) {
		if (key == "fato")
			continue;
		if (key == "quem") {
			if (!individual)
				bad(id, "\"quem\" é só para as individuais");
			if (!wanted.is_string() || !fact->second.people.count(wanted.get<std::string>()))
				bad(id, "o fato \"" + name + "\" não tem o grupo " + wanted.dump());
			continue;
		}
		if (!fact->second.values.count(key))
			bad(id, "o fato \"" + name + "\" não tem \"" + key + "\"");
		if (wanted.is_object()) {
			for (const auto &[bound, value] : wanted.items())
				if ((bound != "min" && bound != "max") || !value.is_number())
					bad(id, "\"" + key + "\": use {\"min\": 3} ou {\"max\": 29}");
			if (wanted.empty())
				bad(id, "\"" + key + "\": use {\"min\": 3} ou {\"max\": 29}");
		}
	}
}

bool matches(const json &condition, const Fact &fact)
{
	if (condition.is_null() || condition["fato"] != fact["fato"])
		return false;
	for (const auto &[key, wanted] : condition.items()) {
		static const json no = false;

		if (key == "fato" || key == "quem")
			continue;

		const json &value = fact.contains(key) ? fact[key] : no;

		if (wanted.is_object()) {
			if (!value.is_number() ||
			    (wanted.contains("min") && value.get<double>() < wanted["min"].get<double>()) ||
			    (wanted.contains("max") && value.get<double>() > wanted["max"].get<double>()))
				return false;
		} else if (wanted.is_array()) {
			if (std::find(wanted.begin(), wanted.end(), value) == wanted.end())
				return false;
		} else if (value != wanted) {
			return false;
		}
	}
	return true;
}

std::vector<std::string> group_of(const json &condition, const Fact &fact)
{
	const std::string group = text_of(condition, "quem");

	if (!fact.contains("pessoas") || !fact["pessoas"].contains(group))
		return {};
	return fact["pessoas"][group].get<std::vector<std::string>>();
}

Rule read_rule(const json &j)
{
	static const std::set<std::string> known = { "id", "nome", "texto", "tipo", "segredo", "discreta",
						     "quando", "zera", "vezes", "distintos", "conta",
						     "ativa" };
	Rule r;
	auto flag = [&](const char *key) {
		if (!j.contains(key))
			return false;
		if (!j[key].is_boolean())
			bad(r.id, std::string("\"") + key + "\": use true ou false");
		return j[key].get<bool>();
	};

	r.id = text_of(j, "id");
	for (const auto &[key, _] : j.items())
		if (!known.count(key))
			bad(r.id, "não existe \"" + key + "\"");
	r.name = text_of(j, "nome");
	r.text = text_of(j, "texto");
	if (r.name.empty() || r.text.empty())
		bad(r.id, "faltam \"nome\" e \"texto\"");

	const std::string kind = text_of(j, "tipo"), scope = text_of(j, "conta");

	if (kind != "individual" && kind != "coletiva")
		bad(r.id, "\"tipo\": use individual ou coletiva");
	r.individual = kind == "individual";
	if (j.contains("conta") && scope != "expedicao" && scope != "campanha")
		bad(r.id, "\"conta\": use expedicao ou campanha");
	r.campaign = scope == "campanha";
	r.secret = flag("segredo");
	r.quiet = flag("discreta");
	if (j.contains("vezes")) {
		if (!j["vezes"].is_number_integer() || j["vezes"] < 1 || j["vezes"] > 100'000)
			bad(r.id, "\"vezes\": use um número inteiro, de 1 a 100000");
		r.times = j["vezes"];
	}
	r.when = j.value("quando", json());
	check_condition(r.id, r.when, r.individual);
	if (r.individual && !r.when.contains("quem"))
		bad(r.id, "uma individual precisa de \"quem\" em \"quando\"");
	r.breaks = j.value("zera", json());
	if (!r.breaks.is_null())
		check_condition(r.id, r.breaks, r.individual);
	r.distinct = text_of(j, "distintos");
	if (j.contains("distintos") &&
	    !all_facts().at(r.when["fato"]).values.count(r.distinct))
		bad(r.id, "\"distintos\": o fato não tem \"" + r.distinct + "\"");
	return r;
}

} // namespace

std::string Rules::standard()
{
	return { standard_achievements, standard_achievements + standard_achievements_size };
}

std::shared_ptr<const Rules> Rules::make(const json &changes)
{
	auto rules = std::make_shared<Rules>();
	json all = json::parse(standard());

	if (!changes.is_null()) {
		if (!changes.is_array())
			throw RuleError("as conquistas precisam ser uma lista");
		for (const auto &change : changes) {
			const std::string id = change.is_object() ? text_of(change, "id") : "";

			if (id.empty() || id.size() > 60 ||
			    id.find_first_not_of("abcdefghijklmnopqrstuvwxyz0123456789-") != std::string::npos)
				bad(id, "\"id\": use letras minúsculas sem acento, números e \"-\"");

			auto old = std::find_if(all.begin(), all.end(),
						[&](const json &r) { return r["id"] == id; });

			if (old == all.end())
				all.push_back(change);
			else
				old->update(change);
		}
	}
	for (const auto &j : all) {
		if (j.contains("ativa") && !j["ativa"].is_boolean())
			bad(text_of(j, "id"), "\"ativa\": use true ou false");
		if (j.value("ativa", true))
			rules->rules_.push_back(read_rule(j));
	}
	for (std::size_t i = 0; i < rules->rules_.size(); ++i) {
		const Rule &r = rules->rules_[i];
		std::set<std::string> facts = { r.when["fato"] };

		if (!r.breaks.is_null())
			facts.insert(r.breaks["fato"]);
		for (const auto &fact : facts)
			rules->about_[fact].push_back(i);
	}
	return rules;
}

const std::vector<std::size_t> &Rules::about(const std::string &fact) const
{
	static const std::vector<std::size_t> none;
	auto found = about_.find(fact);

	return found == about_.end() ? none : found->second;
}

const Rule *Rules::find(const std::string &id) const
{
	for (const Rule &r : rules_)
		if (r.id == id)
			return &r;
	return nullptr;
}

// ---- progresso ----------------------------------------------------------------

void Progress::begin(int expedition)
{
	expedition_ = expedition;
	std::erase_if(now_, [&](const auto &c) { return !rules_->all()[c.first.first].campaign; });
	base_ = now_;
	entries_.clear();
	actions_ = 0;
}

void Progress::act(const std::vector<Fact> &facts, const std::string &action,
		   const std::set<std::string> &people)
{
	entries_.push_back({ true, action, facts });
	apply(entries_.back(), &people);
	++actions_;

	// O que já não se pode desfazer entra na base, e refazer a conta é sempre rápido
	while (actions_ > Expedition::undo_limit || (!entries_.empty() && !entries_.front().action)) {
		std::swap(now_, base_);
		apply(entries_.front(), nullptr);
		std::swap(now_, base_);
		actions_ -= entries_.front().action;
		entries_.pop_front();
	}
}

void Progress::note(const std::vector<Fact> &facts, const std::set<std::string> &people)
{
	if (facts.empty())
		return;
	entries_.push_back({ false, "", facts });
	apply(entries_.back(), &people);
}

// O que se contou nas ações desfeitas sai da conta. O que já se ganhou fica.
void Progress::undo(std::size_t count)
{
	for (std::size_t i = entries_.size(); count && i--;) {
		if (!entries_[i].action)
			continue;
		entries_.erase(entries_.begin() + static_cast<std::ptrdiff_t>(i));
		--actions_;
		--count;
	}
	now_ = base_;
	for (const Entry &e : entries_)
		apply(e, nullptr);
}

// people: quem participa, para as coletivas. nullptr só refaz a conta.
void Progress::apply(const Entry &entry, const std::set<std::string> *people)
{
	for (const Fact &fact : entry.facts) {
		if (fact.contains("tira")) {
			for (auto &[_, counter] : now_)
				for (const auto &value : fact["tira"])
					counter.values.erase(value.get<std::string>());
			continue;
		}
		for (const std::size_t i : rules_->about(fact["fato"])) {
			const Rule &rule = rules_->all()[i];
			std::vector<std::string> winners;

			if (matches(rule.breaks, fact)) {
				if (rule.breaks.contains("quem"))
					for (const auto &user : group_of(rule.breaks, fact))
						now_.erase({ i, user });
				else
					std::erase_if(now_, [&](const auto &c) { return c.first.first == i; });
			}
			if (!matches(rule.when, fact))
				continue;
			for (const auto &user : rule.individual ? group_of(rule.when, fact)
								: std::vector<std::string>{ "" }) {
				if (has(rule.id, user))
					continue;

				Counter &c = now_[{ i, user }];

				if (rule.distinct.empty()) {
					++c.n;
				} else {
					const json &value = fact.value(rule.distinct, json());

					if (value.is_array())
						for (const auto &v : value)
							c.values.insert(v.is_string() ? v.get<std::string>()
										      : v.dump());
					else if (!value.is_null())
						c.values.insert(value.is_string() ? value.get<std::string>()
										  : value.dump());
				}
				if (people && (rule.distinct.empty() ? c.n : static_cast<int>(c.values.size())) >=
						      rule.times)
					winners.push_back(user);
			}
			if (winners.empty())
				continue;
			held_[rule.id].insert(winners.begin(), winners.end());
			if (!rule.individual)
				winners.assign(people->begin(), people->end());
			due_.push_back(add(rule, winners, expedition_, entry.label));
		}
	}
}
Award &Progress::add(const Rule &rule, std::vector<std::string> people, int expedition,
		     const std::string &action)
{
	awards_.push_back({ rule.id, std::move(people), expedition, action,
			    awards_.empty() ? 1 : awards_.back().n + 1 });
	return awards_.back();
}

void Progress::granted(const json &line)
{
	const Rule *rule = rules_->find(text_of(line, "id"));
	std::vector<std::string> people, fresh;

	if (!rule) // foi desligada depois
		return;
	if (line.contains("quem") && line["quem"].is_array())
		people = line["quem"].get<std::vector<std::string>>();
	for (Award &a : due_)
		if (a.rule == rule->id)
			std::erase_if(a.people, [&](const auto &user) {
				return !rule->individual ||
				       std::find(people.begin(), people.end(), user) != people.end();
			});
	std::erase_if(due_, [&](const Award &a) {
		return a.rule == rule->id && (a.people.empty() || !rule->individual);
	});

	auto &held = held_[rule->id];

	for (const auto &user : rule->individual ? people : std::vector<std::string>{ "" })
		if (held.insert(user).second)
			fresh.push_back(user);
	if (!fresh.empty())
		add(*rule, rule->individual ? fresh : people, line.value("expedicao", expedition_),
		    text_of(line, "acao"));
}

void Progress::drop(int award, const std::string &user)
{
	for (Award &a : awards_)
		if (a.n == award)
			std::erase(a.people, user);
	std::erase_if(awards_, [&](const Award &a) {
		return a.n == award && a.people.empty() && rules_->find(a.rule)->individual;
	});
}

bool Progress::has(const std::string &rule, const std::string &user) const
{
	auto h = held_.find(rule);

	return h != held_.end() && h->second.count(user) > 0;
}

} // namespace advent
