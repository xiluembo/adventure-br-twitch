// O mapa que se desenha sozinho, só com o que o jogo já mostrou. Um lugar é reconhecido pelo
// texto. Se o texto serve para vários, cada chegada vira um lugar novo, marcado "talvez": o
// mapa não sabe, e não finge que sabe.
#pragma once

#include <cstddef>
#include <set>
#include <string>
#include <vector>

namespace advent::hud {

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

	static bool ambiguous(int look); // o mesmo texto em lugares diferentes

	bool operator==(const Map &) const = default;

private:
	std::vector<Place> places_;
	std::vector<Way> ways_;
	int current_ = 0, previous_ = 0;
	int next_ = 1;
	std::string word_; // por onde se chegou a current_
	int origin_ = 0;

	Place *find(int id);
	int known(int look) const;
	int add(int look, int from, int motion);
	void link(int from, const std::string &word, int to);
	void unlink(int from, const std::string &word, int to);
	void arrive(int id, int from, const std::string &word);
};

} // namespace advent::hud
