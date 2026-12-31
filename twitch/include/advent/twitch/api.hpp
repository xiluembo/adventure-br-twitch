// Os poucos pedidos do jogo à API da Twitch. Se a chave vencer, renova e tenta de novo.
#pragma once

#include <map>

#include <nlohmann/json.hpp>

#include "advent/twitch/auth.hpp"
#include "advent/twitch/outbox.hpp"

namespace advent::twitch {

class Api {
public:
	Api(Endpoints endpoints, Auth &auth) : endpoints_(std::move(endpoints)), auth_(auth) {}

	// Depois de um pedido: a autorização acabou, e só um novo login resolve
	bool login_lost() const { return login_lost_; }
	const std::string &error() const { return error_; }

	// found: false se a Twitch respondeu que não existe
	std::optional<Account> find_user(const std::string &login, bool &found);

	// O dia em que cada conta foi criada, em segundos desde 1970. Até 100 por vez.
	std::map<std::string, std::int64_t> created(const std::vector<std::string> &ids);

	// O HTTP da resposta; 0 se não houve
	int subscribe(const std::string &event, const nlohmann::json &condition,
		      const std::string &session);

	Sent send(const std::string &channel, const std::string &text);

private:
	Endpoints endpoints_;
	Auth &auth_;
	bool login_lost_ = false;
	std::string error_;

	HttpReply call(const std::string &method, const std::string &path,
		       const nlohmann::json &body = nullptr);
};

// "2020-01-31T12:00:00Z" em segundos desde 1970
std::optional<std::int64_t> parse_time(const std::string &text);

} // namespace advent::twitch
