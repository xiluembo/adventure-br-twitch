// Uma Twitch de mentira neste computador: login, API e EventSub. Reclama de tudo o que a de
// verdade recusaria, e falha quando mandam.
#pragma once

#include <condition_variable>
#include <map>
#include <memory>
#include <mutex>
#include <set>
#include <string>
#include <thread>
#include <vector>

#include <nlohmann/json.hpp>

#include "advent/twitch/auth.hpp"

namespace httplib {
class Server;
struct Request;
struct Response;
namespace ws {
class WebSocket;
}
}

class FakeTwitch {
public:
	enum class Echo { before, after, none }; // da mensagem enviada, em relação à resposta

	FakeTwitch();
	~FakeTwitch();

	std::string url() const { return "http://127.0.0.1:" + std::to_string(port_); }
	advent::twitch::Endpoints endpoints() const;

	// O que o teste muda. Use com lock().
	Echo echo = Echo::after;
	bool strip_mark = false;     // o eco volta sem a vela
	bool approve = true;         // quem está no navegador aceita
	bool device_expires = false;
	bool silent = false;         // não manda keepalive
	int keepalive = 10;
	int send_status = 0;         // se não for 0, a próxima resposta ao envio
	std::string send_drop;       // se não for vazio, o motivo da próxima recusa
	int subscribe_status = 0;    // idem, da assinatura do chat
	int api_status = 0;          // de toda a API e do login, até voltar a 0
	std::vector<std::string> scopes = { "user:read:chat", "user:write:chat" };
	bool hang_send = false;      // o próximo envio chega ao chat, mas a resposta não volta
	std::map<std::string, std::string> created; // conta -> data

	std::unique_lock<std::mutex> lock() { return std::unique_lock(mutex_); }

	// O que aconteceu
	std::vector<std::string> sent();     // mensagens que chegaram ao chat
	std::vector<std::string> problems(); // pedidos que a Twitch recusaria
	std::set<std::string> secrets();     // todas as chaves que já existiram
	int logins(), validations(), refreshes(), connections(), subscriptions();

	std::string chat(const std::string &user, const std::string &text,
			 const std::vector<std::string> &badges = {});
	void event(const std::string &type, const nlohmann::json &event);
	void raw(const std::string &text);
	void repeat_last();
	void remove_message(const std::string &id);
	void remove_user(const std::string &user);
	void reconnect(const std::string &url = "");
	void hang_up();                       // derruba todas as conexões
	void revoke(const std::string &status);
	void expire_access();                 // a chave de acesso vence
	void expire_all();                    // a de renovação também

private:
	struct Connection {
		httplib::ws::WebSocket *socket;
		bool subscribed = false, closing = false;
	};

	mutable std::mutex mutex_;
	std::condition_variable changed_;
	std::unique_ptr<httplib::Server> server_;
	std::thread thread_;
	int port_ = 0;
	int count_ = 0;
	std::string access_, renewal_, device_;
	std::map<std::string, Connection> connections_;
	std::set<std::string> secrets_;
	std::vector<std::string> sent_, problems_;
	std::string last_event_;
	int logins_ = 0, validations_ = 0, refreshes_ = 0, opened_ = 0, subscriptions_ = 0;

	void problem(const std::string &what) { problems_.push_back(what); }
	std::string fresh(const std::string &kind);
	void broadcast(const std::string &text, bool subscribed_only = true);
	std::string say(const std::string &user, const std::string &login, const std::string &text,
			const std::vector<std::string> &badges, std::string id = "");
	bool authorized(const httplib::Request &q, httplib::Response &r);
	void give_tokens(httplib::Response &r);
	void token(const httplib::Request &q, httplib::Response &r);
	void send(const httplib::Request &q, httplib::Response &r);
	void socket(const httplib::Request &q, httplib::ws::WebSocket &ws);
};
