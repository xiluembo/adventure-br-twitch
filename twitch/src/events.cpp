#include "advent/twitch/events.hpp"

#include <algorithm>

namespace advent::twitch {

using nlohmann::json;

std::string text_at(const json &j, const char *pointer)
{
	json::json_pointer p(pointer);

	return j.contains(p) && j.at(p).is_string() ? j.at(p).get<std::string>() : "";
}

std::optional<Envelope> read_envelope(const std::string &text)
{
	json j = json::parse(text, nullptr, false);
	Envelope e;

	if (!j.is_object())
		return std::nullopt;
	e.id = text_at(j, "/metadata/message_id");
	e.type = text_at(j, "/metadata/message_type");
	e.subscription = text_at(j, "/metadata/subscription_type");
	if (e.type.empty())
		return std::nullopt;
	if (j.contains("payload") && j["payload"].is_object())
		e.payload = std::move(j["payload"]);
	else
		e.payload = json::object();
	return e;
}

namespace {

Role role_of(const json &event)
{
	Role best = Role::everyone;

	if (text_at(event, "/chatter_user_id") == text_at(event, "/broadcaster_user_id"))
		return Role::streamer;
	if (!event.contains("badges") || !event["badges"].is_array())
		return best;
	for (const auto &badge : event["badges"]) {
		std::string set = text_at(badge, "/set_id");
		Role role = set == "broadcaster" ? Role::streamer :
			    set == "moderator" || set == "lead_moderator" ? Role::moderator :
			    set == "vip" ? Role::vip :
			    set == "subscriber" || set == "founder" ? Role::subscriber :
								      Role::everyone;

		best = std::max(best, role);
	}
	return best;
}

// Alguns programas de chat põem caracteres invisíveis para poder repetir uma mensagem
void drop_invisible(std::string &s)
{
	for (const char *bad : { "\xF3\xA0\x80\x80", "\xCD\x8F", "\xE2\x80\x8B" })
		for (auto at = s.find(bad); at != std::string::npos; at = s.find(bad, at))
			s.erase(at, std::char_traits<char>::length(bad));
}

} // namespace

std::optional<Message> read_message(const json &event, const std::string &self)
{
	std::string source = text_at(event, "/source_broadcaster_user_id");
	Message m;

	if (!source.empty() && source != text_at(event, "/broadcaster_user_id"))
		return std::nullopt;
	m.id = text_at(event, "/message_id");
	m.user = text_at(event, "/chatter_user_id");
	m.login = text_at(event, "/chatter_user_login");
	m.name = text_at(event, "/chatter_user_name");
	m.role = role_of(event);
	if (m.id.empty() || m.user.empty())
		return std::nullopt;
	if (m.name.empty())
		m.name = m.login;

	json::json_pointer where("/message/fragments");

	if (event.contains(where) && event.at(where).is_array() && !event.at(where).empty()) {
		for (const auto &f : event.at(where)) {
			std::string type = text_at(f, "/type");

			if (type == "emote" || type == "cheermote" || type == "gif")
				continue; // "norte Kappa" também é um voto
			if (type == "mention" && text_at(f, "/mention/user_id") == self &&
			    m.text.find_first_not_of(' ') == std::string::npos)
				continue;
			m.text += text_at(f, "/text");
		}
	} else {
		m.text = text_at(event, "/message/text");
	}
	drop_invisible(m.text);
	if (m.text.rfind("\1" "ACTION ", 0) == 0) // "/me norte"
		m.text.erase(0, 8);
	if (!m.text.empty() && m.text.back() == '\1')
		m.text.pop_back();
	// Uma resposta começa com "@nome "
	if (!m.text.empty() && m.text[0] == '@' && text_at(event, "/reply/parent_user_id") == self)
		m.text.erase(0, std::min(m.text.find(' '), m.text.size()));
	return m;
}

} // namespace advent::twitch
