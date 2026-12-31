// Liga uma sessão às páginas: o que ela mostra, e o que o painel manda para ela.
#pragma once

#include <deque>
#include <mutex>

#include "advent/host/session.hpp"
#include "advent/hud/scene.hpp"
#include "advent/hud/server.hpp"

namespace advent::hud {

class Hud {
public:
	explicit Hud(Options options) : server_(std::move(options)) {}

	// Para Session::Hooks::watch
	void step(const Step &step) { history_.step(step); }

	// Depois de cada mensagem ou prazo, com o que a sessão disse. running: o relógio dela
	// está andando.
	void update(const Session &session, const std::vector<Output> &said, bool running = true);

	// Sem sessão, ao reproduzir uma expedição gravada
	void show(int expedition, bool over);

	std::string address() const { return "http://localhost:" + std::to_string(server_.port()); }
	std::string greeting() const; // os endereços, para o terminal

	Server &server() { return server_; }

private:
	History history_;
	std::deque<nlohmann::json> notices_, log_;
	int numbered_ = 0;
	nlohmann::json last_;
	std::chrono::steady_clock::time_point end_;
	Server server_; // por último: a rede para antes de o resto sumir

	void publish(nlohmann::json state);
};

} // namespace advent::hud
