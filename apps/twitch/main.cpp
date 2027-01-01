// O chat da Twitch jogando. O terminal mostra o que acontece, e aceita comandos do streamer.
#include <chrono>
#include <csignal>
#include <cstdio>
#include <cstring>
#include <memory>
#include <random>

#include "advent/host/file.hpp"
#include "advent/twitch/bot.hpp"
#include "advent/twitch/check.hpp"

#include "../common/hud_options.hpp"
#include "../common/start.hpp"

extern "C" {
#include "console.h"
}

namespace {

using namespace advent;

const char usage[] =
	"advent-twitch [opções]\n"
	"\n"
	"O que você escrever aqui vale como escrito pelo streamer no chat. Para fechar: @sair\n"
	"\n"
	"  --canal <nome>         canal em que o jogo acontece (padrão: o da conta que entrar)\n"
	"  --pasta <pasta>        onde ficam as expedições (padrão: uma pasta sua)\n"
	"  --config <arquivo>     configuração em JSON (padrão: configuracao.json na pasta)\n"
	"  --nova                 começa outra expedição em vez de retomar a última\n"
	"  --campanha <nome>      outra campanha, criada se não existir (padrão: a última)\n"
	"  --verificar            testa a conexão com a Twitch e o que mais for preciso, e sai\n"
	"  --esquecer-login       revoga e apaga o login gravado, e sai\n"
	"  --credenciais <arquivo> onde guardar o login\n"
	"  --cliente <id>         outro aplicativo da Twitch, do tipo Público\n"
	"  --servidor <endereço>  um servidor de testes neste computador\n"
	"\n" ADVENT_HUD_USAGE;

volatile std::sig_atomic_t interrupted;

extern "C" void interrupt(int) { interrupted = 1; }

// Só http://127.0.0.1:porta: as chaves não podem ir para outro lugar por engano
bool use_server(const std::string &url, twitch::Endpoints &endpoints)
{
	const std::string start = "http://127.0.0.1:";

	if (url.rfind(start, 0) != 0 || url.size() == start.size() || url.size() > start.size() + 5 ||
	    url.find_first_not_of("0123456789", start.size()) != std::string::npos)
		return false;
	endpoints = { url, url, "ws" + url.substr(4) + "/ws", true };
	return true;
}

// Cada coisa de que o jogo precisa, com o que fazer se ela falhar
int verify(const twitch::Config &config, const std::filesystem::path &directory, HudOptions &hud)
{
	bool all = true;
	auto tell = [&all](const twitch::Check &c) {
		std::printf("%s  %s%s%s\n", c.ok ? "ok    " : "FALHOU", c.what.c_str(), c.detail.empty() ? "" : ": ",
			    c.detail.c_str());
		std::fflush(stdout);
		all &= c.ok;
	};

	std::printf("Adventure BR %s\n\n", ADVENT_VERSION);
	try {
		const auto file = directory / "verificar.tmp";

		std::filesystem::create_directories(directory);
		replace_file(file, "teste\n");
		std::filesystem::remove(file);
		tell({ true, "Gravar na pasta das expedições", "" });
	} catch (const std::exception &e) {
		tell({ false, "Gravar na pasta das expedições", e.what() });
	}
	if (const auto problem = hud.problem(directory))
		tell({ problem->empty(), "Páginas para o OBS", *problem });
	twitch::check_connection(config, tell);
	std::printf("\n%s\n", all ? "Tudo certo." : "Veja o que falhou. O guia do streamer explica cada caso.");
	return all ? 0 : 1;
}

int run(int argc, char **argv)
{
	std::filesystem::path directory, chosen;
	twitch::Config config;
	bool fresh = false, forget = false, check = false;
	HudOptions hud;

	for (int i = 1; i < argc; ++i) {
		std::string arg = argv[i];
		const char *value = i + 1 < argc ? argv[i + 1] : nullptr;

		if (hud.read(argc, argv, i))
			continue;

		if (arg == "--nova" || arg == "--esquecer-login" || arg == "--verificar") {
			(arg == "--nova" ? fresh : arg == "--verificar" ? check : forget) = true;
			continue;
		}
		if (arg != "--canal" && arg != "--pasta" && arg != "--config" && arg != "--campanha" &&
		    arg != "--credenciais" && arg != "--cliente" && arg != "--servidor") {
			std::fputs(usage, arg == "--help" || arg == "-h" ? stdout : stderr);
			return arg == "--help" || arg == "-h" ? 0 : 2;
		}
		if (!value) {
			std::fprintf(stderr, "%s: falta o valor\n", arg.c_str());
			return 2;
		}
		++i;
		if (arg == "--canal") {
			config.channel = *value == '#' || *value == '@' ? value + 1 : value;
			for (char &c : config.channel)
				if (c >= 'A' && c <= 'Z')
					c = static_cast<char>(c - 'A' + 'a');
		} else if (arg == "--pasta") {
			directory = value;
		} else if (arg == "--campanha") {
			config.campaign = value;
		} else if (arg == "--config") {
			chosen = value;
		} else if (arg == "--credenciais") {
			config.credentials = value;
		} else if (arg == "--cliente") {
			config.client = value;
		} else if (!use_server(value, config.endpoints)) {
			std::fprintf(stderr, "--servidor: só http://127.0.0.1:porta\n");
			return 2;
		}
	}
	if (config.credentials.empty()) {
		if (config.endpoints.local) {
			std::fprintf(stderr, "--servidor precisa de --credenciais\n");
			return 2;
		}
		config.credentials = twitch::default_credentials();
	}
	if (forget) {
		twitch::Auth auth(config.endpoints, config.client, config.credentials);

		auth.forget();
		std::printf("%s\n", auth.error().empty() ? "Login apagado." : auth.error().c_str());
		return auth.error().empty() ? 0 : 1;
	}

	directory = find_directory(directory);

	const Settings settings = find_settings(chosen, directory);

	if (check)
		return verify(config, directory, hud);

	Session::Hooks hooks;
	std::random_device random;

	hooks.seed = [&] { return static_cast<std::uint32_t>(random()); };
	hooks.wall = [] {
		return static_cast<std::int64_t>(
			std::chrono::duration_cast<std::chrono::seconds>(
				std::chrono::system_clock::now().time_since_epoch())
				.count());
	};

	config.watch = [&hud](const Session &session, const std::vector<Output> &said, bool up) {
		hud.update(session, said, up);
	};

	auto bot = std::make_shared<twitch::Bot>(config, settings, directory, hooks,
						 [](const std::string &line) {
							 std::printf("%s\n", line.c_str());
							 std::fflush(stdout);
						 });

	hud.open(directory, [bot](std::string line) { bot->type(std::move(line)); });

	// Presa à leitura do teclado, não tem como ser acordada: termina com o programa
	std::thread([bot] {
		char line[1024];

		while (console_gets(line, sizeof(line))) {
			line[std::strcspn(line, "\r\n")] = '\0';
			if (!std::strcmp(line, "@sair")) {
				bot->stop();
				return;
			}
			if (*line)
				bot->type(line);
		}
	}).detach();
	std::signal(SIGINT, interrupt);
	std::signal(SIGTERM, interrupt);
	std::thread([bot] {
		while (!interrupted)
			std::this_thread::sleep_for(std::chrono::milliseconds(100));
		bot->stop();
	}).detach();

	return bot->run(fresh);
}

} // namespace

int main(int argc, char **argv)
{
	int result = 1;

	console_open();
	try {
		result = run(argc, argv);
	} catch (const JournalError &e) {
		std::fprintf(stderr, "advent-twitch: %s\n"
				     "O arquivo não foi alterado. --nova começa outra expedição.\n",
			     e.what());
	} catch (const std::exception &e) {
		std::fprintf(stderr, "advent-twitch: %s\n", e.what());
	}
	console_close();
	std::_Exit(result); // a leitura do teclado pode estar no meio, e exit() esperaria por ela
}
