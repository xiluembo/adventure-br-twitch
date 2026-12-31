// A sessão: modos de jogo e comandos "!".
#include "advent/host/session.hpp"

#include <algorithm>
#include <utility>

#include "words.hpp"

namespace advent {

// ---- modos --------------------------------------------------------------------

void Session::set_mode(Mode mode)
{
	settings_.mode = mode;
	if (!restart_vote_)
		reset_round();
	queue_.clear();
	announced_.clear();
	missed_.clear();
	controller_.clear();
	turn_end_.reset();
	control_end_.reset();
	next_direct_.reset();
	switch (mode) {
	case Mode::democracy:
		notice("Modo democracia: cada pessoa tem um voto por rodada de " +
		       seconds(settings_.round) + ".");
		break;
	case Mode::direct:
		notice("Modo direto: vale o primeiro comando, com " +
		       seconds(settings_.direct_interval) + " entre um e outro.");
		break;
	case Mode::rotation:
		notice("Modo rodízio: uma ação por pessoa, na ordem da fila. !entrar para jogar.");
		break;
	case Mode::lottery:
		notice("Modo sorteio: uma pessoa controla por " + seconds(settings_.control) +
		       ". Mande um comando ou !entrar para concorrer.");
		draw_controller("");
		break;
	case Mode::streamer:
		notice("Modo streamer: o chat sugere e o streamer escolhe, com !escolher <número> ou "
		       "escrevendo o comando.");
		break;
	}
}

void Session::start_turn()
{
	turn_end_.reset();
	if (settings_.mode != Mode::rotation || queue_.empty() || confirm_end_ ||
	    game().pending == ADV_OVER)
		return;
	turn_end_ = clock() + settings_.turn;
	if (announced_ != queue_.front())
		notice("Vez de " + name(queue_.front()) + " (" + seconds(settings_.turn) + ").");
	announced_ = queue_.front();
}

void Session::pass_turn()
{
	if (!queue_.empty()) {
		queue_.push_back(queue_.front());
		queue_.pop_front();
	}
	start_turn();
}

// leaving só volta a ser sorteado se não houver mais ninguém
void Session::draw_controller(std::string leaving)
{
	std::vector<std::string> pool;

	controller_.clear();
	turn_end_.reset();
	control_end_.reset();
	if (game().pending == ADV_OVER)
		return;
	for (const auto &[user, p] : people_)
		if (p.active && clock() - *p.active < settings_.active && user != leaving)
			pool.push_back(user);
	if (pool.empty()) {
		// Quem saiu precisa falar de novo para voltar
		if (!leaving.empty())
			people_[leaving].active.reset();
		notice("Ninguém para sortear. O próximo a mandar um comando concorre.");
		return;
	}
	controller_ = pool[draw_number(pool.size())];
	note_draw(pool, controller_);
	control_end_ = clock() + settings_.control;
	turn_end_ = clock() + settings_.turn;
	notice("Sorteio entre " + plural(pool.size(), "pessoa: ", "pessoas: ") +
	       name(controller_) + " controla por " + seconds(settings_.control) + ".");
}

void Session::drop_person(std::string user)
{
	bool had_turn = settings_.mode == Mode::rotation && !queue_.empty() &&
			queue_.front() == user;
	auto p = people_.find(user);

	if (p != people_.end())
		p->second.active.reset();
	if (ballot_.retract_user(user))
		withdraw();
	std::erase(queue_, user);
	if (announced_ == user)
		announced_.clear();
	missed_.erase(user);
	if (had_turn)
		start_turn();
	if (!controller_.empty() && controller_ == user)
		draw_controller(user);
}

// ---- comandos "!" -------------------------------------------------------------

std::string Session::standings() const
{
	std::string list;
	int i = 0;

	for (const auto &o : tie_.empty() ? ballot_.ranking() : tie_) {
		++i;
		list += (i > 1 ? ", " : "") + std::to_string(i) + ". " + o.intent.label + " (" +
			std::to_string(o.voters.size()) + ")";
	}
	return list;
}

void Session::order(const Message &m, const std::string &text)
{
	auto space = text.find(' ');
	std::string rest = space == std::string::npos ? "" : trim(text.substr(space));
	Order order;

	// Um "!" desconhecido pode ser de outro robô do canal
	if (!parse_order(fold(text.substr(0, space)), order))
		return;

	const bool writes = order == Order::note || order == Order::name_place || order == Order::epitaph;

	if (m.role < settings_.role_for(order) ||
	    !may_speak(m, writes ? std::max(settings_.max_length, settings_.max_note + 12) : 0))
		return;
	try {
		run_order(order, m, rest);
	} catch (const FileError &e) {
		say(Output::Kind::log, e.what());
		notice("Não consegui gravar.");
	}
}

void Session::run_order(Order order, const Message &m, const std::string &rest)
{
	bool over = game().pending == ADV_OVER;
	const Millis repeat = m.role >= Role::moderator ? 0 : 5'000;

	switch (order) {
	case Order::help:
		if (once("ajuda", repeat))
			notice("Escreva o que fazer, em uma ou duas palavras: norte, pegar "
			       "lâmpada, olhar. !votos mostra a votação, !onde repete o texto e "
			       "!nota escreve no mapa.");
		break;
	case Order::votes:
		if (!once("votos", repeat))
			break;
		if (ballot_.empty() && tie_.empty())
			notice("Nenhum voto ainda.");
		else
			notice(standings() +
			       (round_end_ ? ". Faltam " + seconds(*round_end_ - clock()) + "." : "."));
		break;
	case Order::where:
		if (once("onde", repeat))
			game_text({ expedition_->last().text, {} });
		break;
	case Order::join:
		if (settings_.mode == Mode::rotation) {
			if (std::find(queue_.begin(), queue_.end(), m.user) != queue_.end())
				break;
			queue_.push_back(m.user);
			if (queue_.size() == 1)
				start_turn();
			else
				notice(name(m.user) + " entrou na fila, no lugar " +
				       std::to_string(queue_.size()) + ".");
		} else if (settings_.mode == Mode::lottery) {
			people_[m.user].active = clock();
			if (controller_.empty())
				draw_controller("");
		}
		break;
	case Order::leave:
		if (settings_.mode == Mode::rotation || settings_.mode == Mode::lottery)
			drop_person(m.user);
		break;
	case Order::queue: {
		std::string list;

		if (settings_.mode != Mode::rotation || !once("fila", repeat))
			break;
		for (std::size_t i = 0; i < queue_.size() && i < 10; ++i)
			list += (i ? ", " : "") + name(queue_[i]);
		if (queue_.size() > 10)
			list += " e mais " + std::to_string(queue_.size() - 10);
		notice(queue_.empty() ? "A fila está vazia. !entrar para jogar." : "Fila: " + list);
		break;
	}
	case Order::pause:
		if (paused_)
			break;
		paused_at_ = now_;
		paused_ = true;
		notice("Partida em pausa. !continuar retoma.");
		save_state();
		break;
	case Order::resume:
		if (!paused_)
			break;
		stopped_ += now_ - paused_at_;
		paused_ = false;
		notice("A partida continua.");
		save_state();
		if (std::exchange(stopped_by_error_, false))
			settle(false);
		break;
	case Order::veto:
		veto(rest);
		break;
	case Order::close:
		if (round_end_)
			resolve_round();
		break;
	case Order::save:
		expedition_->checkpoint();
		notice("Partida salva. Ela também é salva sozinha a cada ação.");
		break;
	case Order::block:
	case Order::unblock:
		block(m, (order == Order::block ? "+" : "-") + rest);
		break;
	case Order::forbid:
	case Order::allow: {
		auto word = Forbidden::word(rest, game().fixes);

		if (!word) {
			notice("Use uma palavra do jogo. Exemplo: !" +
			       std::string(name_of(order)) + " cantar");
			break;
		}
		std::erase_if(forbidden_, [&](const Forbidden &f) {
			return f.label() == word->label();
		});
		if (order == Order::forbid) {
			forbidden_.push_back(*word);
			for (const auto &o : ballot_.ranking())
				if (is_forbidden(o.intent))
					ballot_.remove_option(o.intent.key);
			withdraw();
		}
		notice("\"" + word->label() + "\" " +
		       (order == Order::forbid ? "está proibido." : "está permitido."));
		save_state();
		break;
	}
	case Order::mode: {
		Mode mode;

		if (!parse_mode(fold(rest), mode)) {
			notice("Modos: democracia, direto, rodízio, sorteio e streamer.");
			break;
		}
		set_mode(mode);
		save_state();
		break;
	}
	case Order::time: {
		auto s = number(rest);

		if (!s || *s < 1 || *s > 3600) {
			notice("Use os segundos da rodada, de 1 a 3600. Exemplo: !tempo 30");
			break;
		}
		settings_.round = *s * Millis{ 1000 };
		notice("As próximas votações duram " + seconds(settings_.round) + ".");
		save_state();
		break;
	}
	case Order::choose:
		choose(m, rest);
		break;
	case Order::force: {
		if (over || restart_vote_)
			break;

		auto intent = understand(rest, static_cast<adv_pending>(game().pending),
					 game().fixes);

		if (!intent || is_saving(*intent) ||
		    (intent->command.kind == ADV_PARSE_WORDS && !settings_.word_list)) {
			notice("Esse comando não serve agora.");
			break;
		}
		ballot_.clear();
		execute(*intent, "forcado", { m.user }, name(m.user));
		break;
	}
	case Order::undo: {
		auto n = rest.empty() ? std::optional<int>(1) : number(rest);

		if (!n || *n < 1) {
			notice("Diga quantas ações. Exemplo: !desfazer 2");
			break;
		}
		undo(static_cast<std::size_t>(*n), m.user);
		break;
	}
	case Order::restart:
		if (!over && (!restart_asked_ || clock() > *restart_asked_)) {
			restart_asked_ = clock() + settings_.confirm;
			notice("A expedição está em andamento. Para abandoná-la, repita !reiniciar "
			       "em até " + seconds(settings_.confirm) + ".");
			break;
		}
		restart();
		break;
	case Order::call_vote:
		if (!restart_vote_)
			ask_restart();
		break;
	case Order::confirm:
	case Order::refuse:
		if (confirm_end_) {
			answer_confirm(order == Order::confirm, m.user);
		} else if (restart_at_) {
			restart_at_.reset();
			if (order == Order::confirm)
				restart();
			else
				notice("Reinício cancelado. !reiniciar começa outra quando quiser.");
		}
		break;
	case Order::name_place:
	case Order::note:
	case Order::mark:
	case Order::unmark:
	case Order::remember:
	case Order::erase:
	case Order::sketch:
	case Order::link:
	case Order::cut:
	case Order::unite:
	case Order::separate:
	case Order::move:
	case Order::charting:
	case Order::aid:
		write_map(order, m, rest);
		break;
	case Order::achievements:
	case Order::recap:
	case Order::epitaph:
	case Order::approve:
	case Order::reject:
	case Order::relics:
	case Order::campaign:
	case Order::forget:
	case Order::hint:
	case Order::hints:
		remember_order(order, m, rest);
		break;
	}
}

void Session::veto(const std::string &rest)
{
	auto options = tie_.empty() ? ballot_.ranking() : tie_;
	const Ballot::Option *found = nullptr;

	if (options.empty() || restart_vote_) {
		notice("Não há votação de comandos para vetar.");
		return;
	}
	if (rest.empty()) {
		reset_round();
		notice("Votação cancelada.");
		return;
	}

	auto n = number(rest);
	auto intent = understand(rest, static_cast<adv_pending>(game().pending), game().fixes);

	for (std::size_t i = 0; i < options.size(); ++i)
		if (n ? *n == static_cast<int>(i + 1) : intent && options[i].intent.key == intent->key)
			found = &options[i];
	if (!found) {
		notice("Essa opção não está na votação.");
		return;
	}
	notice("Vetado: " + found->intent.label + ".");
	vetoed_.insert(found->intent.key);
	ballot_.remove_option(found->intent.key);
	if (fallback_ && fallback_->intent.key == found->intent.key)
		fallback_.reset();
	only_.erase(found->intent.key);
	std::erase_if(tie_, [&](const auto &o) { return o.intent.key == found->intent.key; });
	if (tie_end_ && tie_.size() == 1) {
		auto winner = tie_.front();

		finish(winner, "votacao");
		return;
	}
	withdraw();
}

void Session::choose(const Message &m, const std::string &rest)
{
	auto options = tie_.empty() ? ballot_.ranking() : tie_;
	auto n = number(rest);

	if (options.empty() || restart_vote_) {
		notice("Não há opções para escolher.");
		return;
	}
	if (!n || *n < 1 || *n > static_cast<int>(options.size())) {
		notice("Escolha um número: " + standings() + ".");
		return;
	}
	(void)m;
	finish(options[static_cast<std::size_t>(*n - 1)], "streamer");
}

// rest começa com "+" para bloquear, ou "-" para desbloquear
void Session::block(const Message &m, const std::string &rest)
{
	std::string who = trim(rest.substr(1));

	if (who.starts_with("@"))
		who.erase(0, 1);
	who = fold(who);
	if (rest[0] == '-') {
		for (const auto &[user, shown] : blocked_) {
			if (fold(shown) != who)
				continue;
			notice(shown + " pode participar de novo.");
			blocked_.erase(user);
			save_state();
			return;
		}
	} else {
		for (const auto &[user, p] : people_) {
			if (who.empty() || (fold(p.login) != who && fold(p.name) != who))
				continue;
			if (p.role >= m.role) {
				notice("Você não pode bloquear " + p.name + ".");
				return;
			}
			blocked_[user] = p.login.empty() ? p.name : p.login;
			notice(p.name + " não participa mais.");
			drop_person(user);
			erase_writings(user);
			save_state();
			return;
		}
	}
	notice("Não encontrei essa pessoa.");
}

} // namespace advent
