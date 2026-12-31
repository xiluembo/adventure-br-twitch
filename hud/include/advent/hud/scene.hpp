// O que o público já sabe da partida, montado só com os eventos visíveis e o texto. Quem tem
// uma Scene não consegue descobrir nada que o jogo não tenha mostrado.
#pragma once

#include <deque>
#include <map>
#include <optional>
#include <string>
#include <vector>

#include <nlohmann/json.hpp>

#include "advent/host/expedition.hpp"
#include "advent/hud/map.hpp"

namespace advent::hud {

class Scene {
public:
	// label: a ação, ou "" se não foi de ninguém. Eventos invisíveis são ignorados.
	void play(const std::string &label, const std::string &text,
		  const std::vector<adv_event> &events);

	// Continua sem saber o que veio antes: só o que se traz nas mãos é certo
	void resume(const adv_game &game, const std::string &text);

	nlohmann::json state() const;
	nlohmann::json map() const;

private:
	std::string text_, action_;
	std::optional<int> look_; // do último texto de lugar, mesmo de passagem
	std::vector<int> things_, carried_, treasures_;
	std::map<int, int> states_; // a última situação vista de cada objeto
	bool lamp_weak_ = false, lamp_spent_ = false;
	int dwarves_ = 0;
	bool closing_ = false;
	std::optional<std::pair<int, int>> score_;
	Map map_;

	int state_of(int object) const;
};

// A cena de agora e as anteriores, para acompanhar "!desfazer"
class History {
public:
	void step(const Step &step);

	const Scene &now() const { return now_; }

private:
	Scene now_;
	std::deque<Scene> past_;
};

} // namespace advent::hud
