// O login na Twitch pelo código de dispositivo (Device Code), de um cliente público: não há
// segredo do aplicativo. As chaves ficam só em um arquivo do usuário, e nunca são mostradas.
#pragma once

#include <filesystem>
#include <string>
#include <vector>

#include "advent/twitch/http.hpp"

namespace advent::twitch {

struct Endpoints {
	std::string id = "https://id.twitch.tv";
	std::string api = "https://api.twitch.tv";
	std::string events = "wss://eventsub.wss.twitch.tv/ws";
	bool local = false; // um servidor de testes neste computador
};

extern const char default_client[]; // o aplicativo Adventure BR. Não é segredo

struct Account {
	std::string id, login;
};

struct DeviceCode {
	std::string code;    // para pollar; não mostrar
	std::string user_code, url;
	int interval = 5, lifetime = 1800; // segundos
};

class Auth {
public:
	enum class State {
		ready,
		login_needed,
		offline // a Twitch não respondeu
	};
	enum class Poll { done, pending, slower, expired, offline };

	Auth(Endpoints endpoints, std::string client, std::filesystem::path file);

	// Confere a chave gravada, e a renova se preciso. A Twitch pede uma conferência por hora.
	State check();
	State refresh();

	std::optional<DeviceCode> begin_login();
	Poll poll_login(const DeviceCode &code);

	void forget(); // revoga e apaga

	const Account &account() const { return account_; }
	const std::string &client() const { return client_; }
	const std::string &access() const { return access_; }
	// Depois de uma falha, para mostrar. Nunca tem chaves.
	const std::string &error() const { return error_; }

private:
	Endpoints endpoints_;
	std::string client_;
	std::filesystem::path file_;
	std::string access_, renewal_;
	Account account_;
	std::string error_;

	State validate();
	bool keep(const std::string &reply);
	std::string message_of(const HttpReply &reply) const;
};

// Onde ficam as chaves, por padrão: a pasta de configuração do usuário
std::filesystem::path default_credentials();

} // namespace advent::twitch
