// Um chat de mentira no terminal: serve para jogar, testar configurações e ensaiar uma
// transmissão sem a Twitch.
#include <chrono>
#include <condition_variable>
#include <cstdio>
#include <cstring>
#include <iterator>
#include <mutex>
#include <queue>
#include <thread>

#include "chat.hpp"

extern "C" {
#include "console.h"
}

namespace {

using namespace advent;

const char usage[] =
	"advent-chatsim [opções]\n"
	"\n"
	"Escreva como o streamer, ou por outra pessoa: \"ana: norte\", \"bia(moderador): !pausar\".\n"
	"Papéis: todos, inscrito, vip, moderador, streamer. Para sair: @sair\n"
	"\n"
	"  --pasta <pasta>      onde ficam as expedições (padrão: expedicoes)\n"
	"  --config <arquivo>   configuração em JSON\n"
	"  --pessoas <n>        gente simulada votando\n"
	"  --nova               começa outra expedição em vez de retomar a última\n"
	"  --semente <n>        repete a sorte\n"
	"  --roteiro <arquivo>  executa um roteiro, sem esperar o tempo passar\n"
	"  --config-padrao      mostra a configuração padrão\n";

// O teclado em outra linha de execução, para os prazos correrem enquanto ninguém escreve
struct Keyboard {
	std::mutex mutex;
	std::condition_variable ready;
	std::queue<std::string> lines;
	bool ended = false;

	void listen()
	{
		char line[1024];

		while (console_gets(line, sizeof(line))) {
			std::lock_guard lock(mutex);

			line[std::strcspn(line, "\r\n")] = '\0';
			lines.emplace(line);
			ready.notify_one();
			if (lines.back() == "@sair")
				return;
		}

		std::lock_guard lock(mutex);

		ended = true;
		ready.notify_one();
	}
};

Millis now()
{
	using namespace std::chrono;

	return duration_cast<milliseconds>(steady_clock::now().time_since_epoch()).count();
}

void show(Session &session)
{
	for (const auto &out : session.take_output())
		chatsim::print(out);
	std::fflush(stdout);
}

int live(Session &session, int people, bool fresh)
{
	Keyboard keyboard;
	chatsim::Chat chat;
	std::optional<chatsim::Crowd> crowd;
	Millis begin = now();

	if (people > 0)
		crowd.emplace(people, static_cast<std::uint32_t>(begin));
	session.start(0, fresh);
	show(session);

	std::thread reader([&] { keyboard.listen(); });

	for (;;) {
		std::optional<Millis> until = session.deadline();
		std::string line;
		bool typed = false;

		if (crowd && (!until || crowd->next() < *until))
			until = crowd->next();
		{
			std::unique_lock lock(keyboard.mutex);
			auto awake = [&] { return !keyboard.lines.empty() || keyboard.ended; };

			if (until)
				keyboard.ready.wait_for(
					lock, std::chrono::milliseconds(*until - (now() - begin)),
					awake);
			else
				keyboard.ready.wait(lock, awake);
			if (!keyboard.lines.empty()) {
				line = std::move(keyboard.lines.front());
				keyboard.lines.pop();
				typed = true;
			} else if (keyboard.ended) {
				break;
			}
		}

		Millis at = now() - begin;

		if (typed && line == "@sair")
			break;
		if (typed) {
			auto m = chat.read(line);

			session.message(at, m ? *m : chat.from("streamer", line));
		} else {
			session.tick(at);
		}
		if (crowd && crowd->next() <= at) {
			Message m = crowd->speak(chat, session.view());

			std::printf("%s: %s\n", m.name.c_str(), m.text.c_str());
			session.message(at, m);
		}
		show(session);
	}
	reader.join();
	session.close();
	return 0;
}

std::optional<unsigned long> to_number(const char *s)
{
	char *end;
	unsigned long n = std::strtoul(s, &end, 10);

	return *s >= '0' && *s <= '9' && !*end ? std::optional(n) : std::nullopt;
}

int run(int argc, char **argv)
{
	std::string directory = "expedicoes", script;
	Settings settings;
	std::optional<unsigned long> seed;
	int people = 0;
	bool fresh = false;

	for (int i = 1; i < argc; ++i) {
		std::string arg = argv[i];
		const char *value = i + 1 < argc ? argv[i + 1] : nullptr;

		if (arg == "--config-padrao") {
			std::printf("%s\n", Settings().to_json().dump(2).c_str());
			return 0;
		}
		if (arg == "--nova") {
			fresh = true;
			continue;
		}
		if (arg != "--pasta" && arg != "--config" && arg != "--pessoas" &&
		    arg != "--semente" && arg != "--roteiro") {
			std::fputs(usage, arg == "--help" || arg == "-h" ? stdout : stderr);
			return arg == "--help" || arg == "-h" ? 0 : 2;
		}
		if (!value) {
			std::fprintf(stderr, "%s: falta o valor\n", arg.c_str());
			return 2;
		}
		++i;
		if (arg == "--pasta")
			directory = value;
		else if (arg == "--config")
			settings = Settings::from_json(nlohmann::json::parse(
				read_file(value), nullptr, true, true));
		else if (arg == "--roteiro")
			script = value;
		else if (auto n = to_number(value); !n || (arg == "--pessoas" && *n > 1000)) {
			std::fprintf(stderr, "%s: use um número\n", arg.c_str());
			return 2;
		} else if (arg == "--pessoas")
			people = static_cast<int>(*n);
		else
			seed = n;
	}
	if (!script.empty())
		return chatsim::run_script(script, directory);

	Session::Hooks hooks;
	std::random_device random;

	hooks.seed = [&] { return seed ? static_cast<std::uint32_t>(*seed) : random(); };
	hooks.wall = [] {
		return static_cast<std::int64_t>(
			std::chrono::duration_cast<std::chrono::seconds>(
				std::chrono::system_clock::now().time_since_epoch())
				.count());
	};
	Session session(settings, directory, hooks);

	return live(session, people, fresh);
}

} // namespace

int main(int argc, char **argv)
{
	console_open();
	try {
		return run(argc, argv);
	} catch (const JournalError &e) {
		std::fprintf(stderr, "advent-chatsim: %s\n"
				     "O arquivo não foi alterado. --nova começa outra expedição.\n",
			     e.what());
		return 1;
	} catch (const std::exception &e) {
		std::fflush(stdout);
		std::fprintf(stderr, "advent-chatsim: %s\n", e.what());
		return 1;
	}
}
