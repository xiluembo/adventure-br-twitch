// A sessão: votação, desempate, reinício e volta.
#include "advent/host/session.hpp"

#include "words.hpp"

namespace advent {

using nlohmann::json;

namespace {

bool is_quit(const Intent &i) { return i.command.verb == QUIT; }

} // namespace

// ---- votação ------------------------------------------------------------------

void Session::reset_round()
{
	ballot_.clear();
	round_end_.reset();
	tie_.clear();
	tie_end_.reset();
	vetoed_.clear();
	only_.clear();
	fallback_.reset();
	quorum_warned_ = false;
	restart_vote_ = false;
}

void Session::reset_all()
{
	reset_round();
	confirm_end_.reset();
	restart_at_.reset();
	restart_asked_.reset();
}

Millis Session::round_length() const
{
	return game().pending == ADV_WAIT_YESNO && game().question == ADV_Q_RESURRECT
		       ? settings_.resurrect_round
		       : settings_.round;
}

// O prazo só começa no primeiro voto: sem votos, a partida espera
void Session::vote(const Message &m, const Intent &intent)
{
	if (vetoed_.count(intent.key) || (!only_.empty() && !only_.count(intent.key)))
		return;
	ballot_.cast(m.user, m.id, intent);
	if (!round_end_)
		round_end_ = clock() + round_length();
}

// Depois de tirar votos: se não sobrou nenhum, o prazo não corre
void Session::withdraw()
{
	if (ballot_.empty() && !restart_vote_ && only_.empty()) {
		round_end_.reset();
		quorum_warned_ = false;
	}
}

void Session::resolve_round()
{
	round_end_.reset();
	if (restart_vote_) {
		resolve_restart();
		return;
	}
	if (fallback_ && ballot_.empty()) {
		auto winner = *fallback_;

		notice("Ninguém votou no desempate. Vale a que chegou primeiro.");
		finish(winner, "votacao");
		return;
	}
	if (ballot_.empty())
		return;
	if (ballot_.total() < static_cast<std::size_t>(settings_.min_votes)) {
		if (!quorum_warned_)
			notice("Faltam votos: são precisos " +
			       std::to_string(settings_.min_votes) + ". A votação continua.");
		quorum_warned_ = true;
		round_end_ = clock() + round_length();
		return;
	}

	auto ranking = ballot_.ranking();

	for (std::size_t i = 0; i < ranking.size(); ++i) {
		if (!is_quit(ranking[i].intent) ||
		    ranking[i].voters.size() * 3 >= ballot_.total() * 2)
			continue;
		if (i == 0)
			notice("Desistir precisa de dois terços dos votos.");
		ranking.erase(ranking.begin() + static_cast<std::ptrdiff_t>(i));
		break;
	}
	if (ranking.empty()) {
		reset_round();
		return;
	}

	std::size_t tied = 1;

	while (tied < ranking.size() && ranking[tied].voters.size() == ranking[0].voters.size())
		++tied;
	if (tied == 1) {
		finish(ranking[0], "votacao");
		return;
	}
	ranking.resize(tied);
	resolve_tie(std::move(ranking));
}

void Session::resolve_tie(std::vector<Ballot::Option> tied)
{
	std::string list;

	json among = json::array();

	for (std::size_t i = 0; i < tied.size(); ++i) {
		list += (i ? ", " : "") + std::to_string(i + 1) + ". " + tied[i].intent.label;
		among.push_back(tied[i].intent.label);
	}
	note_safely("empate", { { "entre", among } });

	switch (settings_.tie) {
	case Tie::first:
		finish(tied[0], "votacao");
		break;
	case Tie::draw: {
		const auto &winner = tied[draw_number(tied.size())];

		note_draw(list, winner.intent.label);
		notice("Empate: " + list + ". Sorteado: " + winner.intent.label + ".");
		finish(winner, "desempate");
		break;
	}
	case Tie::streamer:
		tie_ = std::move(tied);
		tie_end_ = clock() + settings_.confirm;
		notice("Empate: " + list + ". O streamer decide com !escolher <número>.");
		break;
	case Tie::again:
		if (fallback_) { // já era o desempate
			finish(tied[0], "votacao");
			break;
		}
		ballot_.clear();
		for (const auto &o : tied)
			only_.insert(o.intent.key);
		fallback_ = tied[0];
		round_end_ = clock() + round_length();
		notice("Empate. Nova votação só entre: " + list + ".");
		break;
	case Tie::nothing:
		notice("Empate: " + list + ". Nada feito; votem de novo.");
		reset_round();
		break;
	}
}

void Session::finish(const Ballot::Option &winner, const std::string &origin)
{
	std::string credit = std::to_string(winner.voters.size()) + " de " +
			     plural(ballot_.total(), "voto", "votos");

	if (ballot_.empty()) // a votação original não existe mais
		credit = "desempate";
	else if (origin == "streamer")
		credit += ", escolha do streamer";
	execute(winner.intent, origin, winner.voters, credit);
}

// ---- reinício e volta ---------------------------------------------------------

void Session::ask_restart()
{
	reset_all();
	restart_vote_ = true;
	round_end_ = clock() + settings_.round;
	notice(std::string("Começar outra expedição? Votem \"sim\" ou \"não\", em ") +
	       seconds(settings_.round) + "." +
	       (game().pending == ADV_OVER ? "" : " A atual está em andamento: são precisos dois "
						  "terços de \"sim\"."));
}

void Session::resolve_restart()
{
	std::size_t yes = 0, total = ballot_.total();
	bool over = game().pending == ADV_OVER;

	for (const auto &o : ballot_.ranking())
		if (o.intent.line == "y")
			yes = o.voters.size();
	reset_round();
	if (total && (over ? yes * 2 > total : yes * 3 >= total * 2)) {
		notice("Outra expedição: " + std::to_string(yes) + " de " +
		       plural(total, "voto.", "votos."));
		restart();
		return;
	}
	notice(over ? "Ficamos por aqui. O streamer pode usar !reiniciar quando quiser."
		    : "A expedição continua.");
	if (!over)
		settle(false);
}

void Session::restart()
{
	reset_all();
	mark_end();
	try {
		begin_expedition(expedition_->number() + 1);
	} catch (const FileError &e) {
		say(Output::Kind::log, e.what());
		notice("Não consegui criar o registro da nova expedição.");
	}
}

void Session::undo(std::size_t count, const std::string &user)
{
	std::size_t done = expedition_->undo(count, { { "quem", json::array({ user }) } });

	if (!done) {
		notice("Não há o que desfazer.");
		return;
	}
	reset_all();
	notice("O streamer voltou " + plural(done, "ação.", "ações."));
	game_text(expedition_->last());
	settle(false);
}

} // namespace advent
