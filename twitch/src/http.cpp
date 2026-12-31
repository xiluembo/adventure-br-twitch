#include "advent/twitch/http.hpp"

#include <charconv>
#include <cstdlib>

#include <httplib.h>

namespace advent::twitch {

std::string encode(const std::string &value)
{
	static const char hex[] = "0123456789ABCDEF";
	std::string out;

	for (unsigned char c : value) {
		if ((c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') || (c >= '0' && c <= '9') ||
		    c == '-' || c == '_' || c == '.' || c == '~') {
			out += static_cast<char>(c);
		} else {
			out += '%';
			out += hex[c >> 4];
			out += hex[c & 15];
		}
	}
	return out;
}

std::string form(const std::vector<std::pair<std::string, std::string>> &fields)
{
	std::string out;

	for (const auto &[name, value] : fields)
		out += (out.empty() ? "" : "&") + name + "=" + encode(value);
	return out;
}

// Só "http://endereço:porta", sem senha. Conexões locais nunca passam por ele.
std::optional<Proxy> proxy_for(const std::string &url)
{
	const char *set = std::getenv("HTTPS_PROXY");

	if (!set)
		set = std::getenv("https_proxy");
	if (!set || (url.rfind("https://", 0) != 0 && url.rfind("wss://", 0) != 0))
		return std::nullopt;

	std::string s = set;

	if (s.rfind("http://", 0) == 0)
		s.erase(0, 7);
	while (!s.empty() && s.back() == '/')
		s.pop_back();

	auto colon = s.rfind(':');
	Proxy p{ s.substr(0, colon), 0 };

	if (colon == std::string::npos || p.host.empty() ||
	    p.host.find('@') != std::string::npos ||
	    std::from_chars(s.data() + colon + 1, s.data() + s.size(), p.port).ec != std::errc())
		return std::nullopt;
	return p;
}

HttpReply http(const HttpRequest &r)
{
	HttpReply reply;
	auto host = r.url.find("://");
	auto path = host == std::string::npos ? host : r.url.find('/', host + 3);

	if (path == std::string::npos) {
		reply.error = "endereço inválido";
		return reply;
	}

	httplib::Client client(r.url.substr(0, path));
	httplib::Request q;

	client.set_connection_timeout(5);
	client.set_write_timeout(5);
	client.set_read_timeout(8);
	if (auto proxy = proxy_for(r.url))
		client.set_proxy(proxy->host, proxy->port);
	q.method = r.method;
	q.path = r.url.substr(path);
	q.body = r.body;
	for (const auto &[name, value] : r.headers)
		q.set_header(name, value);
	if (!r.type.empty())
		q.set_header("Content-Type", r.type);

	auto result = client.send(q);

	if (!result) {
		reply.error = httplib::to_string(result.error());
		reply.maybe = result.error() == httplib::Error::Read ||
			      result.error() == httplib::Error::Write ||
			      result.error() == httplib::Error::ConnectionClosed ||
			      result.error() == httplib::Error::Unknown;
		return reply;
	}
	reply.status = result->status;
	reply.body = result->body;
	if (result->has_header("Ratelimit-Reset")) {
		std::string s = result->get_header_value("Ratelimit-Reset");
		std::int64_t at = 0;

		if (std::from_chars(s.data(), s.data() + s.size(), at).ec == std::errc())
			reply.reset = at;
	}
	return reply;
}

} // namespace advent::twitch
