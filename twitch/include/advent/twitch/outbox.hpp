// O que o jogo diz no chat: uma mensagem por vez, no tamanho e no ritmo que a Twitch aceita.
// Também reconhece as próprias mensagens quando elas voltam, porque a conta que fala pelo
// jogo pode ser a do streamer, e o que ele escreve vale como comando.
#pragma once

#include <deque>
#include <optional>
#include <string>
#include <vector>

#include "advent/host/settings.hpp"

namespace advent::twitch {

// "🕯️ ": começa todas as mensagens do jogo
extern const char mark[];

// Uma linha só, como o chat mostra. Itens de uma lista são separados por vírgulas.
std::string flatten(const std::string &text);

// Partes de até `letters` letras, de preferência em fim de frase
std::vector<std::string> split(const std::string &text, std::size_t letters);

struct Sent {
	enum class Result {
		ok,
		repeated, // a Twitch recusou por ser igual à anterior
		refused,  // recusada por outro motivo: não adianta repetir
		later,    // não saiu; tentar de novo depois de `wait`
		unknown   // sem resposta: pode ter saído
	};
	Result result = Result::unknown;
	std::string id;   // da mensagem, se saiu
	std::string why;
	Millis wait = 0;
};

class Outbox {
public:
	// privileged: a conta é do streamer ou modera o canal, e pode falar mais rápido
	void set_privileged(bool privileged) { privileged_ = privileged; }

	// false se a fila estava cheia e algo foi descartado
	bool push(const std::string &text);

	// A próxima a enviar, já com a marca. Depois dela, nada sai até sent().
	std::optional<std::string> take(Millis now);
	void sent(Millis now, const Sent &sent);

	std::optional<Millis> deadline() const; // quando chamar take() de novo
	bool empty() const { return queue_.empty() && !flying_; }

	// Uma mensagem da conta que fala pelo jogo é do jogo ou de quem a digitou?
	// wait: ainda não dá para saber; perguntar de novo depois de sent().
	enum class Mine { yes, no, wait };
	Mine mine(const std::string &id, const std::string &text) const;

private:
	bool privileged_ = false;
	std::deque<std::string> queue_;
	std::optional<std::string> flying_; // com a marca
	std::deque<Millis> times_;          // dos envios recentes
	Millis not_before_ = 0;
	int tries_ = 0;
	std::deque<std::string> ids_, doubtful_;

	Millis next_time() const;
};

} // namespace advent::twitch
