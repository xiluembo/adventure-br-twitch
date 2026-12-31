// Linhas do teclado e do painel, na ordem em que chegam. O teclado fica em outra linha de
// execução, para os prazos correrem enquanto ninguém escreve.
#pragma once

#include <chrono>
#include <condition_variable>
#include <cstring>
#include <mutex>
#include <optional>
#include <queue>
#include <string>

extern "C" {
#include "console.h"
}

namespace advent {

class Inbox {
public:
	// Até @sair ou o fim da entrada
	void listen()
	{
		char line[1024];

		while (console_gets(line, sizeof(line))) {
			line[std::strcspn(line, "\r\n")] = '\0';
			push(line);
			if (!std::strcmp(line, "@sair"))
				return;
		}

		std::lock_guard lock(mutex_);

		ended_ = true;
		ready_.notify_one();
	}

	void push(std::string line)
	{
		std::lock_guard lock(mutex_);

		lines_.push(std::move(line));
		ready_.notify_one();
	}

	// nullopt: passou o tempo, ou a entrada acabou. wait em milissegundos; sem ele, espera.
	std::optional<std::string> next(std::optional<long long> wait)
	{
		std::unique_lock lock(mutex_);
		auto awake = [&] { return !lines_.empty() || ended_; };

		if (wait)
			ready_.wait_for(lock, std::chrono::milliseconds(*wait), awake);
		else
			ready_.wait(lock, awake);
		if (lines_.empty())
			return std::nullopt;

		std::string line = std::move(lines_.front());

		lines_.pop();
		return line;
	}

	bool ended()
	{
		std::lock_guard lock(mutex_);

		return ended_ && lines_.empty();
	}

private:
	std::mutex mutex_;
	std::condition_variable ready_;
	std::queue<std::string> lines_;
	bool ended_ = false;
};

} // namespace advent
