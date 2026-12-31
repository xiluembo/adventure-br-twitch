// O que o público já sabe da partida, montado só com os eventos visíveis e o texto. Quem tem
// uma Scene não consegue descobrir nada que o jogo não tenha mostrado.
#pragma once

#include <deque>
#include <map>
#include <optional>
#include <set>
#include <string>
#include <vector>

#include <nlohmann/json.hpp>

#include "advent/host/aids.hpp"
#include "advent/host/chart.hpp"
#include "advent/host/expedition.hpp"
#include "advent/host/hints.hpp"
#include "advent/host/map.hpp"

namespace advent {

class Scene {
public:
	// label: a ação, ou "" se não foi de ninguém. Eventos invisíveis são ignorados.
	void play(const std::string &label, const std::string &text,
		  const std::vector<adv_event> &events);

	// Continua sem saber o que veio antes: só o que se traz nas mãos é certo
	void resume(const adv_game &game, const std::string &text);

	nlohmann::json state() const;

	const Map &map() const { return map_; }
	void same(std::map<int, int> groups) { map_.same(std::move(groups)); }

	// O texto de um lugar já descrito, sem as quebras de linha. "" se era o escuro.
	std::string description(int look) const;

	// O que se ouve no último passo, pelos nomes de web/sons/manifest.json
	const std::vector<std::string> &sounds() const { return sounds_; }
	static const std::vector<std::string> &all_sounds();

	// A dica para quem está há tempo demais aqui, ou nullptr
	const Hint *hint() const;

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
	std::set<int> read_; // lugares com o texto inteiro já mostrado
	std::vector<std::string> sounds_;
	int spot_ = 0, waited_ = 0; // o lugar de dica de agora, e há quantas ações

	int state_of(int object) const;
};

// A cena de agora e as anteriores, para acompanhar "!desfazer", com o mapa que os jogadores
// escreveram por cima
class History {
public:
	void step(const Step &step);

	const Scene &now() const { return now_; }
	const Chart &chart() const { return chart_; }
	const Aids &aids() const { return aids_; }

	nlohmann::json map() const { return chart_.draw(now_.map(), names_); }
	nlohmann::json descriptions() const; // de cada lugar do mapa, pelo id da imagem

	// Quantos sons já houve. Os do último passo estão em now().
	int heard() const { return heard_; }

	// O número que aparece no mapa, seguido do nome; "" se não existe
	std::string label(int place) const;

	// As dicas já dadas nesta expedição. !desfazer não as recolhe.
	const std::set<std::string> &hinted() const { return hinted_; }

private:
	Scene now_;
	std::deque<Scene> past_;
	Chart chart_;
	Aids aids_;
	std::map<std::string, std::string> names_;
	int heard_ = 0;
	std::set<std::string> hinted_;
};

} // namespace advent
