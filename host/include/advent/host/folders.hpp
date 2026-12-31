// Onde ficam as coisas do usuário, para o jogo instalado funcionar de qualquer pasta
#pragma once

#include <filesystem>

namespace advent {

// Uma pasta vinda de uma variável de ambiente; vazia se não existir
std::filesystem::path environment_path(const char *name);

// A pasta de cada um: a base do sistema, com adventure-br. variable e fallback são do Linux:
// XDG_CONFIG_HOME e ".config", por exemplo. No Windows é sempre LOCALAPPDATA.
std::filesystem::path user_folder(const char *variable, const char *fallback);

// "expedicoes" na pasta de agora, se já existir. Senão, a do usuário.
std::filesystem::path default_expeditions();

} // namespace advent
