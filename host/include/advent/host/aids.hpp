// Os auxílios: o que o jogo não conta, para quem quiser jogar com ajuda. Ao contrário da
// Scene, usa o que o público não sabe. Só sai daqui o que o streamer ligar.
#pragma once

#include <map>
#include <set>
#include <string>

#include <nlohmann/json.hpp>

#include "advent/game.h"
#include "advent/host/map.hpp"

namespace advent {

enum class Aid {
	values, // turnos da lâmpada e pontos de agora
	rooms,  // quais lugares iguais do mapa são de fato o mesmo
	exits   // direções com caminho daqui que ainda não se tentou
};

const char *name_of(Aid aid);
bool parse_aid(const std::string &folded, Aid &aid);

class Aids {
public:
	void arrived(const Map &map, const adv_game &game);
	void forget_after(const Map &map);

	// Um objeto com os auxílios ligados, e mais nada
	nlohmann::json show(const std::set<Aid> &on, const Map &map, const adv_game &game) const;

private:
	std::map<int, int> locs_; // de lugar do mapa para local do jogo; 0 se variou
};

} // namespace advent
