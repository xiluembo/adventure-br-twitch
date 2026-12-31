// O que uma campanha lembra: o diário de cada expedição, as conquistas e os vestígios. Sai tudo
// do registro das expedições, e pode ser refeito a qualquer hora.
#pragma once

#include <cstdint>
#include <filesystem>
#include <map>
#include <memory>
#include <optional>
#include <set>
#include <string>
#include <vector>

#include <nlohmann/json.hpp>

#include "advent/host/achievements.hpp"
#include "advent/host/facts.hpp"

namespace advent {

// O que alguém, ou o programa, deixou escrito onde uma expedição acabou
struct Relic {
	int expedition = 0, n = 0;
	std::string place, text;
	std::string author; // "" se foi o programa
	bool approved = false;
};

class Memory {
public:
	explicit Memory(std::shared_ptr<const Rules> rules)
		: rules_(rules), progress_(std::move(rules))
	{
	}

	// Os passos de todas as expedições da campanha, da primeira à atual
	void step(const Step &step);

	int expedition() const { return observer_.expedition(); }
	const std::optional<Observer::Fall> &fall() const { return observer_.fall(); }
	const std::string &arrived() const { return observer_.arrived(); }
	const std::set<std::string> &people() const { return observer_.people(); }

	Progress &progress() { return progress_; }
	const Progress &progress() const { return progress_; }

	std::vector<Relic> pending() const;
	const Relic *relic(int expedition, int n) const;
	int next_relic() const;                  // o número da próxima, nesta expedição
	bool wrote_relics(const std::string &user) const;
	// Deixadas neste lugar por outras expedições, e que esta ainda não viu
	std::vector<Relic> relics_at(const std::string &place) const;

	std::string name(const std::string &user) const;
	std::string find_person(const std::string &folded) const; // o identificador, ou ""

	// Para as páginas. Só o que é público: nada de identificadores nem de vestígios por aprovar.
	nlohmann::json diary() const;     // a expedição de agora, passo a passo
	nlohmann::json summaries() const; // todas, em resumo
	nlohmann::json achievements() const;

	// Só para o streamer: todas as inscrições, com as que esperam aprovação
	nlohmann::json inscriptions() const;

	// "3 lugares, 1 morte...", para o chat
	std::string recap(int expedition) const; // "" se não existe
	std::string last_actions(std::size_t count) const;
	std::string earned_by(const std::string &user) const; // "" se nada

	// Uma memória vazia que sabe os nomes e as inscrições desta: para read_diary()
	Memory reader() const;

	int version() const { return version_; } // muda quando algo muda, e entre uma memória e outra

private:
	struct Summary {
		int number = 0;
		std::optional<std::int64_t> began, last;
		int actions = 0, places = 0, deaths = 0, votes = 0;
		std::vector<std::string> treasures; // os nomes, na ordem em que apareceram
		std::string end; // "" se não acabou
		std::set<std::string> people;
	};

	std::shared_ptr<const Rules> rules_;
	Observer observer_;
	Progress progress_;
	std::map<std::string, std::string> names_;
	std::vector<Summary> expeditions_;
	std::vector<Summary> past_; // para desfazer
	nlohmann::json entries_ = nlohmann::json::array(); // da expedição de agora
	std::vector<Relic> relics_;
	std::set<std::pair<int, int>> seen_; // vestígios que esta expedição já achou
	int version_ = 0;

	void changed();

	Summary &now() { return expeditions_.back(); }
	void count(const std::vector<Fact> &facts);
	void write(const Step &step, const std::vector<Fact> &facts);
	void relic_line(const nlohmann::json &line);
	nlohmann::json names(const nlohmann::json &users) const;
	nlohmann::json summary(const Summary &e) const;
};

// O diário de uma expedição que já passou, lido do arquivo dela. Pode ser chamado de qualquer
// linha de execução. Lança FileError ou JournalError.
nlohmann::json read_diary(const std::filesystem::path &path, const Memory &reader);

} // namespace advent
