// O que o simulador usa em comum: linhas de chat, a tela e o público simulado.
#pragma once

#include <filesystem>
#include <map>
#include <optional>
#include <random>
#include <string>

#include "advent/host/session.hpp"

namespace chatsim {

// "ana: norte", "bia(moderador): !pausar". O papel fica valendo para as próximas.
class Chat {
public:
	std::optional<advent::Message> read(const std::string &line);
	advent::Message from(const std::string &name, const std::string &text);
	std::string last_id(const std::string &name) const;

private:
	std::map<std::string, advent::Role> roles_ = { { "streamer", advent::Role::streamer } };
	std::map<std::string, std::string> last_;
	int count_ = 0;
};

void print(const advent::Output &output);

// Pessoas que votam, seguem a maioria, conversam e às vezes mandam comandos à toa
class Crowd {
public:
	Crowd(int people, std::uint32_t seed);

	advent::Millis next() const { return next_; }
	advent::Message speak(Chat &chat, const advent::View &view);

private:
	std::mt19937 random_;
	int people_;
	advent::Millis next_ = 2000;

	std::size_t below(std::size_t n) { return random_() % n; }
};

// Devolve o código de saída
int run_script(const std::filesystem::path &file, const std::filesystem::path &directory);

} // namespace chatsim
