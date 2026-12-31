// A sessão: conquistas, resumos, vestígios de outras expedições e campanhas. Nada daqui chega ao
// jogo nem gasta turno.
#include <algorithm>
#include <cstdio>

#include "advent/host/session.hpp"
#include "words.hpp"

namespace advent {

namespace fs = std::filesystem;
using nlohmann::json;

namespace {

constexpr std::size_t max_pending = 100;
constexpr std::size_t names_announced = 5;
constexpr int max_campaign_name = 28;
const char *const campaign_file = "campanha.json";
const char *const campaigns_folder = "campanhas";

std::string code_of(const Relic &r)
{
	return std::to_string(r.expedition) + "." + std::to_string(r.n);
}

// "4.1" ou "#4.1"
std::optional<std::pair<int, int>> read_code(std::string s)
{
	if (s.starts_with("#"))
		s.erase(0, 1);

	const auto dot = s.find('.');

	if (dot == std::string::npos)
		return std::nullopt;

	auto expedition = number(s.substr(0, dot)), n = number(s.substr(dot + 1));

	return expedition && n ? std::optional(std::pair(*expedition, *n)) : std::nullopt;
}

std::string how(const std::string &cause)
{
	if (cause == "poco")
		return "caiu em um poço, no escuro";
	if (cause == "faca")
		return "encontrou a faca de um anão";
	if (cause == "ponte")
		return "caiu com a ponte";
	if (cause == "anoes-acordados")
		return "acordou os anões";
	if (cause == "sem-luz")
		return "ficou sem luz";
	if (cause == "lava")
		return "foi engolida pela lava";
	if (cause == "explosao")
		return "explodiu";
	return "desapareceu";
}

} // namespace

std::vector<int> Session::numbers_in(const fs::path &directory) const
{
	std::vector<int> all;

	for (const auto &entry : fs::directory_iterator(directory)) {
		int n = 0;
		const std::string file = to_utf8(entry.path().filename());

		if (std::sscanf(file.c_str(), "expedicao-%d.jsonl", &n) != 1)
			continue;
		if (expedition_file(directory, n) == entry.path())
			all.push_back(n);
	}
	std::sort(all.begin(), all.end());
	return all;
}

// Uma expedição que não se consegue ler não impede as outras
void Session::load_memory(int before)
{
	memory_.emplace(rules_);
	for (int n : numbers_in(campaign_.directory)) {
		Expedition::Options o;
		Expedition::Recovery info;

		if (n >= before)
			break;
		o.watch = [this](const Step &step) { memory_->step(step); };
		try {
			Expedition::look(path_of(n), o, info);
		} catch (const std::exception &e) {
			say(Output::Kind::log, "A expedição nº " + std::to_string(n) +
						       " ficou de fora do diário e das conquistas: " + e.what());
		}
	}
}

// ---- conquistas ---------------------------------------------------------------

// old: ao abrir. O que aparecer é de antes desta versão, ou de regras novas.
void Session::celebrate(bool old)
{
	if (!expedition_)
		return;

	auto due = memory_->progress().take_due();
	std::size_t several = 0;

	for (Award &award : due) {
		const Rule &rule = *memory_->progress().rules().find(award.rule);
		std::vector<std::string> people;
		std::string who;

		for (const auto &user : award.people)
			if (blocked_.count(user))
				memory_->progress().drop(award.n, user);
			else
				people.push_back(user);
		if (!settings_.achievements || (rule.individual && people.empty()))
			continue;

		json line = { { "id", rule.id }, { "quem", people }, { "acao", award.action } };

		if (award.expedition != expedition_->number())
			line["expedicao"] = award.expedition;
		note_safely("conquista", line);
		if (rule.quiet)
			continue;
		if (old && due.size() > 3) {
			++several;
			continue;
		}
		for (std::size_t i = 0; rule.individual && i < std::min(people.size(), names_announced); ++i)
			who += (i ? ", " : "") + memory_->name(people[i]);
		if (rule.individual && people.size() > names_announced)
			who += " e mais " + std::to_string(people.size() - names_announced);
		notice("🏆 " + (who.empty() ? "Conquista da expedição" : who) + ": " + rule.name + ". " +
		       rule.text);
	}
	if (several)
		notice("🏆 " + plural(several, "conquista de expedições anteriores foi reconhecida.",
				      "conquistas de expedições anteriores foram reconhecidas."));
}

void Session::show_recap(int number)
{
	const bool here = number == expedition_->number(), over = game().pending == ADV_OVER;
	std::string text = memory_->recap(number);

	if (text.empty()) {
		notice("Não há expedição nº " + std::to_string(number) + " nesta campanha.");
		return;
	}
	if (!here || over) {
		notice("Expedição nº " + std::to_string(number) + ": " + text);
		return;
	}
	if (const std::string last = memory_->last_actions(5); !last.empty())
		text += " Últimas ações: " + last + ".";

	const json now = history_.now().state();
	std::string things;

	if (!now["lugar"].is_null())
		text += " Lugar: " + now["lugar"]["nome"].get<std::string>() + ".";
	for (const auto &thing : now["inventario"])
		things += (things.empty() ? "" : ", ") + thing["nome"].get<std::string>();
	if (!things.empty())
		text += " Nas mãos: " + things + ".";
	notice("Até aqui: " + text);
}

// Sem gravar, nada muda, e a partida segue. Sem expedição aberta, não há como seguir.
void Session::remember_order(Order order, const Message &m, const std::string &rest)
{
	try {
		do_remember_order(order, m, rest);
	} catch (const std::exception &e) {
		if (!expedition_)
			throw;
		say(Output::Kind::log, e.what());
		notice("Não consegui gravar isso.");
	}
}

void Session::do_remember_order(Order order, const Message &m, const std::string &rest)
{
	const Millis repeat = m.role >= Role::moderator ? 0 : 5'000;

	switch (order) {
	case Order::achievements: {
		if (!once("conquistas " + m.user, repeat))
			break;

		const std::string mine = memory_->earned_by(m.user);

		notice(name(m.user) + ": " +
		       (mine.empty() ? "nenhuma conquista ainda nesta campanha." : mine + "."));
		break;
	}
	case Order::recap: {
		auto n = rest.empty() ? std::optional<int>(expedition_->number()) : number(rest);

		if (!once("resumo", repeat))
			break;
		if (n)
			show_recap(*n);
		else
			notice("Diga o número da expedição. Exemplo: !resumo 3");
		break;
	}
	case Order::epitaph:
		carve(m, rest);
		break;
	case Order::approve:
	case Order::reject:
		judge(order == Order::approve, rest);
		break;
	case Order::relics:
		settings_.relics = !settings_.relics;
		notice(settings_.relics
			       ? "Vestígios ligados: as expedições podem achar inscrições de outras, que o "
				 "streamer aprovou."
			       : "Vestígios desligados.");
		save_state();
		break;
	case Order::campaign:
		choose_campaign(m, rest);
		break;
	case Order::forget:
		ask_forget(m, rest);
		break;
	case Order::hint:
		give_hint(m);
		break;
	case Order::hints:
		settings_.hints = !settings_.hints;
		notice(settings_.hints ? "Dicas ligadas: quando a expedição parar em um lugar difícil, eu aviso."
				       : "Dicas desligadas.");
		save_state();
		offer_hint();
		break;
	default:
		break;
	}
}

// ---- dicas --------------------------------------------------------------------

void Session::offer_hint()
{
	const Hint *hint = history_.now().hint();

	if (!settings_.hints || !hint || game().pending != ADV_WAIT_COMMAND ||
	    history_.hinted().count(hint->id) ||
	    !offered_.insert(std::to_string(campaign_.id) + "." + std::to_string(expedition_->number()) + " " +
			     hint->id).second)
		return;
	notice(question_of(*hint) + " !dica conta o que o jogo sabe, sem gastar pontos.");
}

void Session::give_hint(const Message &m)
{
	const Hint *hint = history_.now().hint();

	if (!once("dica", m.role >= Role::moderator ? 0 : 5'000))
		return;
	if (!settings_.hints)
		return notice("As dicas estão desligadas.");
	if (!hint || game().pending != ADV_WAIT_COMMAND)
		return notice("Nenhuma dica agora. Só há algumas, e elas aparecem depois de um tempo no mesmo "
			      "lugar.");
	if (!history_.hinted().count(hint->id)) {
		introduce(m.user);
		expedition_->note("dica", { { "qual", hint->id }, { "quem", m.user } });
	}
	notice("Dica: " + answer_of(*hint));
}

// ---- vestígios ----------------------------------------------------------------

void Session::ask_last_words()
{
	if (settings_.relics && memory_->fall() && !memory_->fall()->place.empty())
		notice("Últimas palavras? !epitafio <texto> deixa uma inscrição para as próximas "
		       "expedições.");
}

// !epitafio: vale do desastre até a expedição seguir em frente, ou outra começar
void Session::carve(const Message &m, const std::string &rest)
{
	const Millis repeat = m.role >= Role::moderator ? 0 : 5'000;
	auto say_once = [&](const std::string &text) {
		if (once(text, repeat))
			notice(text);
	};

	if (!settings_.relics)
		return say_once("As inscrições estão desligadas.");
	if (!memory_->fall())
		return say_once("As últimas palavras são para depois de um desastre.");
	if (memory_->fall()->place.empty())
		return say_once("Ninguém sabe que lugar era aquele. A inscrição não tem onde ficar.");
	if (!memory_->people().count(m.user) && m.role != Role::streamer)
		return say_once("Só quem participou desta expedição deixa uma inscrição.");
	if (rest.empty())
		return say_once("Escreva a inscrição. Exemplo: !epitafio podem ir para o norte");

	const std::string text = presentable(m, rest, settings_.max_note);

	if (text.empty())
		return;
	for (const Relic &r : memory_->pending()) // uma por pessoa: vale a última
		if (r.author == m.user && r.expedition == expedition_->number())
			bury(r.expedition, r.n);
	if (memory_->pending().size() >= max_pending)
		return say_once("Já há inscrições demais esperando.");

	const Relic r{ expedition_->number(), memory_->next_relic(), memory_->fall()->place, text, m.user, false };

	introduce(m.user);
	expedition_->note("vestigio", { { "faz", "escreve" },
					{ "n", r.n },
					{ "lugar", r.place },
					{ "texto", r.text },
					{ "quem", r.author } });
	carved_[m.id] = { r.expedition, r.n };
	if (m.role >= settings_.role_for(Order::approve)) {
		judge(true, code_of(r));
		return;
	}
	say(Output::Kind::log, "Inscrição " + code_of(r) + ", de " + name(m.user) + ": “" + text +
				       "”. !aprovar " + code_of(r) + " ou !rejeitar " + code_of(r));
	if (once("inscrição recebida", 10'000))
		notice("Inscrição recebida. Ela fica na caverna se o streamer aprovar.");
}

// O texto não vai para o chat antes de aprovado: está no painel e no terminal
void Session::judge(bool approve, const std::string &rest)
{
	const auto pending = memory_->pending();
	const std::string order = approve ? "!aprovar" : "!rejeitar";
	std::size_t done = 0;

	if (rest.empty()) {
		for (const Relic &r : pending)
			say(Output::Kind::log, "Inscrição " + code_of(r) + ", de " +
						       (r.author.empty() ? "ninguém" : memory_->name(r.author)) +
						       ": “" + r.text + "”");
		notice(pending.empty() ? "Nenhuma inscrição esperando."
				       : plural(pending.size(), "inscrição esperando", "inscrições esperando") +
						 ". Os textos estão no painel. " + order + " <número> ou " +
						 order + " tudo.");
		return;
	}

	const auto code = read_code(rest);

	for (const Relic &r : pending) {
		if (fold(rest) != "tudo" && (!code || *code != std::pair(r.expedition, r.n)))
			continue;
		if (approve)
			expedition_->note("vestigio",
					  { { "faz", "aprova" }, { "expedicao", r.expedition }, { "n", r.n } });
		else
			bury(r.expedition, r.n);
		++done;
	}
	// Uma já aprovada também pode sair
	if (!done && !approve && code && memory_->relic(code->first, code->second)) {
		bury(code->first, code->second);
		++done;
	}
	notice(!done     ? "Não há inscrição com esse número."
	       : approve ? plural(done, "inscrição aprovada.", "inscrições aprovadas.")
			 : plural(done, "inscrição apagada.", "inscrições apagadas."));
}

void Session::bury(int expedition, int n)
{
	if (memory_->relic(expedition, n))
		note_safely("vestigio", { { "faz", "apaga" }, { "expedicao", expedition }, { "n", n } });
}

void Session::mark_end()
{
	const auto &fall = memory_->fall();

	if (!settings_.relics || !fall || fall->place.empty() || game().pending != ADV_OVER ||
	    adv_end_class(game().end) != ADV_CLASS_BAD || memory_->pending().size() >= max_pending)
		return;

	const std::string number = std::to_string(expedition_->number());
	const Relic r{ expedition_->number(), memory_->next_relic(), fall->place,
		       "Perto daqui, a expedição nº " + number + " " + how(fall->cause) +
			       (fall->action.empty() ? "" : ", logo depois de \"" + fall->action + "\"") + ".",
		       "", false };

	note_safely("vestigio",
		    { { "faz", "escreve" }, { "n", r.n }, { "lugar", r.place }, { "texto", r.text } });
	say(Output::Kind::log, "Inscrição " + code_of(r) + ", do programa: “" + r.text + "”. !aprovar " +
				       code_of(r) + " ou !rejeitar " + code_of(r));
}

// O sorteio é da sessão, e não mexe na sorte do jogo
void Session::find_relic()
{
	if (!settings_.relics || memory_->arrived().empty())
		return;

	const auto here = memory_->relics_at(memory_->arrived());

	if (here.empty() || draw_number(100) >= static_cast<std::uint64_t>(settings_.relic_chance))
		return;

	const Relic r = here[draw_number(here.size())];
	json line = { { "faz", "acha" }, { "expedicao", r.expedition }, { "n", r.n } };

	if (!r.author.empty())
		line["autor"] = r.author;
	note_safely("vestigio", line);
	notice(std::string("Você encontra uma inscrição aparentemente recente ") +
	       (game().loc > 8 ? "na parede da caverna" : "em um pedaço de madeira") + ": “" + r.text +
	       "” — " + (r.author.empty() ? "sem assinatura" : memory_->name(r.author)) +
	       (r.author.empty() ? "."
				 : ", expedição nº " + std::to_string(r.expedition) +
					   ", momentos antes do desastre."));
}

// ---- campanhas ----------------------------------------------------------------

std::vector<Campaign> Session::campaigns() const
{
	std::vector<Campaign> all = { { 0, "Principal", directory_ } };
	const fs::path folder = directory_ / campaigns_folder;
	std::error_code error;

	for (const auto &entry : fs::directory_iterator(folder, error)) {
		int id = 0;

		if (std::sscanf(to_utf8(entry.path().filename()).c_str(), "campanha-%d", &id) != 1 || id < 1)
			continue;
		try {
			const json j = json::parse(read_file(entry.path() / campaign_file));

			all.push_back({ id, j.at("nome"), entry.path() });
		} catch (const std::exception &) {
			// Sem o arquivo, é outra coisa, ou uma criação que não terminou
		}
	}
	std::sort(all.begin(), all.end(), [](const auto &a, const auto &b) { return a.id < b.id; });
	return all;
}

int Session::find_campaign(const std::string &wanted) const
{
	for (const Campaign &c : campaigns())
		if (fold(c.name) == fold(trim(wanted)))
			return c.id;
	return -1;
}

int Session::create_campaign(const std::string &wanted)
{
	const std::string name = clean_text(wanted);
	const fs::path folder = directory_ / campaigns_folder;
	char file[32];
	int id = 0;

	if (fold(name).empty() || letters(name) > static_cast<std::size_t>(max_campaign_name))
		throw FileError("o nome da campanha precisa ter de 1 a " + std::to_string(max_campaign_name) +
				" letras");
	fs::create_directories(folder);
	do
		std::snprintf(file, sizeof(file), "campanha-%02d", ++id);
	while (!fs::create_directory(folder / file));
	replace_file(folder / file / campaign_file, json{ { "nome", name } }.dump(2) + "\n");
	return id;
}

void Session::choose_campaign(const Message &m, const std::string &rest)
{
	const std::string folded = fold(rest);

	if (rest.empty()) {
		std::string others;

		for (const Campaign &c : campaigns())
			if (c.id != campaign_.id)
				others += (others.empty() ? "" : ", ") + c.name;
		notice("Campanha: " + campaign_.name + "." +
		       (others.empty() ? "" : " Outras: " + others + ". !campanha <nome> troca.") +
		       " !campanha nova <nome> cria.");
		return;
	}
	if (folded.starts_with("nova ")) {
		const std::string name = presentable(m, rest.substr(5), max_campaign_name);

		if (name.empty())
			return;
		if (find_campaign(name) >= 0) {
			notice("Já existe uma campanha com esse nome. Para ir a ela: !campanha " + name);
			return;
		}
		enter_campaign(create_campaign(name));
		return;
	}

	const int id = find_campaign(rest);

	if (id < 0)
		notice("Não há campanha com esse nome. Para criar: !campanha nova " + clean_text(rest));
	else if (id == campaign_.id)
		notice("Já estamos nessa campanha.");
	else
		enter_campaign(id);
}

// A expedição de agora fica como está, e é retomada quando voltarem
void Session::enter_campaign(int id)
{
	const Campaign before = campaign_;
	auto enter = [&](const Campaign &c) {
		campaign_ = c;
		expedition_.reset(); // solta o arquivo
		open(false);
		save_state();
	};

	expedition_->checkpoint();
	reset_all();
	turn_end_.reset();
	for (const Campaign &c : campaigns()) {
		if (c.id != id)
			continue;
		try {
			notice("Campanha: " + c.name + ".");
			enter(c);
		} catch (const std::exception &e) {
			say(Output::Kind::log, e.what());
			notice("Não consegui abrir essa campanha. Voltamos à anterior.");
			enter(before);
		}
		return;
	}
}

} // namespace advent
