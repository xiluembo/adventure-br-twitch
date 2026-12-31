// Um pedido HTTP por vez, sem expor a biblioteca usada
#pragma once

#include <cstdint>
#include <optional>
#include <string>
#include <utility>
#include <vector>

namespace advent::twitch {

struct HttpRequest {
	std::string method, url;
	std::vector<std::pair<std::string, std::string>> headers;
	std::string body, type; // type: Content-Type
};

struct HttpReply {
	int status = 0; // 0: não houve resposta
	std::string body;
	std::string error;          // por que não houve
	bool maybe = false;         // sem resposta, mas o pedido pode ter sido atendido
	std::optional<std::int64_t> reset; // Ratelimit-Reset, em segundos desde 1970

	bool ok() const { return status >= 200 && status < 300; }
};

// Espera até uns 15 segundos. Usa HTTPS_PROXY, se houver.
HttpReply http(const HttpRequest &request);

// "a=b&c=d", com os valores codificados
std::string form(const std::vector<std::pair<std::string, std::string>> &fields);
std::string encode(const std::string &value);

struct Proxy {
	std::string host;
	int port;
};
std::optional<Proxy> proxy_for(const std::string &url);

} // namespace advent::twitch
