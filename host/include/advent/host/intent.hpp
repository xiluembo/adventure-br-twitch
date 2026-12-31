// O que uma mensagem do chat quer que o jogo faça.
#pragma once

#include <cstdint>
#include <optional>
#include <string>

#include "advent/game.h"

namespace advent {

struct Intent {
	std::string line;  // para adv_submit(), com as palavras do original
	std::string said;  // em português, para a resposta usar as palavras de quem pediu
	std::string label; // nas formas principais: "norte", "pegar lâmpada", "sim"
	std::string key;   // iguais quando o efeito no jogo é o mesmo
	adv_command command{};
};

// nullopt: conversa, frase sem sentido no jogo, ou algo que não responde à pergunta aberta.
// Não consulta nem altera a partida.
std::optional<Intent> understand(const std::string &text, adv_pending pending,
				 std::uint32_t fixes);

// Um conceito proibido: vale para todas as formas de dizê-lo
class Forbidden {
public:
	// nullopt se não for uma palavra do jogo
	static std::optional<Forbidden> word(const std::string &text, std::uint32_t fixes);

	bool matches(const Intent &intent, std::uint32_t fixes) const;
	const std::string &label() const { return label_; }

private:
	std::string label_;
	std::string key_; // de uma palavra só
};

std::string fold(const std::string &text);

} // namespace advent
