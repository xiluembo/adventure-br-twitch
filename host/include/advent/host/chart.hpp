// O que os jogadores escreveram no mapa: nomes, notas, marcas, caminhos e palpites. Fica por
// cima do que o programa observou, sem alterá-lo: tudo aqui se desfaz.
#pragma once

#include <map>
#include <optional>
#include <string>
#include <utility>
#include <vector>

#include <nlohmann/json.hpp>

#include "advent/host/map.hpp"

namespace advent {

enum class Charting {
	automatic, // o programa desenha tudo o que se viu
	assisted,  // desenha os lugares, e os caminhos só de leve até alguém confirmar
	manual     // só aparece o que os jogadores desenharem
};

const char *name_of(Charting charting);
bool parse_charting(const std::string &folded, Charting &charting);

class Chart {
public:
	static constexpr std::size_t max_notes = 300, max_notes_here = 8, max_lines = 800;
	static constexpr int max_distance = 500;

	/*
	 * Uma mudança é um objeto, que vai inteiro para o registro. "faz" diz o que é, e
	 * "quem", o identificador da pessoa:
	 *   nome {lugar, texto}    nota {lugar, texto}    marca, desmarca {lugar, marca}
	 *   desenha {lugar}        liga {de, para, palavra}    corta {de, palavra}
	 *   une {lugar, com}       separa {lugar}         move {lugar, x, y}
	 *   apaga {nota}           apaga_nome {lugar}     esquece {}: tudo o que é de "quem"
	 *   modo {modo}
	 */
	// Por que a mudança não vale, para quem pediu. Vazio se valer.
	std::string refuse(const nlohmann::json &change, const Map &map) const;

	// false, sem mudar nada, se não valer
	bool apply(const nlohmann::json &change, const Map &map);

	// A partida voltou, e alguns lugares ainda não foram descobertos
	void forget_after(const Map &map);

	Charting charting() const { return charting_; }
	std::map<int, int> groups(const Map &map) const; // de cada lugar unido, o que o representa
	std::string title(int place, const Map &map) const;
	std::vector<std::string> notes(int place, const Map &map) const;
	std::string author_of_note(int note) const; // "" se não existe
	std::string author_of_title(int place, const Map &map) const;
	int last_note() const { return notes_.empty() ? 0 : notes_.back().n; }

	// O que está desenhado. names: de identificador para nome.
	nlohmann::json draw(const Map &map, const std::map<std::string, std::string> &names) const;

	static const std::vector<std::pair<std::string, std::string>> &marks(); // chave e nome

private:
	struct Title { int place; std::string text, user; };
	struct Note { int n, place; std::string text, user; };
	struct Mark { int place; std::string mark, user; };
	struct Line { int from, to; std::string word, user; };
	struct Cut { int from; std::string word, user; };
	struct Pair { int a, b; std::string user; };
	struct Spot { int place, x, y; };

	Charting charting_ = Charting::automatic;
	int next_note_ = 1;
	std::vector<Title> titles_;
	std::vector<Note> notes_;
	std::vector<Mark> marks_;
	std::vector<Line> lines_;
	std::vector<Cut> cuts_;
	std::vector<Pair> pairs_;
	std::vector<Spot> spots_;
	std::vector<std::pair<int, std::string>> drawn_; // no modo manual: lugar e quem

	template <class F> void each_place(F f);
};

} // namespace advent
