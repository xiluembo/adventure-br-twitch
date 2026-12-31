#include "advent/twitch/check.hpp"

#include <atomic>
#include <chrono>
#include <future>
#include <memory>

#include "advent/twitch/http.hpp"
#include "advent/twitch/socket.hpp"

namespace advent::twitch {

namespace {

// Sem chave, a Twitch recusa o pedido: qualquer resposta mostra que a conexão segura funciona
Check reach(const std::string &what, const std::string &url, const std::string &client)
{
	const HttpReply reply = http({ "GET", url, { { "Client-Id", client } }, "", "" });

	return { reply.status != 0, what, reply.status ? "" : reply.error };
}

Check listen(const std::string &url)
{
	const char *const what = "Eventos do chat";
	auto answer = std::make_shared<std::promise<std::string>>();
	auto told = std::make_shared<std::atomic<bool>>(false);
	auto finish = [answer, told](const std::string &problem) {
		if (!told->exchange(true))
			answer->set_value(problem);
	};
	auto result = answer->get_future();
	Socket socket(
		url,
		[finish](const std::string &text) {
			if (text.find("session_welcome") != std::string::npos)
				finish("");
		},
		[finish](const std::string &why) { finish(why.empty() ? "a conexão se fechou" : why); });

	if (result.wait_for(std::chrono::seconds(12)) != std::future_status::ready)
		return { false, what, "a Twitch não respondeu a tempo" };

	const std::string problem = result.get();

	return { problem.empty(), what, problem };
}

} // namespace

void check_connection(const Config &config, const std::function<void(const Check &)> &tell)
{
	std::error_code error;

	tell(reach("Login da Twitch", config.endpoints.id + "/oauth2/validate", config.client));
	tell(reach("API da Twitch", config.endpoints.api + "/helix/users", config.client));
	tell(listen(config.endpoints.events));

	if (!std::filesystem::exists(config.credentials, error)) {
		tell({ true, "Sua conta", "ainda não entrou. O jogo pede ao começar" });
		return;
	}

	Auth auth(config.endpoints, config.client, config.credentials);

	switch (auth.check()) {
	case Auth::State::ready:
		tell({ true, "Sua conta", auth.account().login });
		break;
	case Auth::State::login_needed:
		tell({ true, "Sua conta", "o login venceu. O jogo pede outro ao começar" });
		break;
	case Auth::State::offline:
		tell({ false, "Sua conta", auth.error() });
		break;
	}
}

} // namespace advent::twitch
