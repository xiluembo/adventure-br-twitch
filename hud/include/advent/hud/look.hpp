// A aparência do HUD, que o painel edita: tema, letras, e onde fica cada quadro.
#pragma once

#include <functional>
#include <string>

#include <nlohmann/json.hpp>

namespace advent::hud {

nlohmann::json default_look();

// Completa com o padrão o que faltar. Lança std::invalid_argument se houver algo inválido.
// has_theme diz se um tema existe.
nlohmann::json check_look(const nlohmann::json &wanted,
			  const std::function<bool(const std::string &)> &has_theme);

} // namespace advent::hud
