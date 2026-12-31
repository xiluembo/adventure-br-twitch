// Uma conexão WebSocket só de leitura, em linha de execução própria
#pragma once

#include <atomic>
#include <functional>
#include <string>
#include <thread>

namespace advent::twitch {

class Socket {
public:
	// As funções são chamadas na linha de execução da conexão. closed vem uma vez, por
	// último, com o motivo, a não ser que hang_up() tenha sido chamado antes.
	Socket(std::string url, std::function<void(std::string)> text,
	       std::function<void(std::string)> closed);
	~Socket(); // desliga e espera

	void hang_up() { stop_ = true; } // sem esperar
	bool finished() const { return finished_; }

private:
	std::atomic<bool> stop_ = false, finished_ = false;
	std::thread thread_;
};

} // namespace advent::twitch
