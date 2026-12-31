#include "advent/twitch/auth.hpp"

#include <algorithm>
#include <cstdlib>

#include "advent/host/file.hpp"
#include "advent/twitch/events.hpp"

namespace advent::twitch {

using nlohmann::json;

const char default_client[] = "o30lshm0ryj0e3q56ibg9foms2rzw8";

namespace {

const char scopes[] = "user:read:chat user:write:chat";
const char form_type[] = "application/x-www-form-urlencoded";

std::filesystem::path from_environment(const char *name)
{
#ifdef _WIN32
	std::wstring wide(name, name + std::char_traits<char>::length(name));
	const wchar_t *value = _wgetenv(wide.c_str());
#else
	const char *value = std::getenv(name);
#endif
	return value ? std::filesystem::path(value) : std::filesystem::path();
}

} // namespace

std::filesystem::path default_credentials()
{
#ifdef _WIN32
	std::filesystem::path base = from_environment("LOCALAPPDATA");
#else
	std::filesystem::path base = from_environment("XDG_CONFIG_HOME");

	if (base.empty() || base.is_relative())
		base = from_environment("HOME") / ".config";
#endif
	return base / "adventure-br" / "twitch.json";
}

Auth::Auth(Endpoints endpoints, std::string client, std::filesystem::path file)
	: endpoints_(std::move(endpoints)), client_(std::move(client)), file_(std::move(file))
{
	std::error_code error;

	if (!std::filesystem::exists(file_, error))
		return;

	json j = json::parse(read_file(file_), nullptr, false);

	if (j.is_object() && text_at(j, "/cliente") == client_) {
		access_ = text_at(j, "/acesso");
		renewal_ = text_at(j, "/renovacao");
	}
}

// Só a mensagem da Twitch: a resposta inteira poderia ter uma chave
std::string Auth::message_of(const HttpReply &r) const
{
	if (!r.status)
		return r.error;

	json j = json::parse(r.body, nullptr, false);
	std::string text = j.is_object() ? text_at(j, "/message") : "";

	return std::to_string(r.status) + (text.empty() ? "" : " " + text);
}

// A chave de renovação só serve uma vez: a nova vai para o disco antes de ser usada
bool Auth::keep(const std::string &reply)
{
	json j = json::parse(reply, nullptr, false);

	if (!j.is_object() || text_at(j, "/access_token").empty())
		return false;
	access_ = text_at(j, "/access_token");
	renewal_ = text_at(j, "/refresh_token");
	error_.clear();
	try {
		if (!std::filesystem::exists(file_.parent_path())) {
			std::filesystem::create_directories(file_.parent_path());
			std::filesystem::permissions(file_.parent_path(),
						     std::filesystem::perms::owner_all);
		}
		replace_file(file_, json{ { "cliente", client_ },
					  { "acesso", access_ },
					  { "renovacao", renewal_ } }
					    .dump(1, '\t') + "\n");
	} catch (const std::exception &e) { // vale até o programa fechar
		error_ = std::string("não consegui guardar o login: ") + e.what();
	}
	return true;
}

Auth::State Auth::validate()
{
	HttpReply r = http({ "GET", endpoints_.id + "/oauth2/validate",
			     { { "Authorization", "OAuth " + access_ } }, "", "" });

	if (r.status == 401)
		return State::login_needed;
	if (!r.ok()) {
		error_ = message_of(r);
		return State::offline;
	}

	json j = json::parse(r.body, nullptr, false);

	if (!j.is_object())
		return State::offline;
	account_ = { text_at(j, "/user_id"), text_at(j, "/login") };
	for (const char *needed : { "user:read:chat", "user:write:chat" })
		if (!j.contains("scopes") || !j["scopes"].is_array() ||
		    std::find(j["scopes"].begin(), j["scopes"].end(), needed) == j["scopes"].end()) {
			error_ = "faltam permissões";
			access_.clear();
			renewal_.clear();
			return State::login_needed;
		}
	return account_.id.empty() ? State::login_needed : State::ready;
}

Auth::State Auth::check()
{
	error_.clear();
	if (access_.empty() && renewal_.empty())
		return State::login_needed;

	State state = access_.empty() ? State::login_needed : validate();

	return state == State::login_needed && !renewal_.empty() ? refresh() : state;
}

Auth::State Auth::refresh()
{
	if (renewal_.empty())
		return State::login_needed;

	HttpReply r = http({ "POST", endpoints_.id + "/oauth2/token", {},
			     form({ { "client_id", client_ },
				    { "grant_type", "refresh_token" },
				    { "refresh_token", renewal_ } }),
			     form_type });

	if (r.ok() && keep(r.body)) {
		std::string warning = error_;
		State state = validate();

		if (error_.empty())
			error_ = warning;
		return state;
	}
	error_ = message_of(r);
	if (r.status != 400 && r.status != 401)
		return State::offline;
	access_.clear();
	renewal_.clear();
	return State::login_needed;
}

std::optional<DeviceCode> Auth::begin_login()
{
	HttpReply r = http({ "POST", endpoints_.id + "/oauth2/device", {},
			     form({ { "client_id", client_ }, { "scopes", scopes } }), form_type });
	json j = r.ok() ? json::parse(r.body, nullptr, false) : json();
	DeviceCode d;

	if (!j.is_object()) {
		error_ = message_of(r);
		return std::nullopt;
	}
	d.code = text_at(j, "/device_code");
	d.user_code = text_at(j, "/user_code");
	d.url = text_at(j, "/verification_uri");
	if (j.contains("interval") && j["interval"].is_number_integer())
		d.interval = std::clamp(j["interval"].get<int>(), 1, 60);
	if (j.contains("expires_in") && j["expires_in"].is_number_integer())
		d.lifetime = std::clamp(j["expires_in"].get<int>(), 10, 3600);
	if (d.code.empty() || d.user_code.empty() || d.url.empty()) {
		error_ = "resposta inesperada";
		return std::nullopt;
	}
	return d;
}

Auth::Poll Auth::poll_login(const DeviceCode &d)
{
	HttpReply r = http({ "POST", endpoints_.id + "/oauth2/token", {},
			     form({ { "client_id", client_ },
				    { "scopes", scopes },
				    { "device_code", d.code },
				    { "grant_type",
				      "urn:ietf:params:oauth:grant-type:device_code" } }),
			     form_type });

	if (r.ok() && keep(r.body))
		return Poll::done;
	error_ = message_of(r);
	if (error_.find("authorization_pending") != std::string::npos)
		return Poll::pending;
	if (error_.find("slow_down") != std::string::npos)
		return Poll::slower;
	return r.status == 400 || r.status == 401 || r.status == 403 ? Poll::expired
								     : Poll::offline;
}

void Auth::forget()
{
	std::error_code error;

	if (!access_.empty())
		http({ "POST", endpoints_.id + "/oauth2/revoke", {},
		       form({ { "client_id", client_ }, { "token", access_ } }), form_type });
	access_.clear();
	renewal_.clear();
	std::filesystem::remove(file_, error);
	if (error)
		error_ = to_utf8(file_) + ": " + error.message();
}

} // namespace advent::twitch
