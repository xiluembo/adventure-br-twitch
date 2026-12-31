#pragma once

#include <string>
#include <utility>
#include <vector>

namespace advent::hud {

struct Name {
	const char *id;    // do arquivo de imagem
	const char *title; // como aparece
};

const Name *place_name(int look); // look: o de adv_place_look()

// nullptr se o texto do jogo não fala do objeto nessa situação
const Name *scene_name(int object, int state);
const Name *carried_name(int object, int state);

bool known_picture(const std::string &kind, const std::string &id); // "locais" ou "objetos"
std::vector<std::pair<std::string, Name>> all_pictures();

} // namespace advent::hud
