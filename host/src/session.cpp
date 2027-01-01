#include "advent/host/session.hpp"

#include <algorithm>
#include <cstdio>

#include "words.hpp"

namespace advent {

using nlohmann::json;

namespace {

const char *const state_file = "sessao.json";

// Um nome vem de fora: em uma linha, sem nada invisível, e curto
std::string clean_name(const std::string &s)
{
	std::string out = clean_text(s);

	for (std::size_t i = 0, count = 0; i < out.size(); ++i)
		if ((static_cast<unsigned char>(out[i]) & 0xc0) != 0x80 && ++count > 25)
			out.resize(i);
	return out.empty() ? "?" : out;
}

} // namespace

Session::Session(Settings settings, std::filesystem::path directory, Hooks hooks)
	: settings_(std::move(settings)), directory_(std::move(directory)),
	  hooks_(std::move(hooks)), configured_mode_(settings_.mode),
	  configured_round_(settings_.round), configured_charting_(settings_.charting),
	  configured_aids_(settings_.aids), configured_relics_(settings_.relics),
	  configured_hints_(settings_.hints)
{
}

// ---- saída --------------------------------------------------------------------

void Session::say(Output::Kind kind, std::string text)
{
	output_.push_back({ kind, std::move(text), {} });
}

// true na primeira vez, e de novo só depois do intervalo
bool Session::once(const std::string &what, Millis interval)
{
	auto last = answered_.find(what);

	if (last != answered_.end() && now_ - last->second < interval)
		return false;
	answered_[what] = now_;
	return true;
}

void Session::game_text(const Reply &reply)
{
	Output out{ Output::Kind::game, reply.text, {} };

	while (!out.text.empty() && out.text.back() == '\n')
		out.text.pop_back();
	for (const auto &e : reply.events)
		if (e.visible)
			out.events.push_back(e);
	output_.push_back(std::move(out));
}

std::vector<Output> Session::take_output() { return std::exchange(output_, {}); }

std::string Session::name(const std::string &user) const
{
	auto p = people_.find(user);

	return p == people_.end() ? "?" : p->second.name;
}

// splitmix64. O sorteio do jogo não pode ser usado aqui: mudaria a partida.
std::uint64_t Session::draw_number(std::uint64_t below)
{
	std::uint64_t z = random_ += 0x9e3779b97f4a7c15u;

	z = (z ^ (z >> 30)) * 0xbf58476d1ce4e5b9u;
	z = (z ^ (z >> 27)) * 0x94d049bb133111ebu;
	return (z ^ (z >> 31)) % below;
}

// O nome vai uma vez para o registro; o resto dele só tem o identificador
void Session::introduce(const std::string &user)
{
	std::string now = name(user);

	if (noted_[user] == now)
		return;
	expedition_->note("pessoa", { { "id", user }, { "nome", now } });
	noted_[user] = now;
}

// Se não gravar, o sorteio vale: ele não muda a partida
void Session::note_draw(const json &among, const std::string &drawn)
{
	note_safely("sorteio", { { "entre", among }, { "saiu", drawn } });
}

// ---- arquivos -----------------------------------------------------------------

std::filesystem::path Session::path_of(int number) const
{
	return expedition_file(campaign_.directory, number);
}

Expedition::Options Session::options(int number)
{
	Expedition::Options o;

	o.fixes = settings_.fixes;
	o.number = number;
	o.checkpoint_every = settings_.checkpoint_every;
	o.sync = hooks_.sync;
	o.wall = hooks_.wall;
	o.watch = [this](const Step &step) {
		history_.step(step);
		memory_->step(step);
	};
	return o;
}

void Session::save_state() const
{
	json j;

	j["modo"] = name_of(settings_.mode);
	j["modo_configurado"] = name_of(configured_mode_);
	j["rodada"] = settings_.round;
	j["rodada_configurada"] = configured_round_;
	j["pausada"] = paused_;
	j["mapa"] = name_of(settings_.charting);
	j["mapa_configurado"] = name_of(configured_charting_);
	j["auxilios"] = json::array();
	for (Aid aid : settings_.aids)
		j["auxilios"].push_back(name_of(aid));
	j["auxilios_configurados"] = json::array();
	for (Aid aid : configured_aids_)
		j["auxilios_configurados"].push_back(name_of(aid));
	j["vestigios"] = settings_.relics;
	j["vestigios_configurados"] = configured_relics_;
	j["dicas"] = settings_.hints;
	j["dicas_configuradas"] = configured_hints_;
	j["campanha"] = campaign_.id;
	if (!forgetting_.empty())
		j["esquecer"] = forgetting_;
	j["bloqueados"] = blocked_;
	j["proibidas"] = json::array();
	for (const auto &f : forbidden_)
		j["proibidas"].push_back(f.label());
	replace_file(directory_ / state_file,
		     j.dump(2, ' ', false, json::error_handler_t::replace) + "\n");
}

void Session::load_state()
{
	std::filesystem::path path = directory_ / state_file;
	Mode mode, configured;

	if (!std::filesystem::exists(path))
		return;
	try {
		json j = json::parse(read_file(path));

		// Quem editou a configuração depois do último !modo quer o que está nela
		if (parse_mode(j.at("modo"), mode) &&
		    parse_mode(j.at("modo_configurado"), configured) &&
		    configured == configured_mode_)
			settings_.mode = mode;
		if (j.at("rodada_configurada") == configured_round_)
			settings_.round = std::max<Millis>(1000, j.at("rodada"));
		if (j.contains("mapa")) { // versões anteriores não tinham
			Charting now, before;
			auto read = [](const json &list) {
				std::set<Aid> all;
				Aid aid;

				for (const auto &item : list)
					if (parse_aid(item, aid))
						all.insert(aid);
				return all;
			};

			if (parse_charting(j.at("mapa"), now) &&
			    parse_charting(j.at("mapa_configurado"), before) &&
			    before == configured_charting_)
				settings_.charting = now;
			if (read(j.at("auxilios_configurados")) == configured_aids_)
				settings_.aids = read(j.at("auxilios"));
		}
		if (j.contains("campanha")) { // nem isto
			if (j.at("vestigios_configurados") == configured_relics_)
				settings_.relics = j.at("vestigios");
			for (const Campaign &c : campaigns())
				if (c.id == j.at("campanha"))
					campaign_ = c;
			forgetting_ = j.value("esquecer", forgetting_);
		}
		if (j.contains("dicas") && j.at("dicas_configuradas") == configured_hints_)
			settings_.hints = j.at("dicas");
		blocked_ = j.at("bloqueados").get<decltype(blocked_)>();
		for (const auto &word : j.at("proibidas"))
			if (auto f = Forbidden::word(word, settings_.fixes))
				forbidden_.push_back(*f);
		if (j.at("pausada").get<bool>()) {
			paused_ = true;
			paused_at_ = now_;
		}
	} catch (const json::exception &e) {
		throw JournalError(to_utf8(path) + ": " + e.what());
	}
}

void Session::begin_expedition(int number)
{
	Expedition::Options o = options(number);

	o.seed = hooks_.seed();
	expedition_ = Expedition::begin(path_of(number), o);
	noted_.clear();
	written_.clear();
	settle_charting();
	notice("Expedição nº " + std::to_string(number) + ".");
	game_text(expedition_->last());
	celebrate();
	settle(false);
}

void Session::start(Millis now, bool fresh, const std::string &campaign)
{
	const std::filesystem::path changes = directory_ / "conquistas.json";

	now_ = now;
	random_ = hooks_.seed();
	std::filesystem::create_directories(directory_);
	try {
		rules_ = Rules::make(std::filesystem::exists(changes)
					     ? json::parse(read_file(changes), nullptr, true, true)
					     : json());
	} catch (const std::exception &e) {
		throw RuleError(to_utf8(changes) + ": " + e.what());
	}
	campaign_ = campaigns().front();
	load_state();
	if (!campaign.empty()) {
		int id = find_campaign(campaign);

		if (id < 0)
			id = create_campaign(campaign);
		for (const Campaign &c : campaigns())
			if (c.id == id)
				campaign_ = c;
		save_state();
	}
	forget(); // o que uma queda interrompeu
	forget_old_names();
	open(fresh);
	if (paused_)
		notice("A partida está em pausa. !continuar retoma.");
}

void Session::open(bool fresh)
{
	const std::vector<int> numbers = numbers_in(campaign_.directory);
	const int last = numbers.empty() ? 0 : numbers.back();
	Expedition::Recovery info;

	written_.clear();
	noted_.clear();
	load_memory(fresh ? last + 1 : last);
	if (last && !fresh)
		expedition_ = Expedition::recover(path_of(last), options(last), info);
	if (!expedition_) {
		begin_expedition(last + 1);
		return;
	}
	if (info.torn)
		say(Output::Kind::log, "A última linha do registro estava pela metade, "
				       "e foi descartada. Ela não chegou a ser mostrada.");
	if (info.diverged)
		say(Output::Kind::log,
		    "As regras mudaram desde a gravação (linha " + std::to_string(info.diverged) +
			    "). Continuei de um instantâneo posterior.");
	settle_charting();
	notice("Expedição nº " + std::to_string(expedition_->number()) + " retomada, com " +
	       plural(static_cast<std::size_t>(expedition_->entries()), "ação.", "ações."));
	if (expedition_->entries() && game().pending != ADV_OVER)
		show_recap(expedition_->number());
	game_text(expedition_->last());
	celebrate(true);
	settle(false);
}

void Session::close()
{
	if (expedition_)
		expedition_->checkpoint();
}

// ---- tempo --------------------------------------------------------------------

Session::Timer Session::next_timer() const
{
	Timer first;

	for (const Timer &t : { round_end_, tie_end_, confirm_end_, restart_at_, turn_end_,
				control_end_ })
		if (t && (!first || *t < *first))
			first = t;
	return first;
}

std::optional<Millis> Session::deadline() const
{
	Timer t = paused_ ? std::nullopt : next_timer();

	if (t)
		*t += stopped_;
	return t;
}

void Session::tick(Millis now)
{
	// Cada prazo é tratado na hora em que venceu, mesmo que tick() demore a ser chamado
	for (auto t = deadline(); t && *t <= now; t = deadline()) {
		now_ = std::max(now_, *t);
		fire(*t - stopped_);
	}
	now_ = std::max(now_, now);
}

void Session::fire(Millis at)
{
	if (round_end_ == at) {
		resolve_round();
	} else if (tie_end_ == at) {
		auto first = tie_.front();

		notice("O streamer não escolheu. Vale a que chegou primeiro.");
		finish(first, "votacao");
	} else if (confirm_end_ == at) {
		notice("Sem confirmação, a resposta é não.");
		answer_confirm(false, "");
	} else if (restart_at_ == at) {
		restart();
	} else if (turn_end_ == at) {
		turn_end_.reset();
		if (settings_.mode == Mode::rotation && !queue_.empty()) {
			std::string user = queue_.front();

			if (++missed_[user] >= 2) {
				notice(name(user) + " saiu da fila por não responder.");
				drop_person(user);
			} else {
				pass_turn();
			}
		} else if (settings_.mode == Mode::lottery) {
			draw_controller(controller_);
		}
	} else if (control_end_ == at) {
		draw_controller(controller_);
	}
}

// ---- mensagens ----------------------------------------------------------------

void Session::message(Millis now, const Message &m)
{
	tick(now);
	if (blocked_.count(m.user))
		return;

	std::string text = trim(m.text);
	Person &p = people_[m.user];

	p.name = clean_name(m.name);
	p.login = m.login;
	p.role = m.role;
	if (text.empty())
		return;
	if (text[0] == '!')
		order(m, text.substr(1));
	else
		play_text(m, text);
	celebrate();
}

void Session::message_deleted(Millis now, const std::string &id)
{
	tick(now);
	if (ballot_.retract_message(id))
		withdraw();
	unwrite(id);
}

void Session::user_removed(Millis now, const std::string &user)
{
	tick(now);
	drop_person(user);
	erase_writings(user);
}

// Moderadores e streamer não têm limite
bool Session::may_speak(const Message &m, int length)
{
	if (m.role >= Role::moderator)
		return true;
	if (letters(m.text) > static_cast<std::size_t>(length ? length : settings_.max_length))
		return false;
	if (m.account_days && *m.account_days < settings_.min_account_days)
		return false;

	auto last = spoke_.find(m.user);

	if (last != spoke_.end() && now_ - last->second < settings_.user_interval)
		return false;
	spoke_[m.user] = now_;
	return true;
}

bool Session::is_forbidden(const Intent &intent) const
{
	return std::any_of(forbidden_.begin(), forbidden_.end(), [&](const Forbidden &f) {
		return f.matches(intent, game().fixes);
	});
}

void Session::play_text(const Message &m, const std::string &text)
{
	std::string words = text;

	if (!settings_.prefix.empty()) {
		if (!text.starts_with(settings_.prefix))
			return;
		words = text.substr(settings_.prefix.size());
	}
	if (paused_)
		return;

	if (restart_vote_) {
		auto intent = understand(words, ADV_WAIT_YESNO, game().fixes);

		if (intent && may_speak(m))
			ballot_.cast(m.user, m.id, *intent);
		return;
	}
	if (game().pending == ADV_OVER)
		return;

	auto intent = understand(words, static_cast<adv_pending>(game().pending), game().fixes);

	if (!intent)
		return;
	if (confirm_end_) {
		if (m.role >= settings_.role_for(Order::confirm))
			answer_confirm(intent->line == "y", m.user);
		return;
	}
	if (is_forbidden(*intent) ||
	    (intent->command.kind == ADV_PARSE_WORDS && !settings_.word_list) || !may_speak(m))
		return;
	if (is_saving(*intent)) {
		if (once("salvar", 60'000))
			notice("A partida é salva sozinha a cada ação.");
		return;
	}
	people_[m.user].active = clock();

	if (tie_end_) {
		if (m.role != Role::streamer)
			return;
		for (const auto &o : tie_) {
			if (o.intent.key == intent->key) {
				auto winner = o;

				finish(winner, "streamer");
				return;
			}
		}
		return;
	}

	switch (settings_.mode) {
	case Mode::democracy:
		vote(m, *intent);
		break;
	case Mode::direct:
		if (next_direct_ && clock() < *next_direct_)
			return;
		if (execute(*intent, "direto", { m.user }, name(m.user)))
			next_direct_ = clock() + settings_.direct_interval;
		break;
	case Mode::rotation:
		if (std::find(queue_.begin(), queue_.end(), m.user) == queue_.end()) {
			queue_.push_back(m.user);
			if (queue_.size() == 1)
				start_turn();
		}
		if (queue_.front() == m.user) {
			missed_.erase(m.user);
			execute(*intent, "rodizio", { m.user }, name(m.user));
		}
		break;
	case Mode::lottery:
		if (controller_.empty())
			draw_controller("");
		else if (controller_ == m.user)
			execute(*intent, "sorteio", { m.user }, name(m.user));
		break;
	case Mode::streamer:
		if (m.role == Role::streamer)
			execute(*intent, "streamer", { m.user }, name(m.user));
		else if (!vetoed_.count(intent->key))
			ballot_.cast(m.user, m.id, *intent);
		break;
	}
}

// ---- jogo ---------------------------------------------------------------------

bool Session::execute(const Intent &intent, const std::string &origin,
		      const std::vector<std::string> &who, const std::string &credit)
{
	json extra = { { "origem", origin }, { "quem", who } };
	std::vector<std::string> users = who;

	for (const auto &option : ballot_.ranking()) {
		for (const auto &user : option.voters) {
			extra["votos"][user] = option.intent.label;
			users.push_back(user);
		}
	}
	if (auto switched = ballot_.switched(); !switched.empty())
		extra["trocas"] = switched;
	const bool fallen = memory_->fall().has_value();

	try {
		for (const auto &user : users)
			introduce(user);

		Reply reply = expedition_->submit(intent.line, intent.said, extra);

		reset_all();
		notice("▸ " + intent.label + " (" + credit + ")");
		game_text(reply);
	} catch (const FileError &e) {
		stop(e);
		return false;
	}
	find_relic();
	celebrate();
	if (!fallen)
		ask_last_words();
	offer_hint();
	settle(origin == "rodizio"); // uma ação forçada não gasta a vez de ninguém
	return true;
}

// Sem gravar não dá para continuar. A partida está como antes da ação.
void Session::stop(const FileError &e)
{
	reset_all();
	say(Output::Kind::log, e.what());
	notice("Não consegui gravar a partida, e parei para não perder nada. Depois de "
	       "resolver, !continuar retoma.");
	if (!paused_)
		paused_at_ = now_;
	paused_ = stopped_by_error_ = true;
}

// Depois de cada ação, e ao retomar: o que o jogo espera agora
void Session::settle(bool advance)
{
	try {
		while (game().pending == ADV_WAIT_MORE) // as pausas são para quem lê no terminal
			game_text(expedition_->submit("", "", { { "origem", "automatico" } }));
	} catch (const FileError &e) {
		stop(e);
		return;
	}
	if (game().pending == ADV_OVER) {
		ended();
		return;
	}

	bool question = game().pending == ADV_WAIT_YESNO;

	if (question && game().question == ADV_Q_QUIT) {
		confirm_end_ = clock() + settings_.confirm;
		turn_end_.reset();
		notice("O streamer confirma a desistência com !confirmar ou !recusar, em até " +
		       seconds(settings_.confirm) + ".");
		return;
	}
	if (question && game().question == ADV_Q_RESURRECT)
		notice("Morte nº " + std::to_string(game().numdie + 1) +
		       " da expedição. Vale só \"sim\" ou \"não\".");
	else if (question)
		notice("Vale só \"sim\" ou \"não\".");
	else if (expedition_->last().needs_object)
		notice("Escreva a frase inteira, com a ação e o objeto. Exemplo: pegar chaves");
	else if (expedition_->last().needs_action)
		notice("Escreva a frase inteira, com a ação antes. Exemplo: pegar chaves");

	if (settings_.mode == Mode::rotation) {
		if (advance && !question)
			pass_turn();
		else
			start_turn();
	} else if (settings_.mode == Mode::lottery && !controller_.empty()) {
		turn_end_ = clock() + settings_.turn;
	}
}

void Session::ended()
{
	reset_all();
	turn_end_.reset();
	control_end_.reset();
	switch (adv_end_class(game().end)) {
	case ADV_CLASS_GOOD:
		notice("Vitória! A expedição nº " + std::to_string(expedition_->number()) +
		       " chegou ao melhor final, com " +
		       plural(static_cast<std::size_t>(expedition_->entries()), "ação", "ações") +
		       ". !reiniciar começa outra.");
		show_recap(expedition_->number());
		return;
	case ADV_CLASS_NONE:
		notice("O jogo parou por um erro interno. !desfazer volta à ação anterior.");
		return;
	case ADV_CLASS_BAD:
	case ADV_CLASS_NEUTRAL:
		break;
	}

	std::string text = "Fim da expedição nº " + std::to_string(expedition_->number()) + ". ";

	show_recap(expedition_->number());

	switch (settings_.restart) {
	case Restart::streamer:
		notice(text + "Vamos tentar de novo? O streamer decide: !reiniciar começa outra, "
			      "!desfazer volta uma ação e !votar pergunta ao chat.");
		break;
	case Restart::vote:
		notice(text);
		ask_restart();
		break;
	case Restart::automatic:
		restart_at_ = clock() + settings_.restart_delay;
		notice(text + "Outra começa em " + seconds(settings_.restart_delay) +
		       ". O streamer pode usar !recusar.");
		break;
	}
}

void Session::answer_confirm(bool yes, const std::string &user)
{
	Intent answer;

	answer.line = yes ? "y" : "n";
	answer.said = answer.label = answer.key = yes ? "sim" : "não";
	confirm_end_.reset();
	if (user.empty())
		execute(answer, "automatico", {}, "tempo esgotado");
	else
		execute(answer, "streamer", { user }, name(user));
}

// ---- estado para mostrar ------------------------------------------------------

std::vector<std::string> Session::blocked() const
{
	std::vector<std::string> names;

	for (const auto &[user, name] : blocked_)
		names.push_back(name);
	return names;
}

std::vector<std::string> Session::forbidden() const
{
	std::vector<std::string> words;

	for (const auto &f : forbidden_)
		words.push_back(f.label());
	return words;
}

View Session::view() const
{
	View v;
	Timer end;

	v.mode = settings_.mode;
	v.expedition = expedition_->number();
	for (const auto &o : tie_.empty() ? ballot_.ranking() : tie_) {
		View::Line line{ o.intent.label, o.voters.size(), {} };

		for (const auto &user : o.voters)
			line.voters.push_back(name(user));
		v.options.push_back(std::move(line));
	}
	if (settings_.mode == Mode::rotation) {
		for (const auto &user : queue_)
			v.queue.push_back(name(user));
		if (!queue_.empty())
			v.holder = v.queue.front();
	} else if (settings_.mode == Mode::lottery && !controller_.empty()) {
		v.holder = name(controller_);
	}
	if (restart_vote_)
		v.phase = View::Phase::restart_vote;
	else if (game().pending == ADV_OVER)
		v.phase = View::Phase::over;
	else if (confirm_end_)
		v.phase = View::Phase::confirming;
	else if (tie_end_)
		v.phase = View::Phase::tie;
	else if (game().pending == ADV_WAIT_YESNO)
		v.phase = View::Phase::question;
	end = next_timer();
	if (end)
		v.left = std::max<Millis>(0, *end - clock());
	if (paused_)
		v.phase = View::Phase::paused;
	return v;
}

} // namespace advent
