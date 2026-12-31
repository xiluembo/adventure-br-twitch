#include "advent/hud/hud.hpp"

#include <algorithm>
#include <chrono>

namespace advent::hud {

using nlohmann::json;
using namespace std::chrono;

namespace {

constexpr std::size_t max_notices = 8, max_log = 60, max_voters = 5, max_queue = 8;

const char *name_of(View::Phase phase)
{
	switch (phase) {
	case View::Phase::playing: return "jogando";
	case View::Phase::question: return "pergunta";
	case View::Phase::confirming: return "confirmacao";
	case View::Phase::tie: return "empate";
	case View::Phase::restart_vote: return "reinicio";
	case View::Phase::over: return "fim";
	case View::Phase::paused: return "pausa";
	}
	return "";
}

const char *name_of_end(int end)
{
	switch (adv_end_class(end)) {
	case ADV_CLASS_GOOD: return "vitoria";
	case ADV_CLASS_BAD: return "ruim";
	case ADV_CLASS_NEUTRAL: return "desistencia";
	case ADV_CLASS_NONE: break;
	}
	return "";
}

void keep(std::deque<json> &list, json item, std::size_t limit)
{
	list.push_back(std::move(item));
	if (list.size() > limit)
		list.pop_front();
}

} // namespace

void Hud::publish(const History &history, json state, const json &aids)
{
	state.update(history.now().state());
	state["avisos"] = notices_;

	// O tempo que falta muda sozinho: só conta como novidade se o prazo mudou
	auto now = steady_clock::now();
	json compared = state;

	compared.erase("restam");
	if (state["restam"].is_number()) {
		auto end = now + milliseconds(state["restam"].get<std::int64_t>());

		if (end - end_ > milliseconds(250) || end_ - end > milliseconds(250))
			end_ = end;
		compared["prazo"] = end_.time_since_epoch().count();
	} else {
		compared["prazo"] = nullptr;
	}
	if (compared != last_) {
		last_ = std::move(compared);
		server_.publish("estado", state);
	}
	server_.publish("mapa", history.map());
	server_.publish("lembrancas", history.descriptions());
	server_.publish("auxilios", aids);

	// O que veio antes de abrir a página, ou de uma expedição anterior, não toca
	const int heard = history.heard();

	if (heard_ && heard < *heard_)
		heard_ = 0;
	server_.show(state, heard_ && heard > *heard_ ? history.now().sounds()
						      : std::vector<std::string>());
	heard_ = heard;
}

void Hud::update(const Session &session, const std::vector<Output> &said, bool running)
{
	View view = session.view();
	const adv_game &game = session.expedition().game();
	json state = { { "expedicao", view.expedition },
		       { "fase", name_of(view.phase) },
		       { "modo", advent::name_of(view.mode) },
		       { "vez", view.holder },
		       { "fila", json::array() },
		       { "votos", json::array() },
		       { "restam", nullptr },
		       { "parado", !running || view.phase == View::Phase::paused },
		       { "fim", game.pending == ADV_OVER ? json(name_of_end(game.end)) : json() } };

	for (const auto &out : said) {
		if (out.kind == Output::Kind::notice)
			keep(notices_, { { "n", ++numbered_ }, { "texto", out.text } }, max_notices);
		else if (out.kind == Output::Kind::log)
			keep(log_, out.text, max_log);
	}
	for (std::size_t i = 0; i < std::min(view.queue.size(), max_queue); ++i)
		state["fila"].push_back(view.queue[i]);
	for (auto &o : view.options) {
		if (o.voters.size() > max_voters)
			o.voters.resize(max_voters);
		state["votos"].push_back(
			{ { "acao", o.label }, { "votos", o.votes }, { "nomes", o.voters } });
	}
	if (view.left)
		state["restam"] = *view.left;
	publish(session.history(), std::move(state),
		session.history().aids().show(session.settings().aids, session.history().now().map(), game));

	server_.publish("painel",
			{ { "bloqueados", session.blocked() },
			  { "proibidas", session.forbidden() },
			  { "auxilios", session.settings().to_json()["auxilios"] },
			  { "rodada", session.settings().round / 1000 },
			  { "desfazer", session.expedition().undoable() },
			  { "registro", log_ } },
			true);
}

void Hud::show(const History &history, int expedition, bool over)
{
	publish(history, { { "expedicao", expedition },
		  { "fase", over ? "fim" : "jogando" },
		  { "modo", "reproducao" },
		  { "vez", "" },
		  { "fila", json::array() },
		  { "votos", json::array() },
		  { "restam", nullptr },
		  { "parado", false },
		  { "fim", nullptr } },
		json::object());
}

std::string Hud::greeting() const
{
	return "HUD para o OBS:  " + address() + "/hud\n" + //
	       "HUD vertical:    " + address() + "/hud?formato=vertical\n" + //
	       "Mapa:            " + address() + "/mapa\n" + //
	       "Só texto:        " + address() + "/texto\n" + //
	       "Painel:          " + address() + "/painel#" + server_.key() + "\n" + //
	       "O endereço do painel tem uma chave: não o mostre na transmissão.";
}

} // namespace advent::hud
