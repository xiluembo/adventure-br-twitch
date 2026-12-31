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
	"@situacao e @mapa contam em texto o que as páginas mostram.\n"
	"\n"
	"  --pasta <pasta>        onde ficam as expedições (padrão: expedicoes)\n"
	"  --nova                 começa outra expedição em vez de retomar a última\n"
	"  --reproduzir <arquivo> mostra uma expedição gravada, sem mexer nela. Enter avança\n"
	"  --ritmo <segundos>     entre uma ação e outra, ao reproduzir (padrão: 5)\n"
	"  --porta <n>            porta das páginas (padrão: 9134)\n"
	"  --linear               no terminal, frases em uma linha só, para leitores de tela\n"
	"  --imagens <pasta>      suas imagens, em locais/, objetos/ e camadas/\n"
	"  --sons <pasta>         seus sons\n"
	"  --temas <pasta>        seus temas, em .css\n"
	"  --web <pasta>          outra cópia das páginas\n";

long long now()
{
	using namespace std::chrono;

	return duration_cast<milliseconds>(steady_clock::now().time_since_epoch()).count();
}

bool linear = false;

void print_game(const std::string &text)
{
	std::string shown = text;

	if (linear)
		adv_unwrap(shown.data());
	std::printf("\n%s\n\n", shown.c_str());
}

std::string names(const nlohmann::json &things, const char *none)
{
	std::string list;

	for (const auto &t : things)
		list += (list.empty() ? "" : ", ") + t["nome"].get<std::string>();
	return list.empty() ? none : list;
}

void print_state(const History &history)
{
	const auto s = history.now().state();
	const std::string lamp = s["lampada"];

	std::printf("Lugar: %s.\n", s["lugar"].is_null() ? "não se sabe"
						    : s["lugar"]["nome"].get<std::string>().c_str());
	std::printf("Aqui: %s.\n", names(s["objetos"], "nada de especial").c_str());
	std::printf("Nas mãos: %s.\n", names(s["inventario"], "nada").c_str());
	if (lamp != "ausente")
		std::printf("Lâmpada: %s.\n", lamp.c_str());
	if (s["anoes"] > 0)
		std::printf("Anões por perto: %d.\n", s["anoes"].get<int>());
	if (s["fechando"])
		std::printf("A caverna está fechando.\n");
}

// O lugar de agora com tudo o que se sabe, e depois a lista dos outros
void print_map(const History &history)
{
	const auto map = history.map();

	auto name = [&](const nlohmann::json &id) {
		for (const auto &l : map["lugares"])
			if (l["n"] == id)
				return "nº " + std::to_string(id.get<int>()) + ", " +
				       (l["apelido"] == "" ? l["nome"] : l["apelido"]).get<std::string>();
		return std::string("fora do mapa");
	};

	std::printf("Aqui: %s.\n", name(map["atual"]).c_str());
	for (const auto &c : map["caminhos"]) {
		std::string words;

		if (c["de"] != map["atual"])
			continue;
		for (const auto &w : c["palavras"])
			words += (words.empty() ? "" : ", ") + w.get<std::string>();
		std::printf("  %s: %s.\n", words.c_str(), name(c["para"]).c_str());
	}
	for (const auto &l : map["lugares"])
		if (l["n"] == map["atual"])
			for (const auto &n : l["notas"])
				std::printf("  Nota %d: %s\n", n["n"].get<int>(),
					    n["texto"].get<std::string>().c_str());
	std::printf("Lugares no mapa: %zu.\n", map["lugares"].size());
	for (const auto &l : map["lugares"])
		if (l["n"] != map["atual"])
			std::printf("  %s%s.\n", name(l["n"]).c_str(),
				    l["talvez"].get<bool>() ? ", talvez já visto" : "");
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

	Session session(settings, directory, hooks);
	auto show = [&] {
		auto said = session.take_output();

		for (const auto &out : said)
			if (out.kind == Output::Kind::game)
				print_game(out.text);
			else
				std::printf("%s%s\n", linear ? "Aviso: " : "** ",
					    linear && out.text.starts_with("▸ ") ? out.text.c_str() + 4
										 : out.text.c_str());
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
		if (line == "@situacao" || line == "@situação" || line == "@mapa") {
			if (line == "@mapa")
				print_map(session.history());
			else
				print_state(session.history());
			std::fflush(stdout);
			continue;
		}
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
	nlohmann::json line;
};

int replay(const std::filesystem::path &file, long long pace, HudOptions &hud, Inbox &inbox)
{
	std::vector<Saved> steps;
	std::random_device random;
	auto copy = std::filesystem::temp_directory_path() /
		    ("advent-hud-" + std::to_string(random()) + ".jsonl");
	Expedition::Options options;
	Expedition::Recovery info;
	History history;
	int number = 0;
	bool over = false;

	// Retomar pode cortar uma linha partida: que seja na cópia
	replace_file(copy, read_file(file));
	options.watch = [&](const Step &s) {
		steps.push_back({ s.kind, s.label, s.reply, s.game, s.back,
				  s.line ? *s.line : nlohmann::json() });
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

		history.step({ s.kind, s.label, s.reply, s.game, s.back, &s.line });
		hud.get()->show(history, number, over && i + 1 == steps.size());
		if (s.kind == Step::Kind::noted)
			continue;
		if (s.kind == Step::Kind::undone)
			std::printf("** Voltou %zu.\n", s.back);
		else if (!s.label.empty())
			std::printf("> %s\n", s.label.c_str());
		print_game(s.reply.text);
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
		if (arg == "--linear") {
			linear = true;
			continue;
		}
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
