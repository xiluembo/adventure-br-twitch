// Uma pessoa jogando no terminal ou no painel, com o HUD. Também reproduz uma expedição
// gravada, no ritmo que se quiser.
#include <cstdio>
#include <random>
#include <thread>

#include "../common/hud_options.hpp"
#include "../common/inbox.hpp"

namespace {

using namespace advent;

const char usage[] =
	"advent-hud [opções]\n"
	"\n"
	"Jogue aqui ou no painel. Para sair: @sair\n"
	"\n"
	"  --pasta <pasta>        onde ficam as expedições (padrão: expedicoes)\n"
	"  --nova                 começa outra expedição em vez de retomar a última\n"
	"  --reproduzir <arquivo> mostra uma expedição gravada, sem mexer nela. Enter avança\n"
	"  --ritmo <segundos>     entre uma ação e outra, ao reproduzir (padrão: 5)\n"
	"  --porta <n>            porta das páginas (padrão: 9134)\n"
	"  --imagens <pasta>      suas imagens, em locais/ e objetos/\n"
	"  --web <pasta>          outra cópia das páginas\n";

long long now()
{
	using namespace std::chrono;

	return duration_cast<milliseconds>(steady_clock::now().time_since_epoch()).count();
}

int play(const std::filesystem::path &directory, bool fresh, HudOptions &hud, Inbox &inbox)
{
	Settings settings;
	Session::Hooks hooks;
	std::random_device random;
	const long long begin = now();
	Message m;

	settings.mode = Mode::streamer;
	settings.restart = Restart::streamer;
	settings.word_list = true;
	hooks.seed = [&] { return static_cast<std::uint32_t>(random()); };
	hooks.wall = [] {
		return static_cast<std::int64_t>(
			std::chrono::duration_cast<std::chrono::seconds>(
				std::chrono::system_clock::now().time_since_epoch())
				.count());
	};
	hud.watch(hooks);

	Session session(settings, directory, hooks);
	auto show = [&] {
		auto said = session.take_output();

		for (const auto &out : said)
			std::printf(out.kind == Output::Kind::game ? "\n%s\n\n" : "** %s\n",
				    out.text.c_str());
		std::fflush(stdout);
		hud.update(session, said);
	};

	m.user = m.login = "jogador";
	m.name = "Jogador";
	m.role = Role::streamer;
	session.start(0, fresh);
	show();
	std::thread([&] { inbox.listen(); }).detach();
	for (int i = 1;; ++i) {
		auto until = session.deadline();

		if (until)
			*until = std::max(0LL, static_cast<long long>(*until) - (now() - begin));

		auto line = inbox.next(until);

		if (line == "@sair" || (!line && inbox.ended()))
			break;
		if (line) {
			m.id = std::to_string(i);
			m.text = *line;
			session.message(now() - begin, m);
		} else {
			session.tick(now() - begin);
		}
		show();
	}
	session.close();
	return 0;
}

struct Saved {
	Step::Kind kind;
	std::string label;
	Reply reply;
	adv_game game;
	std::size_t back;
};

int replay(const std::filesystem::path &file, long long pace, HudOptions &hud, Inbox &inbox)
{
	std::vector<Saved> steps;
	std::random_device random;
	auto copy = std::filesystem::temp_directory_path() /
		    ("advent-hud-" + std::to_string(random()) + ".jsonl");
	Expedition::Options options;
	Expedition::Recovery info;
	int number = 0;
	bool over = false;

	// Retomar pode cortar uma linha partida: que seja na cópia
	replace_file(copy, read_file(file));
	options.watch = [&](const Step &s) {
		steps.push_back({ s.kind, s.label, s.reply, s.game, s.back });
	};
	try {
		auto expedition = Expedition::recover(copy, options, info);

		if (expedition) {
			number = expedition->number();
			over = expedition->game().pending == ADV_OVER;
		}
	} catch (...) {
		std::filesystem::remove(copy);
		throw;
	}
	std::filesystem::remove(copy);
	if (steps.empty())
		throw JournalError("o registro está vazio");
	std::thread([&] { inbox.listen(); }).detach();
	for (std::size_t i = 0; i < steps.size(); ++i) {
		const Saved &s = steps[i];

		hud.get()->step({ s.kind, s.label, s.reply, s.game, s.back });
		hud.get()->show(number, over && i + 1 == steps.size());
		if (s.kind == Step::Kind::undone)
			std::printf("** Voltou %zu.\n", s.back);
		else if (!s.label.empty())
			std::printf("> %s\n", s.label.c_str());
		std::printf("\n%s\n", s.reply.text.c_str());
		std::fflush(stdout);
		if (inbox.next(pace) == "@sair")
			return 0;
	}
	std::printf("** Fim da gravação. @sair fecha.\n");
	std::fflush(stdout);
	for (;;) {
		auto line = inbox.next(std::nullopt);

		if (!line || line == "@sair")
			return 0;
	}
}

int run(int argc, char **argv)
{
	std::filesystem::path directory = "expedicoes", recorded;
	static HudOptions hud; // o teclado pode ficar lendo depois do fim
	static Inbox inbox;
	long long pace = 5000;
	bool fresh = false;

	hud.wanted = true;
	for (int i = 1; i < argc; ++i) {
		std::string arg = argv[i];

		if (hud.read(argc, argv, i))
			continue;
		if (arg == "--nova") {
			fresh = true;
			continue;
		}
		if (arg != "--pasta" && arg != "--reproduzir" && arg != "--ritmo") {
			std::fputs(usage, arg == "--help" || arg == "-h" ? stdout : stderr);
			return arg == "--help" || arg == "-h" ? 0 : 2;
		}
		if (++i == argc) {
			std::fprintf(stderr, "%s: falta o valor\n", arg.c_str());
			return 2;
		}
		if (arg == "--pasta") {
			directory = argv[i];
		} else if (arg == "--reproduzir") {
			recorded = argv[i];
		} else {
			char *end;
			double seconds = std::strtod(argv[i], &end);

			if (*end || end == argv[i] || !(seconds >= 0 && seconds <= 3600)) {
				std::fprintf(stderr, "--ritmo: use um número de segundos\n");
				return 2;
			}
			pace = static_cast<long long>(seconds * 1000);
		}
	}
	hud.open(directory, [](std::string line) { inbox.push(std::move(line)); });
	return recorded.empty() ? play(directory, fresh, hud, inbox)
				: replay(recorded, pace, hud, inbox);
}

} // namespace

int main(int argc, char **argv)
{
	int result = 1;

	console_open();
	try {
		result = run(argc, argv);
	} catch (const JournalError &e) {
		std::fprintf(stderr, "advent-hud: %s\n"
				     "O arquivo não foi alterado. --nova começa outra expedição.\n",
			     e.what());
	} catch (const std::exception &e) {
		std::fprintf(stderr, "advent-hud: %s\n", e.what());
	}
	std::fflush(stdout);
	console_close();
	std::_Exit(result); // a leitura do teclado pode estar no meio
}
