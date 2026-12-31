// Se este computador consegue falar com a Twitch, para descobrir antes da live
#pragma once

#include <functional>
#include <string>

#include "advent/twitch/bot.hpp"

namespace advent::twitch {

struct Check {
	bool ok;
	std::string what, detail; // detail nunca tem chaves
};

// Um aviso por teste, na hora. Não entra no chat nem pede login.
void check_connection(const Config &config, const std::function<void(const Check &)> &tell);

} // namespace advent::twitch
