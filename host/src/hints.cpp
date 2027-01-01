#include "advent/host/hints.hpp"

#include <algorithm>

#include "advent/text_pt_BR.h"
#include "advent/world.h"
#include "words.hpp"

namespace advent {

namespace {

enum Spot { nowhere, at_grate, at_bird, at_snake, in_maze, by_plover, at_end };

constexpr int dead_end = 46; // o texto de todos os becos sem saída

bool has(const std::vector<int> &list, int object)
{
	return std::find(list.begin(), list.end(), object) != list.end();
}

} // namespace

// Os prazos são os do jogo de 1977, menos o do labirinto, que era de 75 ações
const std::vector<Hint> &all_hints()
{
	static const std::vector<Hint> all = {
		{ "grade", 62, 63, 4 },       { "passarinho", 18, 19, 5 },
		{ "cobra", 20, 21, 8 },       { "labirinto", 176, 177, 25 },
		{ "tarambola", 178, 179, 25 }, { "fim-da-picada", 180, 181, 20 },
	};

	return all;
}

int hint_spot(int look, int before)
{
	switch (look) {
	case 8:
		return at_grate;
	case 13:
		return at_bird;
	case 19:
		return at_snake;
	case 42:
		return in_maze;
	case dead_end: // há becos fora do labirinto: só conta quem veio dele
		return before == in_maze ? in_maze : nowhere;
	case 99:
	case 100:
	case 101:
		return by_plover;
	case 108:
		return at_end;
	default:
		return nowhere;
	}
}

const Hint *hint_for(const HintView &v)
{
	if (v.spot == nowhere)
		return nullptr;

	const Hint &hint = all_hints()[static_cast<std::size_t>(v.spot - 1)];
	bool stuck = true;

	if (v.spot == at_grate)
		stuck = !v.grate && !has(v.things, KEYS) && !has(v.carried, KEYS);
	else if (v.spot == at_bird)
		stuck = has(v.things, BIRD) && has(v.carried, ROD);
	else if (v.spot == at_snake)
		stuck = has(v.things, SNAKE) && !has(v.things, BIRD) && !has(v.carried, BIRD);
	else if (v.spot == by_plover)
		stuck = !has(v.treasures, PYRAMID);
	return stuck && v.waited >= hint.wait ? &hint : nullptr;
}

std::string question_of(const Hint &hint) { return one_line(adv_text_pt_BR.message[hint.question]); }
std::string answer_of(const Hint &hint) { return one_line(adv_text_pt_BR.message[hint.answer]); }

} // namespace advent
