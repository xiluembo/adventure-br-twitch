#include "fake.hpp"

#include <chrono>

#include <httplib.h>

using nlohmann::json;

namespace {

const char client[] = "cliente-de-teste";

void answer(httplib::Response &r, int status, const json &body)
{
	r.status = status;
	r.set_content(body.dump(), "application/json");
}

void refuse(httplib::Response &r, int status, const std::string &message)
{
	answer(r, status, { { "status", status }, { "message", message } });
}

json envelope(const std::string &id, const std::string &type, const json &payload,
	      const std::string &subscription = "")
{
	json j = { { "metadata",
		     { { "message_id", id },
		       { "message_type", type },
		       { "message_timestamp", "2026-01-01T00:00:00.000Z" } } },
		   { "payload", payload } };

	if (!subscription.empty()) {
		j["metadata"]["subscription_type"] = subscription;
		j["metadata"]["subscription_version"] = "1";
	}
	return j;
}

std::string value(const httplib::Request &q, const char *name)
{
	return q.has_param(name) ? q.get_param_value(name) : "";
}

} // namespace

FakeTwitch::FakeTwitch() : server_(std::make_unique<httplib::Server>())
{
	auto &s = *server_;

	s.new_task_queue = [] { return new httplib::ThreadPool(16); };
	s.Post("/oauth2/device", [this](const httplib::Request &q, httplib::Response &r) {
		auto l = lock();

		if (api_status)
			return refuse(r, api_status, "fora do ar");
		if (value(q, "client_id") != client)
			return refuse(r, 400, "invalid client");
		if (value(q, "scopes") != "user:read:chat user:write:chat")
			problem("scopes: " + value(q, "scopes"));
		device_ = fresh("dispositivo");
		answer(r, 200, { { "device_code", device_ },
				 { "expires_in", 1800 },
				 { "interval", 1 },
				 { "user_code", "ABCDEFGH" },
				 { "verification_uri", "https://www.twitch.tv/activate" } });
	});
	s.Post("/oauth2/token", [this](const auto &q, auto &r) { token(q, r); });
	s.Get("/oauth2/validate", [this](const httplib::Request &q, httplib::Response &r) {
		auto l = lock();
		std::string auth = q.get_header_value("Authorization");

		if (api_status)
			return refuse(r, api_status, "fora do ar");
		++validations_;
		if (!auth.empty() && auth.rfind("OAuth ", 0) != 0) // vazio: só vê se há conexão
			problem("validate: " + auth.substr(0, 6));
		if (access_.empty() || auth != "OAuth " + access_)
			return refuse(r, 401, "invalid access token");
		answer(r, 200, { { "client_id", client },
				 { "login", "canal" },
				 { "scopes", scopes },
				 { "user_id", "100" },
				 { "expires_in", 14000 } });
	});
	s.Post("/oauth2/revoke", [this](const httplib::Request &q, httplib::Response &r) {
		auto l = lock();

		if (value(q, "client_id") != client || value(q, "token") != access_)
			return refuse(r, 400, "Invalid token");
		access_.clear();
		renewal_.clear();
	});
	s.Get("/helix/users", [this](const httplib::Request &q, httplib::Response &r) {
		auto l = lock();
		json data = json::array();

		if (!authorized(q, r))
			return;
		if (value(q, "login") == "outro")
			data.push_back({ { "id", "200" }, { "login", "outro" } });
		for (std::size_t i = 0; i < q.get_param_value_count("id"); ++i) {
			auto at = created.find(q.get_param_value("id", i));

			if (at != created.end())
				data.push_back({ { "id", at->first }, { "created_at", at->second } });
		}
		answer(r, 200, { { "data", data } });
	});
	s.Post("/helix/eventsub/subscriptions",
	       [this](const httplib::Request &q, httplib::Response &r) {
		auto l = lock();
		json j = json::parse(q.body, nullptr, false);
		std::string type = j.value("type", "");

		if (!authorized(q, r))
			return;
		if (int status = type == "channel.chat.message" ?
					 std::exchange(subscribe_status, 0) : 0)
			return refuse(r, status, "assinatura recusada");
		if (q.get_header_value("Content-Type").find("application/json") != 0 ||
		    j.value("version", "") != "1" ||
		    j["condition"].value("broadcaster_user_id", "") == "" ||
		    j["condition"].value("user_id", "") != "100" ||
		    j["transport"].value("method", "") != "websocket")
			problem("assinatura: " + q.body);

		auto c = connections_.find(j["transport"].value("session_id", ""));

		if (c == connections_.end())
			return refuse(r, 400, "websocket transport session does not exist");
		if (type == "channel.chat.message")
			c->second.subscribed = true;
		++subscriptions_;
		answer(r, 202, { { "data", { { { "id", "x" }, { "status", "enabled" } } } } });
	});
	s.Post("/helix/chat/messages", [this](const auto &q, auto &r) { send(q, r); });
	s.WebSocket("/ws", [this](const httplib::Request &q, httplib::ws::WebSocket &ws) {
		socket(q, ws);
	});
	port_ = s.bind_to_any_port("127.0.0.1");
	thread_ = std::thread([this] { server_->listen_after_bind(); });
	server_->wait_until_ready();
}

FakeTwitch::~FakeTwitch()
{
	hang_up();
	server_->stop();
	thread_.join();
}

advent::twitch::Endpoints FakeTwitch::endpoints() const
{
	return { url(), url(), "ws" + url().substr(4) + "/ws", true };
}

std::string FakeTwitch::fresh(const std::string &kind)
{
	std::string s = "segredo-" + kind + "-" + std::to_string(++count_) + "/+=";

	secrets_.insert(s);
	return s;
}

void FakeTwitch::give_tokens(httplib::Response &r)
{
	access_ = fresh("acesso");
	renewal_ = fresh("renovacao");
	answer(r, 200, { { "access_token", access_ },
			 { "expires_in", 14000 },
			 { "refresh_token", renewal_ },
			 { "scope", { "user:read:chat", "user:write:chat" } },
			 { "token_type", "bearer" } });
}

void FakeTwitch::token(const httplib::Request &q, httplib::Response &r)
{
	auto l = lock();
	std::string grant = value(q, "grant_type");

	if (api_status)
		return refuse(r, api_status, "fora do ar");
	if (value(q, "client_id") != client)
		return refuse(r, 400, "invalid client");
	if (q.has_param("client_secret"))
		problem("um cliente público não tem segredo");
	if (grant == "refresh_token") {
		if (renewal_.empty() || value(q, "refresh_token") != renewal_)
			return refuse(r, 400, "Invalid refresh token");
		++refreshes_;
		return give_tokens(r);
	}
	if (grant != "urn:ietf:params:oauth:grant-type:device_code")
		problem("grant_type: " + grant);
	if (device_expires || device_.empty() || value(q, "device_code") != device_) {
		device_expires = false;
		return refuse(r, 400, "invalid device code");
	}
	if (!approve)
		return refuse(r, 400, "authorization_pending");
	device_.clear();
	++logins_;
	give_tokens(r);
}

bool FakeTwitch::authorized(const httplib::Request &q, httplib::Response &r)
{
	if (api_status) {
		refuse(r, api_status, "fora do ar");
		return false;
	}
	if (q.get_header_value("Client-Id") != client)
		problem("sem Client-Id");
	if (access_.empty() || q.get_header_value("Authorization") != "Bearer " + access_) {
		refuse(r, 401, "Invalid OAuth token");
		return false;
	}
	return true;
}

void FakeTwitch::send(const httplib::Request &q, httplib::Response &r)
{
	auto l = lock();
	json j = json::parse(q.body, nullptr, false);
	std::string text = j.value("message", "");
	std::size_t letters = 0;

	if (!authorized(q, r))
		return;
	for (char c : text)
		letters += (static_cast<unsigned char>(c) & 0xC0) != 0x80;
	if (j.value("sender_id", "") != "100" || j.value("broadcaster_id", "").empty())
		problem("envio: " + q.body);
	if (letters > 500 || text.empty() || text.find('\n') != std::string::npos)
		problem("mensagem de " + std::to_string(letters) + " letras: " + text);
	if (text[0] == '/' || text[0] == '.' || text[0] == '!')
		problem("parece um comando: " + text);
	if (int status = std::exchange(send_status, 0)) {
		if (status == 429)
			r.set_header("Ratelimit-Reset", "1"); // já passou
		return refuse(r, status, "recusado");
	}
	if (std::string code = std::exchange(send_drop, ""); !code.empty())
		return answer(r, 200,
			      { { "data", { { { "message_id", "" },
					      { "is_sent", false },
					      { "drop_reason",
						{ { "code", code }, { "message", "não" } } } } } } });
	sent_.push_back(text);
	changed_.notify_all();

	std::string id = "do-jogo-" + std::to_string(++count_), back = text;

	if (strip_mark)
		back = text.substr(text.find(' ') + 1);
	if (echo != Echo::none && echo == Echo::before) {
		say("100", "canal", back, { "broadcaster" }, id);
		l.unlock(); // dá tempo de o eco ser lido antes da resposta
		std::this_thread::sleep_for(std::chrono::milliseconds(60));
		l.lock();
	}
	if (std::exchange(hang_send, false)) {
		if (echo == Echo::after)
			say("100", "canal", back, { "broadcaster" }, id);
		l.unlock();
		std::this_thread::sleep_for(std::chrono::seconds(9)); // além da paciência
		return refuse(r, 500, "tarde demais");
	}
	answer(r, 200, { { "data", { { { "message_id", id },
				       { "is_sent", true },
				       { "drop_reason", nullptr } } } } });
	if (echo == Echo::after)
		say("100", "canal", back, { "broadcaster" }, id);
}

void FakeTwitch::socket(const httplib::Request &q, httplib::ws::WebSocket &ws)
{
	std::string id, message;
	std::string old = value(q, "de");
	{
		auto l = lock();
		Connection c{ &ws };

		id = "sessao-" + std::to_string(++count_);
		if (auto it = connections_.find(old); it != connections_.end())
			c.subscribed = it->second.subscribed;
		connections_[id] = c;
		++opened_;
		ws.send(envelope(id + "-w", "session_welcome",
				 { { "session",
				     { { "id", id },
				       { "status", "connected" },
				       { "keepalive_timeout_seconds", keepalive },
				       { "reconnect_url", nullptr } } } }).dump());
	}
	ws.set_read_timeout(std::chrono::milliseconds(50));

	auto last = std::chrono::steady_clock::now();

	for (;;) {
		auto got = ws.read(message);
		auto l = lock();

		if (got == httplib::ws::Fail || connections_[id].closing)
			break;
		if (got != httplib::ws::Timeout)
			problem("a Twitch desligaria: mensagem recebida pelo WebSocket");
		if (!silent && std::chrono::steady_clock::now() - last > std::chrono::milliseconds(500)) {
			last = std::chrono::steady_clock::now();
			ws.send(envelope(id + "-k" + std::to_string(++count_), "session_keepalive",
					 json::object()).dump());
		}
	}

	auto l = lock();

	connections_.erase(id);
}

void FakeTwitch::broadcast(const std::string &text, bool subscribed_only)
{
	last_event_ = text;
	for (auto &[id, c] : connections_)
		if (!c.closing && (c.subscribed || !subscribed_only))
			c.socket->send(text);
}

std::string FakeTwitch::say(const std::string &user, const std::string &login,
			    const std::string &text, const std::vector<std::string> &badges,
			    std::string id)
{
	json list = json::array();

	if (id.empty())
		id = "m" + std::to_string(++count_);
	for (const auto &b : badges)
		list.push_back({ { "set_id", b }, { "id", "1" }, { "info", "" } });
	broadcast(envelope("e" + std::to_string(++count_), "notification",
			   { { "subscription", { { "type", "channel.chat.message" } } },
			     { "event",
			       { { "broadcaster_user_id", "100" },
				 { "broadcaster_user_login", "canal" },
				 { "chatter_user_id", user },
				 { "chatter_user_login", login },
				 { "chatter_user_name", login },
				 { "message_id", id },
				 { "message",
				   { { "text", text },
				     { "fragments",
				       { { { "type", "text" }, { "text", text } } } } } },
				 { "badges", list },
				 { "message_type", "text" },
				 { "reply", nullptr },
				 { "source_broadcaster_user_id", nullptr } } } },
			   "channel.chat.message").dump());
	return id;
}

std::string FakeTwitch::chat(const std::string &user, const std::string &text,
			     const std::vector<std::string> &badges)
{
	auto l = lock();

	return user == "canal" ? say("100", user, text, { "broadcaster" })
			       : say("u-" + user, user, text, badges);
}

void FakeTwitch::event(const std::string &type, const json &event)
{
	auto l = lock();

	broadcast(envelope("e" + std::to_string(++count_), "notification",
			   { { "subscription", { { "type", type } } }, { "event", event } }, type)
			  .dump());
}

void FakeTwitch::raw(const std::string &text)
{
	auto l = lock();

	broadcast(text);
}

void FakeTwitch::repeat_last()
{
	auto l = lock();

	broadcast(std::string(last_event_));
}

void FakeTwitch::remove_message(const std::string &id)
{
	event("channel.chat.message_delete", { { "broadcaster_user_id", "100" },
					       { "target_user_id", "u" },
					       { "message_id", id } });
}

void FakeTwitch::remove_user(const std::string &user)
{
	event("channel.chat.clear_user_messages",
	      { { "broadcaster_user_id", "100" }, { "target_user_id", "u-" + user } });
}

void FakeTwitch::reconnect(const std::string &url)
{
	auto l = lock();

	for (auto &[id, c] : connections_)
		c.socket->send(envelope("r" + std::to_string(++count_), "session_reconnect",
					{ { "session",
					    { { "id", id },
					      { "status", "reconnecting" },
					      { "keepalive_timeout_seconds", nullptr },
					      { "reconnect_url",
						url.empty() ? endpoints().events + "?de=" + id
							    : url } } } }).dump());
}

void FakeTwitch::hang_up()
{
	auto l = lock();

	for (auto &[id, c] : connections_)
		c.closing = true;
}

void FakeTwitch::revoke(const std::string &status)
{
	auto l = lock();

	if (status == "authorization_revoked") {
		access_.clear();
		renewal_.clear();
	}
	broadcast(envelope("v" + std::to_string(++count_), "revocation",
			   { { "subscription",
			       { { "type", "channel.chat.message" }, { "status", status } } } },
			   "channel.chat.message").dump());
}

void FakeTwitch::expire_access()
{
	auto l = lock();

	access_ = fresh("vencida");
}

void FakeTwitch::expire_all()
{
	auto l = lock();

	access_.clear();
	renewal_.clear();
}

std::vector<std::string> FakeTwitch::sent() { auto l = lock(); return sent_; }
std::vector<std::string> FakeTwitch::problems() { auto l = lock(); return problems_; }
std::set<std::string> FakeTwitch::secrets() { auto l = lock(); return secrets_; }
int FakeTwitch::logins() { auto l = lock(); return logins_; }
int FakeTwitch::validations() { auto l = lock(); return validations_; }
int FakeTwitch::refreshes() { auto l = lock(); return refreshes_; }
int FakeTwitch::connections() { auto l = lock(); return opened_; }
int FakeTwitch::subscriptions() { auto l = lock(); return subscriptions_; }
