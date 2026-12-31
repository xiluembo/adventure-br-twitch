// As conquistas: regras em dados, sobre fatos. Não tocam no jogo nem na pontuação dele.
#pragma once

#include <deque>
#include <map>
#include <memory>
#include <set>
#include <stdexcept>
#include <string>
#include <utility>
#include <vector>

#include <nlohmann/json.hpp>

#include "advent/host/facts.hpp"

namespace advent {

struct RuleError : std::runtime_error {
	using std::runtime_error::runtime_error;
};

struct Rule {
	std::string id, name, text;
	bool individual = false;
	bool secret = false;   // nome e condição só aparecem depois de obtida
	bool quiet = false;    // não é anunciada no chat
	nlohmann::json when;   // o fato que conta
	nlohmann::json breaks; // o que zera a conta; null se nada
	int times = 1;
	std::string distinct;  // conta valores diferentes deste campo, em vez de fatos
	bool campaign = false; // a conta continua de uma expedição para outra
};

// O arquivo está descrito em docs/CONQUISTAS.md
class Rules {
public:
	static std::string standard(); // o arquivo das que vêm com o programa

	// changes, se não for null, muda, desliga ou acrescenta. Lança RuleError.
	static std::shared_ptr<const Rules> make(const nlohmann::json &changes = nullptr);

	const std::vector<Rule> &all() const { return rules_; }
	const Rule *find(const std::string &id) const;
	const std::vector<std::size_t> &about(const std::string &fact) const; // posições em all()

private:
	std::vector<Rule> rules_;
	std::map<std::string, std::vector<std::size_t>> about_;
};

struct Award {
	std::string rule;
	std::vector<std::string> people; // quem ganhou, pelo identificador. Nas coletivas, quem
					 // tinha participado da expedição até ali.
	int expedition = 0;
	std::string action;              // a que causou
	int n = 0;                       // em ordem
};

// O quanto falta para cada uma, em uma campanha
class Progress {
public:
	explicit Progress(std::shared_ptr<const Rules> rules) : rules_(std::move(rules)) {}

	const Rules &rules() const { return *rules_; }

	void begin(int expedition);

	// people: quem já participou da expedição, para as coletivas
	void act(const std::vector<Fact> &facts, const std::string &action,
		 const std::set<std::string> &people);
	void note(const std::vector<Fact> &facts, const std::set<std::string> &people);
	void undo(std::size_t count);

	// Uma linha "conquista" do registro: já foi dada, e não está mais por dar
	void granted(const nlohmann::json &line);

	// Ganhas, e ainda sem estar no registro. Só devolve cada uma uma vez.
	std::vector<Award> take_due() { return std::exchange(due_, {}); }
	void drop(int award, const std::string &user); // esta pessoa não pode ganhar

	// Uma por anúncio, em ordem
	const std::vector<Award> &awards() const { return awards_; }
	bool has(const std::string &rule, const std::string &user) const; // "" nas coletivas

private:
	struct Counter {
		int n = 0;
		std::set<std::string> values;
	};
	using Counters = std::map<std::pair<std::size_t, std::string>, Counter>; // regra e pessoa

	struct Entry {
		bool action;
		std::string label;
		std::vector<Fact> facts;
	};

	std::shared_ptr<const Rules> rules_;
	Counters base_, now_;       // antes de entries_, e agora
	std::deque<Entry> entries_; // o que ainda se pode desfazer
	std::size_t actions_ = 0;   // quantas delas são ações
	std::map<std::string, std::set<std::string>> held_; // regra → pessoas
	std::vector<Award> awards_, due_;
	int expedition_ = 0;

	void apply(const Entry &entry, const std::set<std::string> *people);
	Award &add(const Rule &rule, std::vector<std::string> people, int expedition,
		   const std::string &action);
};

} // namespace advent
