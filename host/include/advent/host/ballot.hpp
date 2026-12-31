// Uma urna: um voto por pessoa, trocável, em opções que vão surgindo.
#pragma once

#include <cstdint>
#include <map>
#include <string>
#include <vector>

#include "advent/host/intent.hpp"

namespace advent {

class Ballot {
public:
	struct Option {
		Intent intent; // como a primeira pessoa disse
		std::vector<std::string> voters; // em ordem de voto
		std::uint64_t reached = 0; // quando chegou a esta contagem
	};

	// Votar de novo na mesma opção mantém o lugar na ordem
	void cast(const std::string &user, const std::string &message, const Intent &intent);

	bool retract_user(const std::string &user);
	bool retract_message(const std::string &message);
	bool remove_option(const std::string &key);
	void clear();

	bool empty() const { return votes_.empty(); }
	std::size_t total() const { return votes_.size(); }

	// Mais votadas antes; empatadas, a que chegou antes à contagem
	std::vector<Option> ranking() const;

	// De quem trocou de opção, a que tinha antes da última troca
	std::map<std::string, std::string> switched() const;

private:
	struct Vote {
		std::string message;
		std::string key;
		std::uint64_t order;
		std::string before; // a opção anterior; "" se não trocou
	};
	std::map<std::string, Vote> votes_; // por pessoa
	std::map<std::string, Intent> options_;
	std::uint64_t next_ = 1;
};

} // namespace advent
