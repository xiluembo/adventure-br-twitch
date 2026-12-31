// O mapa que se desenha sozinho, só com o que o jogo já mostrou. Um lugar é reconhecido pelo
// texto. Se o texto serve para vários, cada chegada vira um lugar novo, marcado "talvez": o
// mapa não sabe, e não finge que sabe.
#pragma once

#include <cstddef>
#include <functional>
#include <map>
#include <set>
#include <string>
#include <utility>
#include <vector>

namespace advent {

class Map {
public:
	struct Place {
		int id;   // em ordem de descoberta; não é o número do local no jogo
		int look; // o de adv_place_look(); 0 é o escuro
		int x, y; // casas da grade; y cresce para o sul
		std::set<std::string> dead_ends; // palavras que não levaram a lugar nenhum
	};
	struct Way {
		int from, to;
		std::set<std::string> words;
	};
	static constexpr std::size_t max_places = 400;

	// Chegou a um lugar andando. motion é o do jogo, para a direção no desenho.
	void walk(const std::string &word, int motion, int look);

	void look_again(int look); // descreveu o lugar sem andar
	void blocked(const std::string &word);
	void jump(int look);       // chegou sem ser por um caminho
	void lose();               // não se sabe onde está

	int current() const { return current_; } // 0 se não se sabe
	const std::vector<Place> &places() const { return places_; }
	const std::vector<Way> &ways() const { return ways_; }

	// Um palpite que se desfez virou outro lugar: segue até ele. 0 se nunca existiu.
	int resolve(int id) const;
	const Place *find(int id) const;
	int next() const { return next_; } // o próximo id

	// De onde, por qual palavra: o último passo que é um caminho. from é 0 se não houve.
	std::pair<int, std::string> last_step() const { return { origin_, word_ }; }

	// Lugares que os jogadores dizem ser o mesmo: de cada um, quem representa todos. Um
	// caminho já visto a partir de um vale para os outros.
	void same(std::map<int, int> groups) { same_ = std::move(groups); }

	static bool ambiguous(int look); // o mesmo texto em lugares diferentes
	static bool may_be_same(int a, int b); // pelo que cada texto diz; o escuro não diz nada

	bool operator==(const Map &) const = default;

private:
	std::vector<Place> places_;
	std::vector<Way> ways_;
	int current_ = 0, previous_ = 0;
	int next_ = 1;
	std::map<int, int> became_, same_;
	std::string word_; // por onde se chegou a current_
	int origin_ = 0;

	Place *find(int id);
	int known(int look) const;
	int add(int look, int from, int motion);
	void link(int from, const std::string &word, int to);
	void unlink(int from, const std::string &word, int to);
	void arrive(int id, int from, const std::string &word);
};

// A casa livre mais próxima de (x, y) em um desenho
std::pair<int, int> nearest_free(int x, int y, const std::function<bool(int, int)> &taken);

} // namespace advent
