// Um chat de mentira no terminal: serve para jogar, testar configurações e ensaiar uma
// transmissão sem a Twitch.
#include <chrono>
#include <cstdio>
#include <iterator>
#include <thread>

#include "../common/hud_options.hpp"
#include "../common/inbox.hpp"
#include "../common/start.hpp"
#include "chat.hpp"

namespace {

using namespace advent;

const char usage[] =
	"advent-chatsim [opções]\n"
	"\n"
	"Escreva como o streamer, ou por outra pessoa: \"ana: norte\", \"bia(moderador): !pausar\".\n"
	"Papéis: todos, inscrito, vip, moderador, streamer. Para sair: @sair\n"
	"\n"
	"  --pasta <pasta>      onde ficam as expedições (padrão: uma pasta sua)\n"
	"  --config <arquivo>   configuração em JSON (padrão: configuracao.json na pasta)\n"
	"  --pessoas <n>        gente simulada votando\n"
	"  --nova               começa outra expedição em vez de retomar a última\n"
	"  --campanha <nome>    outra campanha, criada se não existir (padrão: a última)\n"
	"  --semente <n>        repete a sorte\n"
	"  --roteiro <arquivo>  executa um roteiro, sem esperar o tempo passar\n"
	"  --config-padrao      mostra a configuração padrão\n"
	"  --conquistas-padrao  mostra as conquistas que vêm com o programa\n"
	"\n" ADVENT_HUD_USAGE;

Millis now()
{
	using namespace std::chrono;

	return duration_cast<milliseconds>(steady_clock::now().time_since_epoch()).count();
}

void show(Session &session, HudOptions &hud)
{
	auto said = session.take_output();

	for (const auto &out : said)
		chatsim::print(out);
	std::fflush(stdout);
	hud.update(session, said);
}

int live(Session &session, int people, const std::string &campaign, bool fresh, Inbox &inbox,
	 HudOptions &hud)
{
	chatsim::Chat chat;
	std::optional<chatsim::Crowd> crowd;
	Millis begin = now();

	if (people > 0)
		crowd.emplace(people, static_cast<std::uint32_t>(begin));
	session.start(0, fresh, campaign);
	show(session, hud);

	std::thread reader([&] { inbox.listen(); });

	for (;;) {
		std::optional<Millis> until = session.deadline();

		if (crowd && (!until || crowd->next() < *until))
			until = crowd->next();
		if (until)
			*until = std::max<Millis>(0, *until - (now() - begin));

		auto line = inbox.next(until);
		Millis at = now() - begin;

		if (line == "@sair" || (!line && inbox.ended()))
			break;
		if (line) {
			auto m = chat.read(*line);

			session.message(at, m ? *m : chat.from("streamer", *line));
		} else {
			session.tick(at);
		}
		if (crowd && crowd->next() <= at) {
			Message m = crowd->speak(chat, session.view());

			std::printf("%s: %s\n", m.name.c_str(), m.text.c_str());
			session.message(at, m);
		}
		show(session, hud);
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
	std::string script, campaign;
	std::filesystem::path directory, chosen;
	std::optional<unsigned long> seed;
	int people = 0;
	bool fresh = false;
	HudOptions hud;
	Inbox inbox;

	for (int i = 1; i < argc; ++i) {
		std::string arg = argv[i];

		if (hud.read(argc, argv, i))
			continue;

		const char *value = i + 1 < argc ? argv[i + 1] : nullptr;

		if (arg == "--config-padrao") {
			std::printf("%s\n", Settings().to_json().dump(2).c_str());
			return 0;
		}
		if (arg == "--conquistas-padrao") {
			std::printf("%s", Rules::standard().c_str());
			return 0;
		}
		if (arg == "--nova") {
			fresh = true;
			continue;
		}
		if (arg != "--pasta" && arg != "--config" && arg != "--pessoas" &&
		    arg != "--semente" && arg != "--roteiro" && arg != "--campanha") {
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
			chosen = value;
		else if (arg == "--roteiro")
			script = value;
		else if (arg == "--campanha")
			campaign = value;
		else if (auto n = to_number(value); !n || (arg == "--pessoas" && *n > 1000)) {
			std::fprintf(stderr, "%s: use um número\n", arg.c_str());
			return 2;
		} else if (arg == "--pessoas")
			people = static_cast<int>(*n);
		else
			seed = n;
	}
	if (!script.empty())
		return chatsim::run_script(script, directory.empty() ? "expedicoes" : directory);
	directory = find_directory(directory);

	const Settings settings = find_settings(chosen, directory);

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

	hud.open(directory, [&inbox](std::string line) { inbox.push(std::move(line)); });
	return live(session, people, campaign, fresh, inbox, hud);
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
