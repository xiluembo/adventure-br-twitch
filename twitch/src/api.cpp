#include "advent/twitch/api.hpp"

#include <chrono>
#include <cstdio>

#include "advent/twitch/events.hpp"

namespace advent::twitch {

using nlohmann::json;

std::optional<std::int64_t> parse_time(const std::string &text)
{
	int y, h, min, s;
	unsigned m, d;

	if (std::sscanf(text.c_str(), "%4d-%2u-%2uT%2d:%2d:%2d", &y, &m, &d, &h, &min, &s) != 6)
		return std::nullopt;

	std::chrono::year_month_day date{ std::chrono::year(y), std::chrono::month(m),
					  std::chrono::day(d) };

	if (!date.ok())
		return std::nullopt;
	return std::chrono::sys_days(date).time_since_epoch().count() * std::int64_t(86'400) +
	       h * 3600 + min * 60 + s;
}

HttpReply Api::call(const std::string &method, const std::string &path, const json &body)
{
	HttpReply r;

	login_lost_ = false;
	for (int i = 0; i < 2; ++i) {
		r = http({ method, endpoints_.api + "/helix/" + path,
			   { { "Authorization", "Bearer " + auth_.access() },
			     { "Client-Id", auth_.client() } },
			   body.is_null() ? "" : body.dump(),
			   body.is_null() ? "" : "application/json" });
		if (r.status != 401 || i)
			break;

		Auth::State state = auth_.refresh();

		if (state == Auth::State::login_needed) {
			login_lost_ = true;
			break;
		}
		if (state == Auth::State::offline) {
			r = {};
			r.error = auth_.error();
			break;
		}
	}
	if (r.ok()) {
		error_.clear();
	} else if (!r.status) {
		error_ = r.error;
	} else {
		json j = json::parse(r.body, nullptr, false);

		error_ = std::to_string(r.status);
		if (j.is_object() && !text_at(j, "/message").empty())
			error_ += " " + text_at(j, "/message");
	}
	return r;
}

std::optional<Account> Api::find_user(const std::string &login, bool &found)
{
	HttpReply r = call("GET", "users?login=" + encode(login));
	json j = r.ok() ? json::parse(r.body, nullptr, false) : json();
	Account a{ text_at(j, "/data/0/id"), text_at(j, "/data/0/login") };

	found = !a.id.empty() || !(r.ok() || r.status == 400);
	return a.id.empty() ? std::nullopt : std::optional(a);
}

std::map<std::string, std::int64_t> Api::created(const std::vector<std::string> &ids)
{
	std::map<std::string, std::int64_t> out;
	std::string query;

	for (const auto &id : ids)
		query += (query.empty() ? "users?id=" : "&id=") + encode(id);

	HttpReply r = call("GET", query);
	json j = r.ok() ? json::parse(r.body, nullptr, false) : json();

	if (j.is_object() && j.contains("data") && j["data"].is_array())
		for (const auto &user : j["data"])
			if (auto at = parse_time(text_at(user, "/created_at")))
				out[text_at(user, "/id")] = *at;
	return out;
}

int Api::subscribe(const std::string &event, const json &condition, const std::string &session)
{
	return call("POST", "eventsub/subscriptions",
		    { { "type", event },
		      { "version", "1" },
		      { "condition", condition },
		      { "transport", { { "method", "websocket" }, { "session_id", session } } } })
		.status;
}

Sent Api::send(const std::string &channel, const std::string &text)
{
	HttpReply r = call("POST", "chat/messages",
			   { { "broadcaster_id", channel },
			     { "sender_id", auth_.account().id },
			     { "message", text } });
	Sent s;

	s.why = error_;
	if (r.ok()) {
		json j = json::parse(r.body, nullptr, false);

		s.id = text_at(j, "/data/0/message_id");
		if (j.is_object() && j.contains("/data/0/is_sent"_json_pointer) &&
		    j["/data/0/is_sent"_json_pointer] == json(false)) {
			std::string code = text_at(j, "/data/0/drop_reason/code");

			s.id.clear();
			s.result = code == "msg_duplicate" || code == "unique_mode" ?
					   Sent::Result::repeated :
				   code == "slow_mode" ? Sent::Result::later :
							 Sent::Result::refused;
			s.wait = code == "slow_mode" ? 10'000 : 0;
			s.why = code + ": " + text_at(j, "/data/0/drop_reason/message");
		} else {
			s.result = Sent::Result::ok;
		}
	} else if (r.status == 429) {
		std::int64_t now = std::chrono::duration_cast<std::chrono::seconds>(
					   std::chrono::system_clock::now().time_since_epoch())
					   .count();

		s.result = Sent::Result::later;
		s.wait = r.reset && *r.reset > now ? std::min<Millis>(*r.reset - now, 60) * 1000
						   : 5'000;
	} else if (r.status == 401 || (!r.status && !r.maybe)) {
		s.result = Sent::Result::later;
		s.wait = 5'000;
	} else if (!r.status || r.status >= 500) {
		s.result = Sent::Result::unknown;
	} else {
		s.result = Sent::Result::refused;
	}
	return s;
}

} // namespace advent::twitch
