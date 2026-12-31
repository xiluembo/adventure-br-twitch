// As dicas do jogo original, que estavam nos textos e nunca apareciam. Cada uma é para quem não
// consegue sair de um lugar, e só depende do que o texto já mostrou.
#pragma once

#include <string>
#include <vector>

namespace advent {

struct Hint {
	const char *id;
	int question, answer; // mensagens do jogo
	int wait;             // quantas ações no lugar, antes de oferecer
};

// Os lugares das dicas: 1 a 6, ou 0
int hint_spot(int look, int before);

// states: a situação de cada objeto como o texto mostrou por último. nullptr se não é hora.
struct HintView {
	int spot, waited;
	const std::vector<int> &things, &carried, &treasures;
	int grate;
};
const Hint *hint_for(const HintView &view);

const std::vector<Hint> &all_hints();

std::string question_of(const Hint &hint);
std::string answer_of(const Hint &hint);

} // namespace advent
