// A conexão com o EventSub, sem rede nem relógio: recebe o que aconteceu e diz o que fazer.
//
//   conectar -> session_welcome -> assinar os eventos -> no ar
//   session_reconnect: conecta no endereço novo e só larga o antigo quando for recebido
#pragma once

#include <deque>
#include <optional>
#include <set>
#include <string>
#include <vector>

#include "advent/twitch/events.hpp"

namespace advent::twitch {

struct Do {
	enum class What {
		connect,   // connection e text: o endereço
		drop,      // connection
		subscribe, // text: a sessão da Twitch
		deliver,   // envelope: um evento do chat, sem repetição
		up, down,
		revoked    // text: o motivo. Não adianta tentar de novo
	};
	What what;
	int connection = 0;
	std::string text;
	std::optional<Envelope> envelope;
};

class Link {
public:
	// local: aceita ser mandada para outro endereço do próprio computador (testes)
	Link(std::string url, bool local) : url_(std::move(url)), local_(local) {}

	void start(Millis now);
	void stop();

	void received(Millis now, int connection, const std::string &text);
	void closed(Millis now, int connection); // ou não conseguiu conectar
	void subscribed(Millis now, const std::string &session, bool ok);
	void tick(Millis now);

	std::optional<Millis> deadline() const;
	bool up() const { return up_; }

	std::vector<Do> take();

private:
	struct Connection {
		int id;
		std::string session;     // vazia até o session_welcome
		Millis silence = 15'000; // sem notícias por mais que isso, caiu
		Millis until;
	};

	std::string url_;
	bool local_;
	bool on_ = false, up_ = false;
	int last_id_ = 0;
	std::optional<Connection> current_, next_;
	std::optional<Millis> retry_at_;
	int attempts_ = 0;
	Millis up_since_ = 0;
	std::deque<std::string> seen_order_;
	std::set<std::string> seen_;
	std::vector<Do> out_;

	void push(Do::What what, int connection = 0, std::string text = {});
	void open(std::optional<Connection> &slot, Millis now, const std::string &url);
	void drop(std::optional<Connection> &slot);
	void fail(Millis now);
	bool repeated(const std::string &id);
	bool trusted(const std::string &url) const;
};

} // namespace advent::twitch
