// O servidor das páginas. Só responde a este computador, e só o painel, com a chave dele,
// consegue mudar alguma coisa. O que se publica nos canais públicos qualquer página daqui lê:
// nada que o jogo não tenha mostrado pode entrar neles.
#pragma once

#include <condition_variable>
#include <filesystem>
#include <functional>
#include <map>
#include <memory>
#include <mutex>
#include <string>
#include <thread>
#include <vector>

#include <nlohmann/json.hpp>

#include "advent/hud/media.hpp"

namespace advent::hud {

struct Options {
	int port = 9134;                 // 0 escolhe uma livre
	std::filesystem::path web;       // as páginas; vazio procura
	std::filesystem::path pictures;  // imagens suas, no lugar das de web/imagens
	std::filesystem::path sounds;    // o mesmo para web/sons
	std::filesystem::path themes;    // e para web/temas
	std::filesystem::path directory; // onde ficam a chave do painel e a aparência
	std::function<void(std::string)> command; // o que o painel mandou, como se digitado.
						  // Chamado de outra linha de execução.
	std::function<std::string(int)> diary; // o diário de uma expedição, em JSON, ou "" se não
					       // há. Também de outra linha de execução.
	std::string address = "127.0.0.1"; // "0.0.0.0" só em um contêiner, que isola a rede
};

class Server {
public:
	// Lança std::runtime_error se não conseguir a porta ou não achar as páginas
	explicit Server(Options options);
	~Server();
	Server(const Server &) = delete;
	Server &operator=(const Server &) = delete;

	int port() const { return port_; }
	const std::string &key() const { return key_; }

	// De qualquer linha de execução. Só avisa quem está vendo se o texto mudou.
	void publish(const std::string &channel, const nlohmann::json &data, bool secret = false);

	// Publica as imagens e os sons desta situação. sounds: os efeitos que acabaram de acontecer.
	void show(const nlohmann::json &state, const std::vector<std::string> &sounds);

private:
	struct Channel {
		std::string text;
		int version = 0;
		bool secret = false;
		std::chrono::steady_clock::time_point since;
	};
	struct Http;

	Options options_;
	int port_ = 0;
	std::string key_;
	std::unique_ptr<Http> http_;
	std::thread thread_, watcher_;

	std::mutex mutex_;
	std::condition_variable changed_;
	std::map<std::string, Channel> channels_;
	bool closing_ = false;
	int streams_ = 0;

	std::mutex media_mutex_; // antes de mutex_, se precisar dos dois
	Media media_;
	int media_version_ = 1;
	nlohmann::json shown_, heard_; // a última situação, e os últimos sons
	int effects_ = 0;

	void routes();
	void load_look();
	void save_look(const nlohmann::json &wanted);
	void watch_files();
	void publish_media();
	void publish_scene();
	bool has_theme(const std::string &id);
};

// Onde estão as páginas: ao lado do programa instalado, ou no código-fonte
std::filesystem::path find_web();

} // namespace advent::hud
