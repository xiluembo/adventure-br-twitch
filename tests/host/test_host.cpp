// A sessão sem chat nem relógio de verdade. Uso: test_host <teste>
#include <algorithm>
#include <cstdio>
#include <cstring>
#include <fstream>
#include <random>
#include <set>
#include <sstream>

#ifndef _WIN32
#include <csignal>
#include <sys/resource.h>
#include <sys/wait.h>
#include <unistd.h>
#endif

#include "advent/host/session.hpp"
#include "advent/text_pt_BR.h"
#include "advent/world.h"

using namespace advent;
using nlohmann::json;
namespace fs = std::filesystem;

namespace {

int failures;

#define CHECK(cond)                                                                       \
	do {                                                                              \
		if (!(cond)) {                                                            \
			std::printf("%s:%d: falhou: %s\n", __FILE__, __LINE__, #cond);    \
			++failures;                                                       \
		}                                                                         \
	} while (0)

template <class F> bool throws(F f)
{
	try {
		f();
	} catch (const std::exception &) {
		return true;
	}
	return false;
}

// Uma pasta vazia por teste, dentro da pasta de build
fs::path clean_directory(const std::string &name)
{
	fs::path p = fs::path("pasta-de-teste") / name;

	fs::remove_all(p);
	fs::create_directories(p);
	return p;
}

void write_file(const fs::path &path, const std::string &data)
{
	std::ofstream(path, std::ios::binary | std::ios::trunc) << data;
}

// No Windows, fs::file_size() pode atrasar em um arquivo ainda aberto por outra parte
std::uint64_t size_of(const fs::path &path)
{
	std::ifstream in(path, std::ios::binary | std::ios::ate);

	return static_cast<std::uint64_t>(in.tellg());
}

adv_out silent()
{
	return { [](void *, const adv_speech *) {}, nullptr, nullptr };
}

// ---- intenções ----------------------------------------------------------------

void run_understand()
{
	const auto fixes = ADV_RULES_FIXED;
	auto key = [&](const char *s) {
		auto i = understand(s, ADV_WAIT_COMMAND, fixes);
		return i ? i->key : std::string();
	};

	const std::vector<std::vector<const char *>> same = {
		{ "n", "norte", "Norte!", "ir para o norte", "vá norte" },
		{ "pegar lâmpada", "pegue a lanterna", "PEGA LAMPADA", "lâmpada pegar" },
		{ "?", "ajuda", "socorro" },
		{ "olhar", "examinar", "olha" },
		{ "sair", "saia", "fora" },
		{ "jogar machado", "jogue o machado no anão!" },
		{ "passar óleo", "passar óleo na porta" },
	};
	for (const auto &group : same)
		for (const char *s : group)
			if (key(s).empty() || key(s) != key(group[0])) {
				std::printf("deviam ser iguais: %s, %s\n", group[0], s);
				++failures;
			}

	const std::vector<const char *> different = {
		"norte", "sul", "correnteza", "nascente", "pegar lâmpada", "pegar", "lâmpada",
		"dizer xazzu", "xazzu", "dizer norte", "fi", "fa", "fo", "fu", "ajuda",
		"ajuda ajuda", "sair", "desistir", "subir", "escalar",
	};
	for (std::size_t i = 0; i < different.size(); ++i)
		for (std::size_t j = 0; j < i; ++j)
			if (key(different[i]) == key(different[j])) {
				std::printf("deviam ser diferentes: %s, %s\n", different[i], different[j]);
				++failures;
			}

	for (const char *s : { "", "   ", "kkkkk", "olha isso", "norte sul", "norte agora gente",
			       "vai pro norte logo", "não", "a", "de", "pegar pegar", "dizer oi",
			       "dizer palavrão", "xyz norte", "eu pegar lâmpada", "não pegar lâmpada", "jogar machado no anão feio", "dizer dar comida agora",
			       "lâmpada chaves", "take lamp", "north", "😀", "\xff\xfe" })
		if (understand(s, ADV_WAIT_COMMAND, fixes)) {
			std::printf("não devia entender: %s\n", s);
			++failures;
		}

	for (const char *s : { "sim", "S", "sim!" })
		CHECK(understand(s, ADV_WAIT_YESNO, fixes) &&
		      understand(s, ADV_WAIT_YESNO, fixes)->line == "y");
	for (const char *s : { "não", "nao", "N" })
		CHECK(understand(s, ADV_WAIT_YESNO, fixes) &&
		      understand(s, ADV_WAIT_YESNO, fixes)->line == "n");
	for (const char *s : { "norte", "sim não", "não sei", "talvez", "", "simples" })
		CHECK(!understand(s, ADV_WAIT_YESNO, fixes));

	// O que vai para o registro é entendido do mesmo jeito
	const adv_lexicon &lex = adv_lexicon_pt_BR;
	int understood = 0;

	for (int i = 0; i < lex.count; ++i) {
		for (const char *before : { "", "pegar ", "dizer " }) {
			auto a = understand(std::string(before) + lex.form[i].show,
					    ADV_WAIT_COMMAND, fixes);

			if (!a)
				continue;
			++understood;
			for (const auto &again : { a->said, a->label }) {
				auto b = understand(again, ADV_WAIT_COMMAND, fixes);

				if (!b || b->key != a->key || b->label != a->label) {
					std::printf("%s%s: \"%s\" não dá na mesma\n", before,
						    lex.form[i].show, again.c_str());
					++failures;
				}
			}
		}
	}
	CHECK(understood > 1000);

	auto word = Forbidden::word("xazzu", fixes);

	CHECK(word && word->matches(*understand("dizer xazzu", ADV_WAIT_COMMAND, fixes), fixes));
	CHECK(word && !word->matches(*understand("norte", ADV_WAIT_COMMAND, fixes), fixes));
	word = Forbidden::word("matar", fixes);
	CHECK(word && word->matches(*understand("atacar anão", ADV_WAIT_COMMAND, fixes), fixes));
	CHECK(!Forbidden::word("pegar lâmpada", fixes));
	CHECK(!Forbidden::word("bobagem", fixes));
}

// Votos somados precisam ter o mesmo efeito, dito de qualquer jeito, em qualquer situação
void run_same_effect()
{
	std::mt19937 random(7);
	std::map<std::string, std::vector<std::string>> groups;
	std::vector<std::string> words, all;
	int compared = 0;

	for (int i = 0; i < adv_vocab_size; ++i)
		if (!std::strchr(adv_vocab[i].text, ' '))
			words.push_back(adv_vocab[i].text);
	all = words;
	for (const auto &a : words)
		for (const auto &b : words)
			if (random() % 4 == 0)
				all.push_back(a + " " + b);
	for (const auto &line : all) {
		adv_command c;

		adv_parse(line.c_str(), ADV_RULES_FIXED, &c);
		if (c.kind != ADV_PARSE_COMMAND && c.kind != ADV_PARSE_NOTICE)
			continue;

		// a mesma chave que understand() daria: reaproveita pela forma principal
		std::string pt;

		for (const char *w : { c.word1, c.word2 }) {
			const adv_form *f = *w ? adv_lexicon_main(&adv_lexicon_pt_BR, w) : nullptr;

			if (f)
				pt += (pt.empty() ? "" : " ") + std::string(f->show);
		}
		auto intent = understand(pt, ADV_WAIT_COMMAND, ADV_RULES_FIXED);

		if (intent && intent->line == line)
			groups[intent->key].push_back(line);
	}

	for (unsigned seed = 1; seed <= 25; ++seed) {
		adv_game g{};
		adv_out out = silent();

		adv_init(&g);
		adv_setup(&g, ADV_RULES_FIXED, seed);
		adv_start(&g, &out, 0);
		adv_submit(&g, &out, "n");
		for (int i = 0; i < 40 * static_cast<int>(seed); ++i) {
			adv_game before = g;

			adv_submit(&g, &out,
				   g.pending == ADV_WAIT_YESNO ? "y" : all[random() % all.size()].c_str());
			if (g.pending == ADV_OVER)
				g = before;
		}
		if (g.pending != ADV_WAIT_COMMAND)
			continue;
		for (const auto &[key, lines] : groups) {
			std::uint64_t expected = 0;

			for (std::size_t i = 0; i < lines.size() && i < 6; ++i) {
				adv_game copy = g;

				adv_submit(&copy, &out, lines[i].c_str());
				if (copy.pending == ADV_WAIT_YESNO)
					adv_submit(&copy, &out, "y");
				// Só o eco usa as palavras, e em um pedido comum já foram apagadas
				if (copy.pending != ADV_WAIT_COMMAND)
					copy.word1[0] = copy.word2[0] = '\0';
				if (!i)
					expected = adv_state_hash(&copy);
				else if (adv_state_hash(&copy) != expected) {
					std::printf("%s: \"%s\" e \"%s\" têm efeitos diferentes\n",
						    key.c_str(), lines[0].c_str(), lines[i].c_str());
					++failures;
				}
				++compared;
			}
		}
	}
	std::printf("%zu grupos, %d comparações\n", groups.size(), compared);
	CHECK(groups.size() > 1000 && compared > 20000);
}

// ---- urna ---------------------------------------------------------------------

Intent option(const std::string &key)
{
	Intent i;

	i.key = i.label = i.line = i.said = key;
	return i;
}

// Contra uma contagem feita do jeito mais ingênuo: a lista de votos em ordem
void run_ballot()
{
	struct Vote {
		std::string user, message, key;
	};
	std::mt19937 random(3);

	for (int round = 0; round < 3000; ++round) {
		Ballot ballot;
		std::vector<Vote> votes;
		int count = 0;

		for (int step = 0; step < 25; ++step) {
			std::string user = "u" + std::to_string(random() % 6);
			std::string key(1, static_cast<char>('a' + random() % 3));
			std::string message = "m" + std::to_string(++count);
			auto mine = std::find_if(votes.begin(), votes.end(),
						 [&](const Vote &v) { return v.user == user; });

			switch (random() % 8) {
			case 0:
				CHECK(ballot.retract_user(user) == (mine != votes.end()));
				if (mine != votes.end())
					votes.erase(mine);
				break;
			case 1: {
				message = "m" + std::to_string(random() % static_cast<unsigned>(count));
				bool had = std::erase_if(votes, [&](const Vote &v) {
						   return v.message == message;
					   }) > 0;

				CHECK(ballot.retract_message(message) == had);
				break;
			}
			case 2: {
				if (random() % 3)
					break;
				bool had = std::erase_if(votes, [&](const Vote &v) {
						   return v.key == key;
					   }) > 0;

				CHECK(ballot.remove_option(key) == had);
				break;
			}
			default:
				ballot.cast(user, message, option(key));
				if (mine != votes.end() && mine->key == key) {
					mine->message = message;
				} else {
					if (mine != votes.end())
						votes.erase(mine);
					votes.push_back({ user, message, key });
				}
			}

			auto ranking = ballot.ranking();
			std::size_t total = 0;

			CHECK(ballot.total() == votes.size() && ballot.empty() == votes.empty());
			for (std::size_t i = 0; i < ranking.size(); ++i) {
				std::vector<std::string> voters;
				std::size_t last = 0;

				for (std::size_t j = 0; j < votes.size(); ++j) {
					if (votes[j].key != ranking[i].intent.key)
						continue;
					voters.push_back(votes[j].user);
					last = j;
				}
				CHECK(voters == ranking[i].voters);
				total += voters.size();
				if (!i)
					continue;

				std::size_t before = 0;

				for (std::size_t j = 0; j < votes.size(); ++j)
					if (votes[j].key == ranking[i - 1].intent.key)
						before = j;
				CHECK(ranking[i - 1].voters.size() > voters.size() ||
				      (ranking[i - 1].voters.size() == voters.size() && before < last));
			}
			CHECK(total == votes.size());
		}
	}
}

// ---- registro -----------------------------------------------------------------

Expedition::Options options(int checkpoint_every = 25)
{
	Expedition::Options o;

	o.seed = 77;
	o.checkpoint_every = checkpoint_every;
	o.sync = false;
	return o;
}

Reply say_to(Expedition &e, const std::string &text)
{
	auto i = understand(text, static_cast<adv_pending>(e.game().pending), e.game().fixes);

	CHECK(i.has_value());
	return i ? e.submit(i->line, i->said, { { "quem", json::array({ "id1" }) } }) : Reply{};
}

const std::vector<const char *> walk = {
	"não",	 "casa",  "pegue a lanterna", "pegar chaves", "xazzu", "ligar lâmpada",
	"leste", "desistir", "não", "oeste", "pegar vara", "inventário", "largar vara",
	"olhar", "oeste", "pegar pássaro", "pontos",
};

// Uma queda em qualquer byte do registro volta exatamente ao último ponto gravado
void run_crash()
{
	fs::path dir = clean_directory("queda"), path = dir / "a.jsonl", cut = dir / "b.jsonl";
	std::vector<std::pair<std::size_t, std::string>> marks; // tamanho do arquivo → estado
	std::string shown;

	{
		Expedition e = Expedition::begin(path, options(5));
		auto mark = [&] {
			marks.emplace_back(size_of(path),
					   hash_text(e.game()) + e.last().text +
						   std::to_string(e.entries()));
		};

		mark();
		for (std::size_t i = 0; i < walk.size(); ++i) {
			e.note("pessoa", { { "id", "x" }, { "nome", "Zé\n\"\\" } });
			say_to(e, walk[i]);
			mark();
			if (i % 6 == 5) {
				CHECK(e.undo(2, json::object()) == 2);
				mark();
			}
		}
	}

	std::string data = read_file(path);
	int torn = 0;

	for (std::size_t size = 0; size <= data.size(); ++size) {
		Expedition::Recovery info;
		const std::string *expected = nullptr;

		// só os bytes perto do fim de cada linha, e um de cada 13 dos outros
		if (size % 13 && size < data.size() && data[size] != '\n' &&
		    (!size || data[size - 1] != '\n'))
			continue;
		write_file(cut, data.substr(0, size));
		for (const auto &[at, state] : marks) {
			// o instantâneo vem depois da entrada e não muda o estado: basta que a
			// linha da entrada esteja inteira
			if (std::count(data.begin(), data.begin() + static_cast<std::ptrdiff_t>(at), '\n') -
				    (at > 0 && data.rfind("\"t\":\"instantaneo\"", at) != std::string::npos &&
				     data.rfind('\n', at - 2) < data.rfind("\"t\":\"instantaneo\"", at)) <=
			    std::count(data.begin(), data.begin() + static_cast<std::ptrdiff_t>(size), '\n'))
				expected = &state;
		}

		auto e = Expedition::recover(cut, options(5), info);

		CHECK(e.has_value() == (expected != nullptr));
		CHECK(info.diverged == 0);
		if (!e || !expected)
			continue;
		CHECK(hash_text(e->game()) + e->last().text + std::to_string(e->entries()) == *expected);
		CHECK(info.torn == (size > 0 && data[size - 1] != '\n'));
		torn += info.torn;

		// e dá para continuar, e voltar de novo
		std::string after;

		e->note("nada", json::object());
		if (e->game().pending == ADV_WAIT_COMMAND)
			say_to(*e, "olhar");
		after = hash_text(e->game());
		e.reset();
		e = Expedition::recover(cut, options(5), info);
		CHECK(e && hash_text(e->game()) == after && !info.torn);
	}
	CHECK(torn > 200);
}

void run_journal()
{
	fs::path dir = clean_directory("registro"), path = dir / "a.jsonl", copy = dir / "b.jsonl";
	Expedition::Recovery info;
	std::string final_state;

	{
		Expedition e = Expedition::begin(path, options(6));

		CHECK(throws([&] { Expedition::recover(path, options(), info); })); // em uso
		CHECK(throws([&] { Expedition::begin(path, options()); }));
		CHECK(e.undo(3, json::object()) == 0);
		for (const char *s : walk)
			say_to(e, s);
		CHECK(e.undoable() == walk.size());
		final_state = hash_text(e.game());

		// a resposta usa a palavra de quem pediu
		CHECK(say_to(e, "pegue a lanterna").text.find("lanterna") == std::string::npos);
		CHECK(e.undo(1, json::object()) == 1 && hash_text(e.game()) == final_state);
	}

	std::string data = read_file(path);
	std::vector<std::string> lines;
	auto join = [&](const std::vector<std::string> &v) {
		std::string s;

		for (const auto &l : v)
			s += l + "\n";
		write_file(copy, s);
	};

	for (std::size_t from = 0; from < data.size(); from = data.find('\n', from) + 1)
		lines.push_back(data.substr(from, data.find('\n', from) - from));

	// As regras mudaram: um passo dá outro resultado, e vale o instantâneo seguinte
	auto changed = lines;
	json entry = json::parse(changed[3]);

	entry["hash"] = "0000000000000000";
	changed[3] = entry.dump();
	join(changed);
	{
		auto e = Expedition::recover(copy, options(), info);

		CHECK(e && info.diverged == 4 && hash_text(e->game()) == final_state);
	}

	// Sem instantâneo depois, é um erro, e o arquivo fica como estava
	changed = lines;
	for (std::size_t i = lines.size(); i-- > 0;) {
		entry = json::parse(lines[i]);
		if (entry["t"] == "entrada") {
			entry["hash"] = "0000000000000000";
			changed[i] = entry.dump();
			break;
		}
	}
	join(changed);
	std::string before = read_file(copy);
	CHECK(throws([&] { Expedition::recover(copy, options(), info); }));
	CHECK(read_file(copy) == before);

	// Arquivos estragados: erro, nunca uma partida diferente
	for (const char *bad : { "lixo\n", "{}\n", "[]\n", "{\"t\":1}\n", "{\"t\":\"entrada\"}\n",
				 "{\"t\":\"inicio\"}\n", "{\"t\":\"inicio\",\"versao\":99}\n" }) {
		write_file(copy, bad);
		CHECK(throws([&] { Expedition::recover(copy, options(), info); }));
	}
	changed = lines;
	changed[5] = changed[5].substr(0, 20);
	join(changed);
	CHECK(throws([&] { Expedition::recover(copy, options(), info); }));
	write_file(copy, "");
	CHECK(!Expedition::recover(copy, options(), info));

	std::mt19937 random(5);
	int accepted = 0;

	for (int i = 0; i < 3000; ++i) {
		std::string s = data;

		s[random() % s.size()] = static_cast<char>(random() % 256);
		write_file(copy, s);
		try {
			auto e = Expedition::recover(copy, options(), info);

			accepted += e.has_value();
			if (e && info.diverged == 0 && !info.torn)
				CHECK(hash_text(e->game()) == final_state);
		} catch (const JournalError &) {
		}
	}
	std::printf("%d de 3000 registros mexidos aceitos\n", accepted);

	// Mais passos que o limite de volta
	{
		Expedition e = Expedition::begin(dir / "c.jsonl", options(1000));
		std::string kept;

		say_to(e, "não");
		for (int i = 0; i < 80; ++i) {
			if (i == 30)
				kept = hash_text(e.game());
			say_to(e, i % 2 ? "norte" : "sul");
		}
		CHECK(e.undo(500, json::object()) == Expedition::undo_limit);
		CHECK(hash_text(e.game()) == kept && e.entries() == 31);
	}
	auto e = Expedition::recover(dir / "c.jsonl", options(), info);
	CHECK(e && e->entries() == 31);
}

// Sem espaço em disco, a partida para onde estava
void run_disk_full()
{
#ifndef _WIN32
	fs::path dir = clean_directory("disco");
	Session::Hooks hooks;
	rlimit old{}, small{};
	std::string before;
	Message m{ "1", "s", "s", "s", "!forçar não", Role::streamer, {} };
	auto noticed = [](Session &s, const char *what) {
		auto out = s.take_output();

		return std::any_of(out.begin(), out.end(), [&](const Output &o) {
			return o.text.find(what) != std::string::npos;
		});
	};

	std::signal(SIGXFSZ, SIG_IGN);
	getrlimit(RLIMIT_FSIZE, &old);
	small = old;
	hooks.seed = [] { return 9u; };
	{
		Session s(Settings(), dir, hooks);

		s.start(0);
		s.message(0, m);
		before = hash_text(s.expedition().game());
		small.rlim_cur = size_of(dir / "expedicao-0001.jsonl") + 40;
		setrlimit(RLIMIT_FSIZE, &small);
		m.text = "!forçar casa";
		s.message(1000, m);
		CHECK(noticed(s, "Não consegui gravar"));
		CHECK(hash_text(s.expedition().game()) == before);
		CHECK(s.view().phase == View::Phase::paused);
		setrlimit(RLIMIT_FSIZE, &old);
		m.text = "!continuar";
		s.message(2000, m);
		m.text = "!forçar casa";
		s.message(3000, m);
		CHECK(noticed(s, "dentro da casa") || hash_text(s.expedition().game()) != before);
		before = hash_text(s.expedition().game());
	}
	Session s(Settings(), dir, hooks);

	s.start(0);
	CHECK(hash_text(s.expedition().game()) == before && s.expedition().entries() == 2);
#endif
}

// ---- sessão -------------------------------------------------------------------

// Um chat aleatório, com moderação, trocas de modo e tudo o que existe
struct Chaos {
	std::mt19937 random;
	int count = 0;

	explicit Chaos(unsigned seed) : random(seed) {}

	std::size_t below(std::size_t n) { return random() % n; }

	Message message()
	{
		static const std::vector<std::string> texts = {
			"norte", "sul", "leste", "oeste", "entrar", "sair", "casa", "b", "c",
			"pegar lâmpada", "pega a lanterna", "ligar lâmpada", "xazzu", "olhar",
			"pegar vara", "pegar", "lâmpada", "desistir", "salvar", "sim", "não", "s",
			"n", "ajuda", "ajuda ajuda", "dizer xazzu", "kkkk", "que isso", "\xc3",
			"dizer oi", "inventário", "matar anão", "jogar machado", "restaurar",
		};
		static const std::vector<std::string> orders = {
			"!ajuda", "!votos", "!onde", "!entrar", "!deixar", "!fila", "!pausar",
			"!continuar", "!continuar", "!continuar", "!vetar", "!vetar 1", "!vetar norte",
			"!apurar", "!salvar", "!bloquear p3", "!desbloquear p3", "!proibir norte",
			"!permitir norte", "!modo democracia", "!modo direto", "!modo rodízio",
			"!modo sorteio", "!modo streamer", "!modo x", "!tempo 5", "!tempo x",
			"!escolher 1", "!escolher 2", "!escolher", "!forçar norte", "!forçar sim",
			"!forçar", "!desfazer", "!desfazer 3", "!reiniciar", "!votar", "!confirmar",
			"!recusar", "!", "! ", "!nada", "!nome Sala do Eco", "!nome", "!nome @2 Casa",
			"!nota eco aqui", "!nota @3 outra", "!nota", "!marcar perigo", "!marcar x",
			"!desmarcar perigo", "!lembrar", "!lembrar casa", "!lembrar 2", "!apagar 1",
			"!apagar 2", "!apagar nome", "!desenhar", "!ligar", "!ligar norte 2",
			"!ligar @1 sul 3", "!cortar norte", "!unir 2", "!unir @5 4", "!separar",
			"!separar @4", "!mover @2 5 -5", "!mapa manual", "!mapa assistido",
			"!mapa automatico", "!auxilio valores", "!auxilio salas",
		};
		std::size_t who = below(8);
		Message m;

		m.id = "m" + std::to_string(++count);
		m.user = "id" + std::to_string(who);
		m.login = "p" + std::to_string(who);
		m.name = "P" + std::to_string(who) + (below(50) ? "" : "\n\x01\xff");
		m.role = who == 0 ? Role::streamer : who == 1 ? Role::moderator : Role::everyone;
		m.text = below(who < 2 ? 3 : 12) ? texts[below(texts.size())]
						  : orders[below(orders.size())];
		return m;
	}
};

Settings random_settings(Chaos &chaos)
{
	Settings s;

	s.mode = static_cast<Mode>(chaos.below(5));
	s.tie = static_cast<Tie>(chaos.below(5));
	s.restart = static_cast<Restart>(chaos.below(3));
	s.min_votes = 1 + static_cast<int>(chaos.below(3));
	s.word_list = chaos.below(2);
	s.checkpoint_every = 1 + static_cast<int>(chaos.below(30));
	s.round = 5000;
	return s;
}

Session::Hooks counting_hooks()
{
	Session::Hooks hooks;
	auto seed = std::make_shared<std::uint32_t>(100);

	hooks.seed = [seed] { return ++*seed; };
	hooks.sync = false;
	return hooks;
}

// Repete um registro só com o núcleo, sem nada do host
std::string core_hash(const fs::path &path)
{
	std::ifstream in(path, std::ios::binary);
	std::string line;
	adv_game g{};
	adv_out out = silent();
	std::vector<adv_game> past;

	while (std::getline(in, line)) {
		json j = json::parse(line);

		if (j["t"] == "inicio") {
			adv_init(&g);
			adv_setup(&g, j["correcoes"], j["semente"]);
			adv_start(&g, &out, 0);
		} else if (j["t"] == "entrada") {
			past.push_back(g);
			adv_submit(&g, &out, j["linha"].get<std::string>().c_str());
		} else if (j["t"] == "desfazer") {
			past.resize(past.size() - j["voltas"].get<std::size_t>() + 1);
			g = past.back();
			past.pop_back();
		}
	}
	return hash_text(g);
}

// O desenho não se contradiz: tudo aponta para lugares que existem, um em cada casa
void check_map(const json &map)
{
	std::set<int> ids;
	std::set<std::pair<int, int>> cells;

	for (const auto &l : map["lugares"]) {
		CHECK(ids.insert(l["n"].get<int>()).second);
		CHECK(cells.insert({ l["x"].get<int>(), l["y"].get<int>() }).second);
	}
	for (const auto &c : map["caminhos"])
		CHECK(ids.count(c["de"]) && ids.count(c["para"]) && !c["palavras"].empty());
	CHECK(map["atual"] == 0 || ids.count(map["atual"]));
}

// Votos, conversa, "!" e tempo nunca mudam a partida: só o que está no registro muda
void run_isolation(unsigned first, unsigned last)
{
	long entries = 0, crashes = 0, restarts = 0;

	for (unsigned seed = first; seed < last; ++seed) {
		Chaos chaos(seed);
		fs::path dir = clean_directory("isolamento-" + std::to_string(first));
		Settings settings = random_settings(chaos);
		Session::Hooks hooks = counting_hooks();
		auto session = std::make_unique<Session>(settings, dir, hooks);
		Millis now = 0;
		auto file = [&] {
			char name[40];

			std::snprintf(name, sizeof(name), "expedicao-%04d.jsonl",
				      session->expedition().number());
			return dir / name;
		};

		session->start(now);
		for (int step = 0; step < 400; ++step) {
			std::string hash = hash_text(session->expedition().game());
			const json map = session->history().map(), scene = session->history().now().state();
			auto size = size_of(file());
			int number = session->expedition().number();

			now += static_cast<Millis>(chaos.below(4000));
			switch (chaos.below(40)) {
			case 0: // queda
				session = std::make_unique<Session>(settings, dir, hooks);
				session->start(now);
				CHECK(session->expedition().number() == number);
				if (session->expedition().game().pending != ADV_WAIT_MORE &&
				    size_of(file()) == size) {
					CHECK(hash_text(session->expedition().game()) == hash);
					CHECK(session->history().map() == map);
					CHECK(session->history().now().state() == scene);
				}
				++crashes;
				continue;
			case 1:
				session->message_deleted(now, "m" + std::to_string(chaos.count));
				break;
			case 2:
				session->user_removed(now, "id" + std::to_string(chaos.below(8)));
				break;
			case 3:
				session->tick(now += 30'000);
				break;
			default:
				session->message(now, chaos.message());
			}
			restarts += session->expedition().number() != number;
			if (session->expedition().number() == number && size_of(file()) == size)
				CHECK(hash_text(session->expedition().game()) == hash);
			CHECK(session->expedition().game().pending != ADV_WAIT_MORE);
			check_map(session->history().map());
			CHECK(!session->deadline() || *session->deadline() > now);
			View view = session->view();
			bool over = session->expedition().game().pending == ADV_OVER;

			// O que se mostra combina com o que a sessão espera
			CHECK(view.phase != View::Phase::over || over);
			CHECK(view.phase != View::Phase::tie || view.options.size() > 1);
			CHECK(!over || view.options.empty() ||
			      view.phase == View::Phase::restart_vote || view.phase == View::Phase::paused);
			CHECK((view.mode == Mode::rotation) || view.queue.empty());
			for (const auto &out : session->take_output())
				for (const auto &e : out.events)
					CHECK(e.visible);
		}
		entries += session->expedition().entries();

		std::string hash = hash_text(session->expedition().game());

		CHECK(core_hash(file()) == hash);
	}
	std::printf("%ld ações na última expedição, %ld quedas, %ld reinícios\n", entries, crashes,
		    restarts);
	CHECK(entries > 0 && crashes > 0 && restarts > 0);
}

// O resultado depende das mensagens e da hora delas, não de quantas vezes tick() é chamado
void run_clock()
{
	for (unsigned seed = 0; seed < 60; ++seed) {
		std::string results[2];

		for (int often = 0; often < 2; ++often) {
			Chaos chaos(seed);
			fs::path dir = clean_directory("relogio");
			Session s(random_settings(chaos), dir, counting_hooks());
			Millis now = 0;

			s.start(now);
			for (int step = 0; step < 200; ++step) {
				Millis next = now + static_cast<Millis>(chaos.below(9000));

				while (often && now + 137 < next)
					s.tick(now += 137);
				now = next;
				s.message(now, chaos.message());
			}
			for (const auto &out : s.take_output())
				results[often] += out.text + "\n";
			for (const auto &entry : fs::directory_iterator(dir))
				if (entry.path().extension() == ".jsonl")
					results[often] += std::to_string(size_of(entry.path()));
		}
		CHECK(results[0] == results[1]);
	}
}

// O processo é morto a qualquer momento. Nada que o chat já viu pode se perder.
void run_killed()
{
#ifndef _WIN32
	std::mt19937 random(11);
	long shown_total = 0;

	for (unsigned round = 0; round < 40; ++round) {
		fs::path dir = clean_directory("morte");
		int pipes[2];

		CHECK(pipe(pipes) == 0);
		std::fflush(stdout);

		pid_t child = fork();

		if (child == 0) {
			Chaos chaos(round);
			Session::Hooks hooks = counting_hooks();
			Settings settings;

			settings.mode = Mode::direct;
			settings.direct_interval = 0;
			settings.checkpoint_every = 3;
			hooks.sync = true;
			Session s(settings, dir, hooks);

			s.start(0);
			for (Millis now = 0;; now += 2000) {
				Message m = chaos.message();

				if (m.text[0] == '!') // a mesma expedição do começo ao fim
					continue;
				s.message(now, m);

				std::string line = hash_text(s.expedition().game()) + "\n";

				if (write(pipes[1], line.data(), line.size()) < 0)
					_exit(1);
			}
		}
		close(pipes[1]);
		usleep(5000 + random() % 60000);
		kill(child, SIGKILL);
		waitpid(child, nullptr, 0);

		std::string shown;
		char part[4096];
		ssize_t n;

		while ((n = read(pipes[0], part, sizeof(part))) > 0)
			shown.append(part, static_cast<std::size_t>(n));
		close(pipes[0]);
		if (shown.empty() || !fs::exists(dir / "expedicao-0001.jsonl"))
			continue;

		// O último estado mostrado está no registro. Depois dele cabe só o que a mensagem
		// seguinte gravou: um prazo que venceu, com a resposta automática, e a ação dela.
		std::string last = shown.substr(shown.size() - 17, 16);
		Expedition::Recovery info;
		auto e = Expedition::recover(dir / "expedicao-0001.jsonl", options(), info);

		CHECK(e && info.diverged == 0);
		for (int i = 0; e && i < 2 && hash_text(e->game()) != last; ++i)
			e->undo(1, json::object());
		CHECK(e && hash_text(e->game()) == last);
		shown_total += std::count(shown.begin(), shown.end(), '\n');
	}
	std::printf("%ld estados mostrados antes das quedas\n", shown_total);
	CHECK(shown_total > 100);
#endif
}

// O que a sessão conta para o HUD
void run_view()
{
	using Phase = View::Phase;
	Settings settings;
	Millis now = 0;
	int count = 0;

	settings.tie = Tie::streamer;
	Session s(settings, clean_directory("visao"), counting_hooks());
	auto say = [&](const char *who, const char *text) {
		Role role = who[0] == 's' ? Role::streamer : Role::everyone;

		now += 1000;
		s.message(now, { "m" + std::to_string(++count), who, who, who, text, role, {} });
	};
	auto labels = [&] {
		std::string all;

		for (const auto &o : s.view().options)
			all += o.label + std::to_string(o.votes) + " ";
		return all;
	};

	s.start(0);
	CHECK(s.view().phase == Phase::question && s.view().expedition == 1);
	CHECK(!s.view().left && !s.deadline() && s.view().options.empty());
	say("ana", "não");
	CHECK(labels() == "não1 " && s.view().left == 20'000);
	s.tick(now += 5000);
	CHECK(s.view().left == 15'000 && s.deadline() == now + 15'000);
	s.tick(now += 15'000);
	CHECK(s.view().phase == Phase::playing && labels().empty() && !s.view().left);

	say("ana", "norte");
	say("bia", "pega a lanterna");
	say("caio", "sul");
	CHECK(labels() == "norte1 pegar lâmpada1 sul1 ");
	say("caio", "pegar lâmpada");
	CHECK(labels() == "pegar lâmpada2 norte1 ");
	say("dora", "ir para o norte");
	s.tick(now += 20'000);
	CHECK(s.view().phase == Phase::tie && labels() == "pegar lâmpada2 norte2 ");
	say("s", "!pausar");
	CHECK(s.view().phase == Phase::paused && !s.deadline());

	auto left = s.view().left;

	s.tick(now += 500'000);
	CHECK(left && s.view().left == left);
	say("s", "!continuar");
	CHECK(s.view().phase == Phase::tie && s.view().left == left);
	say("s", "!escolher 2");
	CHECK(s.view().phase == Phase::playing && labels().empty() && !s.deadline());

	say("s", "!forçar desistir");
	CHECK(s.view().phase == Phase::confirming && s.view().left == settings.confirm);
	say("ana", "norte");
	CHECK(labels().empty());
	say("s", "!confirmar");
	CHECK(s.view().phase == Phase::over && !s.deadline());
	say("s", "!votar");
	CHECK(s.view().phase == Phase::restart_vote && s.view().left == settings.round);
	say("ana", "não");
	CHECK(labels() == "não1 ");
	s.tick(now += 20'000);
	CHECK(s.view().phase == Phase::over && labels().empty());
	say("s", "!reiniciar");
	say("s", "!forçar não");
	CHECK(s.view().expedition == 2 && s.view().phase == Phase::playing);

	say("s", "!modo rodízio");
	CHECK(s.view().mode == Mode::rotation && s.view().holder.empty());
	say("ana", "!entrar");
	say("bia\n\x01", "!entrar");
	CHECK(s.view().holder == "ana" &&
	      s.view().queue == (std::vector<std::string>{ "ana", "bia" }));
	say("ana", "norte");
	CHECK(s.view().holder == "bia" && s.view().left == settings.turn);
	s.user_removed(now, "bia\n\x01");
	CHECK(s.view().holder == "ana" && s.view().queue.size() == 1);
	say("s", "!modo democracia");
	CHECK(!s.view().left && !s.deadline() && s.view().holder.empty());
	say("s", "!modo sorteio");
	CHECK(s.view().queue.empty() && !s.view().holder.empty());

	const char *longest = "ÁÁÁÁÁÁÁÁÁÁÁÁÁÁÁÁÁÁÁÁÁÁÁÁÁÁÁÁÁÁÁÁÁÁÁÁÁÁÁÁ";

	say("s", "!modo rodízio");
	say(longest, "!entrar");
	CHECK(s.view().holder == std::string(longest).substr(0, 50));

	// Mensagens demais, longas demais, ou de conta nova demais
	settings = {};
	settings.min_account_days = 7;
	Session t(settings, clean_directory("limites"), counting_hooks());
	Message m{ "1", "a", "a", "a", "não", Role::everyone, 6 };

	t.start(0);
	t.message(0, m);
	CHECK(t.view().options.empty());
	m.account_days = 7;
	m.text = "sim" + std::string(60, '!');
	t.message(0, m);
	CHECK(t.view().options.empty());
	m.text = "sim";
	t.message(0, m);
	CHECK(t.view().options.size() == 1 && t.view().options[0].label == "sim");
	m.text = "não";
	t.message(999, m);
	CHECK(t.view().options[0].label == "sim");
	t.message(1000, m);
	CHECK(t.view().options[0].label == "não");
}

// A partida de 350 pontos, com a última ação votada pelo chat. A vitória não propõe
// reinício. As outras vão direto ao registro: algumas são palavras que o chat ignora, mas
// que gastam um sorteio do jogo.
void run_victory(const char *file)
{
	fs::path dir = clean_directory("vitoria");
	std::ifstream in(file, std::ios::binary);
	std::vector<std::string> lines;
	std::string all;
	Settings settings;
	Expedition::Options o = options();

	for (std::string line; std::getline(in, line);) {
		if (!line.empty() && line.back() == '\r')
			line.pop_back();
		lines.push_back(line);
	}
	o.seed = 3;
	{
		Expedition e = Expedition::begin(dir / "expedicao-0001.jsonl", o);

		for (std::size_t i = 0; i + 1 < lines.size(); ++i) {
			adv_heard heard;

			adv_hear(&adv_lexicon_pt_BR, static_cast<adv_pending>(e.game().pending),
				 lines[i].c_str(), &heard);
			e.submit(heard.line, lines[i], json::object());
		}
	}

	settings.restart = Restart::vote;
	Session s(settings, dir, counting_hooks());

	s.start(0);
	CHECK(s.view().phase == View::Phase::playing);
	s.message(0, { "1", "ana", "ana", "Ana", lines.back(), Role::everyone, {} });
	s.tick(settings.round);
	for (const auto &out : s.take_output())
		all += out.text + "\n";
	CHECK(all.find("Vitória!") != std::string::npos);
	CHECK(all.find("350") != std::string::npos);
	CHECK(all.find("Começar outra expedição?") == std::string::npos);
	CHECK(s.view().phase == View::Phase::over && !s.deadline());
}

// docs/SESSAO.md fala de tudo o que existe
void run_documented(const char *file)
{
	const std::string text = read_file(file);
	const json settings = Settings().to_json();

	for (const auto &[key, value] : settings.items())
		if (text.find("| `" + key + "` |") == std::string::npos) {
			std::printf("falta a configuração %s\n", key.c_str());
			++failures;
		}
	for (const auto &[name, role] : settings["permissoes"].items()) {
		std::string cells = " | " + role.get<std::string>() + " | ", line;
		std::istringstream lines(text);
		bool found = false;

		while (std::getline(lines, line))
			found |= line.starts_with("| `!") && line.find(cells) != std::string::npos &&
				 line.find("`!" + name) < line.find(cells);
		if (!found) {
			std::printf("falta o comando !%s, de %s\n", name.c_str(),
				    role.get<std::string>().c_str());
			++failures;
		}
	}
}

// ---- o mapa escrito pelos jogadores --------------------------------------------

struct Chat {
	Session session;
	Millis now = 0;
	int count = 0;

	Chat(const Settings &settings, const fs::path &dir)
		: session(settings, dir, counting_hooks())
	{
		session.start(0);
		session.take_output();
	}

	// O que a sessão disse, depois de tempo bastante para não calar avisos repetidos
	std::string say(const std::string &user, const std::string &text, Role role = Role::everyone)
	{
		Message m;
		std::string said;

		m.id = "m" + std::to_string(++count);
		m.user = "id-" + user;
		m.login = m.name = user;
		m.role = role;
		m.text = text;
		session.message(now += 6'000, m);
		for (const auto &out : session.take_output())
			said += out.text + "\n";
		return said;
	}
	std::string boss(const std::string &text) { return say("dono", text, Role::streamer); }
	void play(const std::vector<std::string> &lines)
	{
		for (const auto &line : lines)
			boss("!forcar " + line);
	}
	json map() const { return session.history().map(); }
	json here() const
	{
		json m = map();

		for (const auto &l : m["lugares"])
			if (l["n"] == m["atual"])
				return l;
		return nullptr;
	}
	json place(int n) const
	{
		const json m = map();

		for (const auto &l : m["lugares"])
			if (l["n"] == n)
				return l;
		return nullptr;
	}
	json way(int from, const std::string &word) const // para onde e de que tipo
	{
		const json m = map();
		json found = json::array();

		for (const auto &c : m["caminhos"])
			for (const auto &w : c["palavras"])
				if (c["de"] == from && w == word)
					found.push_back({ c["para"], c["tipo"] });
		return found;
	}
};

void run_map()
{
	const fs::path dir = clean_directory("mapa");
	Settings settings;
	json map;
	std::string hash;

	settings.banned_text = { "Palavrão" };
	settings.round = 3'600'000;
	{
		Chat c(settings, dir);
		auto turns = [&] { return hash_text(c.session.expedition().game()); };

		c.play({ "não", "casa" });
		hash = turns();

		// Nomes e notas, com quem escreveu
		CHECK(c.say("ana", "!nome Quartel").find("Quartel") != std::string::npos);
		CHECK(c.here()["apelido"] == "Quartel" && c.here()["nome"] == "Dentro da casa");
		c.say("bia", "!nome Outro");
		CHECK(c.here()["apelido"] == "Quartel");
		c.say("ana", "!nome Quartel General");
		CHECK(c.here()["apelido"] == "Quartel General");
		c.say("bia", "!nota  a lâmpada\t está aqui \xe2\x80\xae ok\xff");
		CHECK(c.here()["notas"][0]["texto"] == "a lâmpada está aqui ok");
		CHECK(c.here()["notas"][0]["autor"] == "bia");
		c.say("bia", "!nota visite www.exemplo.com");
		c.say("bia", "!nota isto é um PALAVRAO feio");
		c.say("bia", "!nota " + std::string(121, 'x'));
		CHECK(c.here()["notas"].size() == 1);
		CHECK(c.say("bia", "!nota " + std::string(100, 'x')).find("Nota 2") != std::string::npos);

		// Só quem escreveu, ou um moderador, apaga
		c.say("caio", "!apagar 2");
		CHECK(c.here()["notas"].size() == 2);
		c.say("bia", "!apagar #2");
		CHECK(c.here()["notas"].size() == 1);
		c.say("caio", "!apagar nome");
		CHECK(c.here()["apelido"] == "Quartel General");
		CHECK(c.boss("!apagar 99").find("Não há nota") != std::string::npos);
		CHECK(c.boss("!nota @99 oi").find("Não há lugar") != std::string::npos);

		// Marcas
		c.say("caio", "!marcar Água");
		c.say("caio", "!marcar água");
		CHECK(c.here()["marcas"] == json::array({ "agua" }));
		CHECK(c.say("caio", "!marcar banana").find("Marcas:") != std::string::npos);
		c.say("ana", "!desmarcar agua");
		CHECK(c.here()["marcas"].empty());

		// Lembrar de longe, sem sair do lugar
		std::string memory = c.say("ana", "!lembrar fim da estrada");

		CHECK(memory.find("fim de uma estrada") != std::string::npos);
		CHECK(c.say("ana", "!lembrar quartel").find("Notas: a lâmpada") != std::string::npos);
		CHECK(c.say("ana", "!lembrar sala do gigante").find("Não encontrei") != std::string::npos);

		// Moderação: apagar a mensagem, expulsar e bloquear tiram do mapa
		c.say("davi", "!nota ofensa");
		c.say("davi", "!marcar perigo");
		CHECK(c.here()["notas"].size() == 2);
		c.session.message_deleted(c.now, "m" + std::to_string(c.count - 1));
		CHECK(c.here()["notas"].size() == 1);
		c.say("davi", "!nota de novo");
		c.session.user_removed(c.now, "id-davi");
		CHECK(c.here()["notas"].size() == 1 && c.here()["marcas"].empty());
		c.say("davi", "!nota e de novo");
		c.boss("!bloquear davi");
		CHECK(c.here()["notas"].size() == 1);
		CHECK(turns() == hash); // nada disso é um turno
		map = c.map();
	}
	{
		Chat c(settings, dir); // depois de uma queda

		CHECK(c.map() == map && hash_text(c.session.expedition().game()) == hash);

		// Desfazer leva junto o que se escreveu em um lugar que deixou de ser visto
		c.play({ "sair", "sul" });
		c.say("ana", "!nota no vale");
		CHECK(c.here()["notas"].size() == 1);

		const int valley = c.map()["atual"];

		c.boss("!desfazer");
		CHECK(c.place(valley).is_null());
		c.play({ "oeste" });
		CHECK(c.here()["notas"].empty());
		CHECK(c.place(2)["apelido"] == "Quartel General");
	}

	// O labirinto igual: unir vale para os caminhos seguintes
	{
		Chat c(settings, clean_directory("mapa-labirinto"));

		c.play({ "não", "casa", "pegar lâmpada", "xazzu", "acender lâmpada", "pegar vara",
			 "oeste", "oeste", "oeste", "descer", "oeste", "balançar vara", "sobre", "oeste",
			 "sul" });
		CHECK(c.here()["id"] == "labirinto-igual");

		const int first = c.map()["atual"];

		c.play({ "leste" });

		const int second = c.map()["atual"];

		CHECK(second != first && c.here()["talvez"] == true);
		CHECK(c.boss("!unir 1").find("jeitos diferentes") != std::string::npos);
		c.say("ana", "!nome @" + std::to_string(first) + " Esquina");
		c.say("ana", "!nota aqui também");
		c.say("ana", "!unir " + std::to_string(first));
		CHECK(c.map()["atual"] == first && c.here()["unidos"] == json::array({ second }));
		CHECK(c.here()["apelido"] == "Esquina" && c.here()["notas"].size() == 1);
		CHECK(c.way(first, "leste") == json::array({ json({ first, "visto" }) })); // um laço

		// Daqui, leste já deu na própria sala: o mapa acredita nos jogadores
		c.play({ "leste" });
		CHECK(c.map()["atual"] == first);
		CHECK(c.say("ana", "!separar") == "" && c.place(second).is_null());
		c.boss("!separar @" + std::to_string(second));
		CHECK(!c.place(second).is_null() && !c.place(first).is_null());
		CHECK(c.boss("!separar @" + std::to_string(second)).find("não foi unido") != std::string::npos);
	}

	// Assistido e manual
	{
		Chat c(settings, clean_directory("mapa-manual"));

		c.play({ "não", "casa" });
		CHECK(c.say("ana", "!mapa manual") == "" && c.map()["modo"] == "automatico");
		c.boss("!mapa assistida");
		CHECK(c.map()["lugares"].size() == 2 && c.way(1, "casa") == json::array({ json({ 2, "esboco" }) }));
		c.say("ana", "!ligar");
		CHECK(c.way(1, "casa") == json::array({ json({ 2, "visto" }) }));
		c.boss("!cortar @1 casa");
		CHECK(c.way(1, "casa").empty());
		c.boss("!mapa manual");
		CHECK(c.map()["lugares"].empty() && c.map()["atual"] == 0);
		c.say("ana", "!desenhar");
		CHECK(c.map()["lugares"].size() == 1 && c.map()["atual"] == 2);
		c.say("ana", "!ligar sair 1");
		CHECK(c.way(2, "sair") == json::array({ json({ 1, "palpite" }) }) && c.map()["lugares"].size() == 2);
		c.play({ "sair" });
		CHECK(c.way(2, "sair") == json::array({ json({ 1, "visto" }) }));
		CHECK(c.say("ana", "!ligar pegar 1").find("Use !ligar") != std::string::npos);
		CHECK(c.say("ana", "!ligar ofensa 1").find("Use !ligar") != std::string::npos);

		// Mover: quem foi arrastado fica, e os outros dão lugar
		c.boss("!mover @2 0 0");
		CHECK(c.place(2)["x"] == 0 && c.place(2)["y"] == 0);
		check_map(c.map());
		CHECK(c.boss("!mover @2 9999 0").find("Longe") != std::string::npos);

		// O modo vale para a próxima expedição também
		c.boss("!reiniciar");
		c.boss("!reiniciar");
		CHECK(c.session.expedition().number() == 2 && c.map()["modo"] == "manual");
	}

	// Limites
	{
		Chat c(settings, clean_directory("mapa-limites"));

		c.play({ "não" });
		for (int i = 0; i < 12; ++i)
			c.say("ana", "!nota " + std::to_string(i));
		CHECK(c.here()["notas"].size() == Chart::max_notes_here);
	}

	// Auxílios: desligados até o streamer ligar, e sem mexer na partida
	{
		const fs::path aids = clean_directory("mapa-auxilios");
		auto show = [](const Chat &c) {
			return c.session.history().aids().show(c.session.settings().aids,
							       c.session.history().now().map(),
							       c.session.expedition().game());
		};

		{
			Chat c(settings, aids);

			c.play({ "não" });
			CHECK(show(c) == json::object());
			c.say("ana", "!auxilio valores");
			CHECK(show(c) == json::object());

			std::string before = hash_text(c.session.expedition().game());

			for (const char *a : { "!auxílio valores", "!auxilio saídas", "!auxilio salas" })
				c.boss(a);
			CHECK(hash_text(c.session.expedition().game()) == before);
			CHECK(show(c)["valores"] == json({ { "lampada", 330 }, { "pontos", 36 } }));

			json exits = show(c)["saidas"];

			CHECK(std::find(exits.begin(), exits.end(), "oeste") != exits.end());
			c.play({ "oeste", "leste" });
			exits = show(c)["saidas"];
			CHECK(std::find(exits.begin(), exits.end(), "oeste") == exits.end());

			// O número que "pontos" mostraria
			int points = show(c)["valores"]["pontos"];

			c.play({ "pontos" });
			CHECK(c.session.history().now().state()["pontos"]["valor"] == points);
		}
		Chat c(settings, aids);

		CHECK(show(c).size() == 3); // continua ligado depois de fechar
		c.boss("!auxilio valores");
		CHECK(show(c).size() == 2);
	}
}

// ---- configuração -------------------------------------------------------------

void run_settings()
{
	Settings s;

	CHECK(Settings::from_json(s.to_json()).to_json() == s.to_json());
	CHECK(Settings::from_json(json::object()).to_json() == s.to_json());

	json changed = s.to_json();

	changed["modo"] = "rodizio";
	changed["rodada"] = 7.5;
	changed["regras"] = "corrigido,-B08";
	changed["permissoes"]["pausar"] = "vip";
	s = Settings::from_json(changed);
	CHECK(s.mode == Mode::rotation && s.round == 7500);
	CHECK(s.fixes == (ADV_RULES_FIXED & ~(1u << ADV_FIX_B08)));
	CHECK(s.role_for(Order::pause) == Role::vip && s.role_for(Order::veto) == Role::moderator);
	CHECK(s.to_json() == changed);

	for (const char *bad : {
		     "[]", "{\"moda\": \"direto\"}", "{\"modo\": \"anarquia\"}", "{\"modo\": 1}",
		     "{\"rodada\": 0}", "{\"rodada\": \"10\"}", "{\"rodada\": 1e99}",
		     "{\"votos_minimos\": 0}", "{\"votos_minimos\": 1.5}", "{\"regras\": \"x\"}",
		     "{\"votos_minimos\": 99999999999}", "{\"prefixo\": \"!\"}",
		     "{\"lista_de_palavras\": 1}", "{\"permissoes\": {\"voar\": \"vip\"}}",
		     "{\"permissoes\": {\"pausar\": \"rei\"}}", "{\"permissoes\": []}" })
		if (!throws([&] { Settings::from_json(json::parse(bad)); })) {
			std::printf("aceitou: %s\n", bad);
			++failures;
		}

	// !modo e !tempo valem depois de uma queda, até a configuração mudar
	fs::path dir = clean_directory("configuracao");
	Settings base;
	Message m{ "1", "s", "s", "s", "!modo direto", Role::streamer, {} };

	{
		Session a(base, dir, counting_hooks());

		a.start(0);
		a.message(0, m);
	}
	{
		Session b(base, dir, counting_hooks());

		b.start(0);
		CHECK(b.view().mode == Mode::direct);
	}
	base.mode = Mode::lottery;
	Session c(base, dir, counting_hooks());

	c.start(0);
	CHECK(c.view().mode == Mode::lottery);
}

} // namespace

int main(int argc, char **argv)
{
	std::string test = argc > 1 ? argv[1] : "";

	if (test == "intencoes")
		run_understand();
	else if (test == "efeito")
		run_same_effect();
	else if (test == "urna")
		run_ballot();
	else if (test == "queda")
		run_crash();
	else if (test == "registro")
		run_journal();
	else if (test == "disco")
		run_disk_full();
	else if (test == "isolamento" && argc > 3)
		run_isolation(static_cast<unsigned>(std::atoi(argv[2])),
			      static_cast<unsigned>(std::atoi(argv[3])));
	else if (test == "morte")
		run_killed();
	else if (test == "visao")
		run_view();
	else if (test == "mapa")
		run_map();
	else if (test == "documentado" && argc > 2)
		run_documented(argv[2]);
	else if (test == "vitoria" && argc > 2)
		run_victory(argv[2]);
	else if (test == "relogio")
		run_clock();
	else if (test == "configuracao")
		run_settings();
	else
		return 2;
	return failures != 0;
}
