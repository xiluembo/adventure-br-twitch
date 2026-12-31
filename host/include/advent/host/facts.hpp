// Os passos de uma expedição, em fatos que se podem contar: "chegou a um lugar novo", "morreu
// em um poço", "esta ação venceu por um voto". Só entra o que o texto do jogo mostrou.
#pragma once

#include <deque>
#include <map>
#include <optional>
#include <set>
#include <string>
#include <vector>

#include <nlohmann/json.hpp>

#include "advent/host/expedition.hpp"

namespace advent {

/*
 * Um fato é um objeto: "fato" diz qual é, "pessoas" tem os grupos de identificadores, e o
 * resto são os valores dele. A lista está em docs/CONQUISTAS.md.
 */
using Fact = nlohmann::json;

class Observer {
public:
	// Onde e como aconteceu o último desastre, até a expedição sair do lugar
	struct Fall {
		std::string place;  // o último lugar que se reconhece; "" se nenhum
		std::string cause;  // "poco", "faca"...
		std::string action; // a que levou a ele
	};

	// Todos os passos, de todas as expedições de uma campanha, na ordem
	std::vector<Fact> step(const Step &step);

	int expedition() const { return expedition_; }
	const std::optional<Fall> &fall() const { return now_.fall; }
	const std::set<std::string> &people() const { return people_; } // desta expedição

	// O lugar de agora, se esta ação chegou nele pela primeira vez; "" se não
	const std::string &arrived() const { return now_.arrived; }

private:
	struct Track {
		std::set<int> looks, treasures;
		std::set<std::string> words, causes;
		std::optional<int> look;
		std::string landmark, arrived;
		std::vector<int> trail; // os últimos lugares, um por passagem
		std::optional<Fall> fall;
		int actions = 0, home = 0, eggs = 0;
		bool tied = false;
	};

	int expedition_ = 0;
	Track now_;
	std::deque<Track> past_;
	std::set<std::string> causes_before_; // das mortes da expedição anterior
	std::set<std::string> people_;
	int notes_ = 0;
	std::map<std::string, std::set<std::string>> writings_; // de cada pessoa

	void play(const Step &step, std::vector<Fact> &facts);
	void write(const nlohmann::json &line, std::vector<Fact> &facts);
	void votes(const nlohmann::json &line, Fact &action);
	int loops() const;
};

// O nome estável de um objeto do jogo nas conquistas; "" se nenhum texto fala dele
std::string object_id(int object);

// Os fatos que existem, e os nomes dos seus valores e dos seus grupos de pessoas
struct FactInfo {
	std::set<std::string> values, people;
};
const std::map<std::string, FactInfo> &all_facts();

} // namespace advent
