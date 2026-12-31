// A sessão: o chat escrevendo no mapa. Nada daqui chega ao jogo nem gasta turno.
#include <algorithm>

#include "advent/host/names.hpp"
#include "advent/host/session.hpp"
#include "words.hpp"

namespace advent {

using nlohmann::json;

// O que vai para a tela não pode ter controles, nem marcas invisíveis que invertem ou
// escondem o texto, e fica em uma linha
std::string clean_text(const std::string &s)
{
	std::string out;

	for (std::size_t i = 0; i < s.size();) {
		const auto c = static_cast<unsigned char>(s[i]);
		std::size_t n = c < 0x80 ? 1 : c >= 0xf0 ? 4 : c >= 0xe0 ? 3 : c >= 0xc0 ? 2 : 0;
		unsigned code = n == 1 ? c : n ? c & (0x7fu >> n) : 0;
		bool whole = n && i + n <= s.size();

		for (std::size_t k = 1; whole && k < n; ++k) {
			const auto d = static_cast<unsigned char>(s[i + k]);

			whole = (d & 0xc0) == 0x80;
			code = code << 6 | (d & 0x3f);
		}
		if (!whole) {
			++i;
			continue;
		}

		const bool hidden = (code >= 0x7f && code < 0xa0) || code == 0xad || code == 0x61c ||
				    (code >= 0x200b && code <= 0x200f) ||
				    (code >= 0x2028 && code <= 0x202e) ||
				    (code >= 0x2060 && code <= 0x206f) || code == 0xfeff ||
				    (code >= 0xe0000 && code <= 0xe007f) ||
				    (code >= 0x300 && code < 0x370); // acentos soltos, que se empilham

		if (code <= 32) {
			if (!out.empty() && out.back() != ' ')
				out += ' ';
		} else if (!hidden) {
			out.append(s, i, n);
		}
		i += n;
	}
	return trim(out);
}

std::size_t letters(const std::string &s)
{
	return static_cast<std::size_t>(std::count_if(
		s.begin(), s.end(), [](unsigned char c) { return (c & 0xc0) != 0x80; }));
}

namespace {

// Os nomes da configuração não têm acento
std::string spoken(const std::string &name)
{
	return name == "automatico" ? "automático" : name == "saidas" ? "saídas" : name;
}

constexpr int max_title = 28;
constexpr std::size_t max_remembered = 200; // mensagens que ainda se podem apagar

// Tira a primeira palavra de rest
std::string next_word(std::string &rest)
{
	auto space = rest.find(' ');
	std::string word = rest.substr(0, space);

	rest = space == std::string::npos ? "" : trim(rest.substr(space));
	return word;
}

} // namespace

// "@5 " no começo escolhe outro lugar do mapa; sem isso, é o de agora. 0 se não há.
int Session::place_in(std::string &rest) const
{
	const Map &map = history_.now().map();

	if (!rest.starts_with("@"))
		return map.current();

	auto n = number(next_word(rest).substr(1));

	return n ? map.resolve(*n) : 0;
}

// Grava, e só então muda o mapa. false, com um aviso, se não valer.
bool Session::draw(const Message &m, json change)
{
	std::string why = history_.chart().refuse(change, history_.now().map());

	if (!why.empty()) {
		if (m.role >= Role::moderator || once("mapa: " + why, 5'000))
			notice(why);
		return false;
	}
	change["quem"] = m.user;
	introduce(m.user);
	expedition_->note("mapa", change);
	return true;
}

// Um nome ou uma nota. "" se não puder aparecer.
std::string Session::presentable(const Message &m, const std::string &text, int limit)
{
	const std::string clean = clean_text(text), folded = fold(clean);
	const Millis repeat = m.role >= Role::moderator ? 0 : 5'000;

	if (clean.empty())
		return "";
	if (letters(clean) > static_cast<std::size_t>(limit)) {
		if (once("texto comprido", repeat))
			notice("Use até " + std::to_string(limit) + " letras.");
		return "";
	}
	bool link = folded.find("://") != std::string::npos || folded.find("www.") != std::string::npos;

	if (link || std::any_of(settings_.banned_text.begin(), settings_.banned_text.end(),
				[&](const auto &w) { return folded.find(fold(w)) != std::string::npos; })) {
		if (once("texto vetado", repeat))
			notice("Esse texto não pode aparecer.");
		return "";
	}
	return clean;
}

void Session::write_map(Order order, const Message &m, std::string rest)
{
	const bool moderator = m.role >= Role::moderator;
	const Millis repeat = moderator ? 0 : 5'000;
	const Map &map = history_.now().map();
	const Chart &chart = history_.chart();
	auto word_of = [&](const std::string &text) -> std::string {
		auto intent = understand(text, ADV_WAIT_COMMAND, game().fixes);

		return intent && intent->command.motion && !intent->command.verb ? intent->label : "";
	};
	auto say_once = [&](const std::string &text) {
		if (once(text, repeat))
			notice(text);
	};
	auto confirm = [&](const std::string &text) { // o mapa já mostra: no chat, sem repetir muito
		if (once("mapa mudou", repeat))
			notice(text);
	};

	if (order == Order::charting) {
		if (rest.empty())
			notice("O mapa está no modo " + spoken(name_of(settings_.charting)) + ".");
		else if (draw(m, { { "faz", "modo" }, { "modo", fold(rest) } })) {
			settings_.charting = chart.charting();
			notice("Mapa no modo " + spoken(name_of(settings_.charting)) + ".");
			save_state();
		}
		return;
	}
	if (order == Order::aid) {
		Aid aid;

		if (!parse_aid(fold(rest), aid)) {
			notice("Auxílios: valores, salas e saídas. Repetir desliga.");
			return;
		}

		const bool on = settings_.aids.insert(aid).second;

		if (!on)
			settings_.aids.erase(aid);
		expedition_->note("auxilio", { { "qual", name_of(aid) }, { "ligado", on } });
		notice("Auxílio \"" + spoken(name_of(aid)) + "\" " + (on ? "ligado." : "desligado."));
		save_state();
		return;
	}
	if (order == Order::remember) {
		remember_place(m, rest);
		return;
	}
	if (order == Order::erase && rest.starts_with("#"))
		rest.erase(0, 1);
	if (order == Order::erase && number(rest)) {
		const int note = *number(rest);
		const std::string author = chart.author_of_note(note);

		if (!moderator && !author.empty() && author != m.user)
			say_once("Só quem escreveu ou um moderador apaga essa nota.");
		else if (draw(m, { { "faz", "apaga" }, { "nota", note } }))
			confirm("Nota " + std::to_string(note) + " apagada.");
		return;
	}

	const int place = place_in(rest);

	if (!place) {
		say_once("Não há lugar com esse número no mapa.");
		return;
	}
	switch (order) {
	case Order::name_place: {
		const std::string author = chart.author_of_title(place, map);

		if (rest.empty()) {
			say_once("Aqui é o " + history_.label(place) + ". Para mudar: !nome Sala do Eco");
			break;
		}
		if (!moderator && !author.empty() && author != m.user) {
			say_once("Este lugar já tem nome. Só quem deu ou um moderador muda.");
			break;
		}

		std::string text = presentable(m, rest, max_title);

		if (!text.empty() && draw(m, { { "faz", "nome" }, { "lugar", place }, { "texto", text } })) {
			remember_message(m, { { "faz", "apaga_nome" }, { "lugar", place } });
			confirm("No mapa: " + history_.label(place) + ".");
		}
		break;
	}
	case Order::note: {
		if (rest.empty()) {
			say_once("Escreva a nota. Exemplo: !nota o machado ficou aqui");
			break;
		}

		std::string text = presentable(m, rest, settings_.max_note);

		if (!text.empty() && draw(m, { { "faz", "nota" }, { "lugar", place }, { "texto", text } })) {
			remember_message(m, { { "faz", "apaga" }, { "nota", chart.last_note() } });
			confirm("Nota " + std::to_string(chart.last_note()) + " em: " + history_.label(place) + ".");
		}
		break;
	}
	case Order::mark:
	case Order::unmark: {
		std::string mark = fold(rest);

		if (mark == "voltar aqui")
			mark = "voltar";
		if (draw(m, { { "faz", order == Order::mark ? "marca" : "desmarca" },
			      { "lugar", place },
			      { "marca", mark } }))
			confirm((order == Order::mark ? "Marcado: " : "Desmarcado: ") +
				history_.label(place) + ".");
		break;
	}
	case Order::erase: // a nota já foi tratada
		if (fold(rest) != "nome") {
			say_once("Use !apagar <número da nota> ou !apagar nome.");
		} else if (!moderator && !chart.title(place, map).empty() &&
			   chart.author_of_title(place, map) != m.user) {
			say_once("Só quem deu o nome ou um moderador apaga.");
		} else if (draw(m, { { "faz", "apaga_nome" }, { "lugar", place } })) {
			confirm("Nome apagado.");
		}
		break;
	case Order::sketch:
		if (draw(m, { { "faz", "desenha" }, { "lugar", place } }))
			confirm("No mapa: " + history_.label(place) + ".");
		break;
	case Order::link: {
		if (rest.empty()) { // o caminho por onde acabaram de vir
			auto [from, word] = map.last_step();

			if (!from)
				say_once("Não foi por um caminho que vocês chegaram aqui.");
			else if (draw(m, { { "faz", "liga" },
					   { "de", from },
					   { "para", map.current() },
					   { "palavra", word } }))
				confirm("No mapa: " + word + " leva a " + history_.label(map.current()) + ".");
			break;
		}

		auto space = rest.rfind(' ');
		std::string target = space == std::string::npos ? "" : rest.substr(space + 1);

		if (target.starts_with("@"))
			target.erase(0, 1);

		auto to = number(target);
		std::string word = space == std::string::npos ? "" : word_of(rest.substr(0, space));

		if (!to || word.empty()) {
			say_once("Use !ligar <direção> <número do lugar>. Exemplo: !ligar norte 7");
			break;
		}
		if (draw(m, { { "faz", "liga" }, { "de", place }, { "para", *to }, { "palavra", word } }))
			confirm("No mapa: de " + history_.label(place) + ", " + word + " leva a " +
				history_.label(*to) + ".");
		break;
	}
	case Order::cut: {
		std::string word = word_of(rest);

		if (word.empty())
			notice("Diga a direção. Exemplo: !cortar norte");
		else if (draw(m, { { "faz", "corta" }, { "de", place }, { "palavra", word } }))
			notice("Tirei do mapa: " + word + ", a partir de " + history_.label(place) + ".");
		break;
	}
	case Order::unite: {
		if (rest.starts_with("@"))
			rest.erase(0, 1);

		auto other = number(rest);

		if (!other)
			say_once("Diga com qual lugar é o mesmo. Exemplo: !unir 4");
		else if (draw(m, { { "faz", "une" }, { "lugar", place }, { "com", *other } }))
			confirm("No mapa, agora é um lugar só: " + history_.label(place) + ".");
		break;
	}
	case Order::separate:
		if (draw(m, { { "faz", "separa" }, { "lugar", place } }))
			notice("Separado: " + history_.label(place) + ".");
		break;
	case Order::move: {
		const std::string first = next_word(rest);
		auto x = number(first), y = number(rest);

		if (!x || !y)
			notice("Use !mover @<lugar> <coluna> <linha>. O painel faz isso arrastando.");
		else
			draw(m, { { "faz", "move" }, { "lugar", place }, { "x", *x }, { "y", *y } });
		break;
	}
	default:
		break;
	}
}

// !lembrar, !lembrar 4 ou !lembrar sala da pepita: o texto que o jogo já mostrou, e as notas
void Session::remember_place(const Message &m, std::string rest)
{
	const Map &map = history_.now().map();
	const Chart &chart = history_.chart();
	int place = 0;

	if (!once("lembrar", m.role >= Role::moderator ? 0 : 5'000))
		return;
	if (rest.starts_with("@"))
		rest.erase(0, 1);
	if (rest.empty()) {
		place = map.current();
	} else if (auto n = number(rest)) {
		place = map.resolve(*n);
	} else {
		const std::string wanted = fold(rest);
		int best = 0;

		// O nome inteiro ganha do pedaço, e o dado por vocês ganha do outro
		for (const auto &p : map.places()) {
			const std::string title = fold(chart.title(p.id, map)),
					  usual = fold(place_name(p.look)->title);
			const int score = title == wanted                               ? 4
					  : usual == wanted                             ? 3
					  : title.find(wanted) != std::string::npos ? 2
					  : usual.find(wanted) != std::string::npos ? 1
										    : 0;

			if (score > best) {
				best = score;
				place = p.id;
			}
		}
	}
	if (!place) {
		notice("Não encontrei esse lugar no mapa.");
		return;
	}

	std::string text = history_.now().description(map.find(place)->look), notes;

	for (const auto &note : chart.notes(place, map))
		notes += (notes.empty() ? " Notas: " : "; ") + note;
	notice("Lembrança do " + history_.label(place) + ": " +
	       (text.empty() ? "estava escuro demais para ver." : text) + notes);
}

// ---- moderação ----------------------------------------------------------------

void Session::remember_message(const Message &m, json undo)
{
	undo["quem"] = m.user;
	written_.push_back({ m.id, std::move(undo) });
	if (written_.size() > max_remembered)
		written_.pop_front();
}

// A mensagem que escreveu no mapa foi apagada do chat
void Session::unwrite(const std::string &message)
{
	if (auto c = carved_.find(message); c != carved_.end()) {
		bury(c->second.first, c->second.second);
		carved_.erase(c);
	}
	for (auto w = written_.begin(); w != written_.end(); ++w) {
		if (w->first != message)
			continue;

		const json undo = w->second;
		const Map &map = history_.now().map();
		const std::string author =
			undo["faz"] == "apaga" ? history_.chart().author_of_note(undo["nota"])
					       : history_.chart().author_of_title(undo["lugar"], map);

		written_.erase(w);
		if (author == undo["quem"].get<std::string>()) // ou outra pessoa já trocou
			note_safely("mapa", undo);
		return;
	}
}

// Tudo o que alguém escreveu sai do mapa e das paredes
void Session::erase_writings(const std::string &user)
{
	const json change = { { "faz", "esquece" }, { "quem", user } };
	Chart after = history_.chart();
	const Map &map = history_.now().map();
	std::map<std::string, std::string> none;
	const json before = after.draw(map, none);

	after.apply(change, map);
	if (after.draw(map, none) != before)
		note_safely("mapa", change);
	if (memory_->wrote_relics(user))
		note_safely("vestigio", change);
}

void Session::note_safely(const std::string &type, const json &data)
{
	try {
		expedition_->note(type, data);
	} catch (const FileError &e) {
		say(Output::Kind::log, e.what());
	}
}

// O modo do mapa é da sessão, e cada expedição começa com ele
void Session::settle_charting()
{
	if (history_.chart().charting() != settings_.charting)
		note_safely("mapa", { { "faz", "modo" }, { "modo", name_of(settings_.charting) } });
}

} // namespace advent
