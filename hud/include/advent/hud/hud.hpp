// Liga uma sessão às páginas: o que ela mostra, e o que o painel manda para ela.
#pragma once

#include <deque>
#include <mutex>
#include <optional>

#include "advent/host/session.hpp"
#include "advent/host/scene.hpp"
#include "advent/hud/server.hpp"

namespace advent::hud {

class Hud {
public:
	explicit Hud(Options options);

	// Depois de cada mensagem ou prazo, com o que a sessão disse. running: o relógio dela
	// está andando.
	void update(const Session &session, const std::vector<Output> &said, bool running = true);

	// Sem sessão, ao reproduzir uma expedição gravada
	void show(const History &history, const Memory &memory, bool over);

	std::string address() const { return "http://localhost:" + std::to_string(server_.port()); }
	std::string greeting() const; // os endereços, para o terminal

	Server &server() { return server_; }

private:
	std::deque<nlohmann::json> notices_, log_;
	int numbered_ = 0;
	std::optional<int> heard_; // sons já publicados
	std::optional<int> awarded_; // e conquistas

	// O que as páginas perguntam de outra linha de execução
	std::mutex diary_mutex_;
	std::string diary_;
	int expedition_ = 0;
	std::filesystem::path directory_; // das outras expedições; vazio se não há
	std::shared_ptr<const Memory> reader_;

	int remembered_ = 0; // a versão da memória que já foi publicada
	nlohmann::json campaigns_, inscriptions_;
	nlohmann::json last_;
	std::chrono::steady_clock::time_point end_;
	Server server_; // por último: a rede para antes de o resto sumir

	std::string read(int expedition);
	bool remember(const Memory &memory, const std::string &campaign,
		      const std::filesystem::path &directory);
	void publish(const History &history, nlohmann::json state, const nlohmann::json &aids,
		     bool award);
};

} // namespace advent::hud
