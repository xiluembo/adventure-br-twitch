// Liga a sessão ao chat da Twitch: login, conexão, envio e recebimento. Uma linha de
// execução faz tudo; as da rede só deixam recados.
//
// O relógio da sessão só anda com a conexão no ar: uma queda não gasta o tempo de ninguém.
#pragma once

#include <condition_variable>
#include <functional>
#include <map>
#include <memory>
#include <mutex>
#include <set>

#include "advent/host/session.hpp"
#include "advent/twitch/api.hpp"
#include "advent/twitch/link.hpp"
#include "advent/twitch/outbox.hpp"
#include "advent/twitch/socket.hpp"

namespace advent::twitch {

struct Config {
	Endpoints endpoints;
	std::string client = default_client;
	std::string channel; // vazio: o da própria conta
	std::string campaign; // vazio: a última usada
	std::filesystem::path credentials;

	// Para o HUD: a sessão e o que ela disse. O último diz se o relógio dela está andando.
	std::function<void(const Session &, const std::vector<Output> &, bool)> watch;
};

class Bot {
public:
	using Print = std::function<void(const std::string &)>;

	Bot(Config config, Settings settings, std::filesystem::path directory,
	    Session::Hooks hooks, Print print);
	~Bot();

	// Até stop(), ou até não dar para continuar. Devolve o código de saída. Lança o mesmo
	// que Session::start().
	int run(bool fresh = false);

	// De qualquer linha de execução
	void stop();
	void type(std::string line); // o que o streamer escreveu no terminal

private:
	using Task = std::function<void()>;
	enum class Stage { signing_in, waiting_login, playing };

	Config config_;
	Settings settings_;
	Session::Hooks hooks_;
	Print print_;
	Auth auth_;
	Api api_;
	Link link_;
	Outbox outbox_;
	Session session_;
	bool started_ = false, fresh_ = false;

	std::mutex mutex_;
	std::condition_variable wake_, work_;
	std::deque<Task> mail_, jobs_; // para a principal; para a da rede
	bool closing_ = false;
	std::thread worker_;
	std::map<int, std::unique_ptr<Socket>> sockets_;

	bool done_ = false;
	int result_ = 0;
	Stage stage_ = Stage::signing_in;
	Account speaker_, channel_;
	std::optional<Millis> check_at_, poll_at_;
	int failures_ = 0;
	DeviceCode device_;
	Millis device_until_ = 0;

	Millis last_ = 0, played_ = 0; // o relógio da sessão
	std::optional<Millis> down_since_;
	std::deque<Message> held_;     // podem ser do próprio jogo
	std::map<std::string, std::optional<int>> ages_;
	std::map<std::string, std::vector<Message>> strangers_; // idade ainda desconhecida
	bool asking_ages_ = false;

	void post(Task task);                    // para a linha principal
	void job(Task task, bool first = false); // para a da rede
	void work();

	void sign_in(); // ou confere o login, se já estiver jogando
	void signed_in(Auth::State state, const Account &account, const Account &channel,
		       const std::string &error);
	void ask_login();
	void poll_login();
	void lose_login();
	void quit(int result, const std::string &why);

	void advance(Millis now);
	void obey();
	void subscribe(const std::string &session);
	void deliver(const Envelope &envelope);
	void hear(Message message);
	void ask_ages();
	void send();
	void show();
	std::optional<Millis> next_time() const;
};

} // namespace advent::twitch
