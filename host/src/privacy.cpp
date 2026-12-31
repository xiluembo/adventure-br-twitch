// A sessão: esquecer quem pediu, e quem já passou há tempo demais. O registro só cresce, menos
// aqui: o que identifica a pessoa sai de verdade do arquivo, e a partida continua a mesma.
#include <algorithm>

#include "advent/host/session.hpp"
#include "words.hpp"

namespace advent {

namespace fs = std::filesystem;
using nlohmann::json;

namespace {

using Aliases = std::map<std::string, std::string>; // de identificador para pseudônimo

const char *const nobody = "alguém";
const char *const alias_start = "anonimo-";

std::string text_of(const json &j, const char *key)
{
	return j.contains(key) && j[key].is_string() ? j[key].get<std::string>() : "";
}

// Troca os identificadores de uma linha. true se havia algum.
bool hide(json &line, const Aliases &to, bool erase_texts)
{
	const std::string type = text_of(line, "t"), what = text_of(line, "faz");
	bool found = false;
	auto swap = [&](json &value) {
		if (!value.is_string())
			return;
		if (auto a = to.find(value.get<std::string>()); a != to.end()) {
			value = a->second;
			found = true;
		}
	};

	for (const char *key : { "quem", "autor", "saiu", "entre" }) {
		if (!line.contains(key) || (type == "empate"))
			continue;
		if (line[key].is_array())
			for (json &item : line[key])
				swap(item);
		else
			swap(line[key]);
	}
	const bool wrote = found && ((type == "mapa" && (what == "nome" || what == "nota")) ||
				     (type == "vestigio" && what == "escreve"));

	if (wrote && erase_texts)
		line["texto"] = "…";
	if (type == "pessoa" && to.count(text_of(line, "id"))) {
		swap(line["id"]);
		line["nome"] = nobody;
	}
	for (const char *key : { "votos", "trocas" }) {
		if (!line.contains(key) || !line[key].is_object())
			continue;

		json renamed = json::object();

		for (const auto &[user, option] : line[key].items()) {
			auto a = to.find(user);

			found |= a != to.end();
			renamed[a == to.end() ? user : a->second] = option;
		}
		line[key] = std::move(renamed);
	}
	return found;
}

std::vector<json> read_lines(const fs::path &path)
{
	const std::string data = read_file(path);
	std::vector<json> lines;

	// Uma última linha pela metade seria descartada de qualquer jeito
	for (std::size_t from = 0, to; (to = data.find('\n', from)) != std::string::npos; from = to + 1) {
		lines.push_back(json::parse(data.begin() + static_cast<std::ptrdiff_t>(from),
					    data.begin() + static_cast<std::ptrdiff_t>(to), nullptr, false));
		if (!lines.back().is_object())
			throw JournalError(to_utf8(path) + ":" + std::to_string(lines.size()) +
					   ": linha estragada");
	}
	return lines;
}

void revise(const fs::path &path, const Aliases &to, bool erase_texts)
{
	std::vector<json> lines = read_lines(path);
	bool changed = false;
	std::string data;

	for (json &line : lines)
		changed |= hide(line, to, erase_texts);
	if (!changed)
		return;
	AppendFile::open(path, false); // recusa se outro programa estiver jogando nela
	if (erase_texts)
		for (const auto &[_, alias] : to)
			for (const char *type : { "mapa", "vestigio" })
				if (std::any_of(lines.begin(), lines.end(), [&, a = alias](const json &l) {
					    return text_of(l, "t") == type && text_of(l, "quem") == a;
				    }))
					lines.push_back({ { "t", type }, { "faz", "esquece" }, { "quem", alias } });
	for (const json &line : lines)
		data += line.dump(-1, ' ', false, json::error_handler_t::replace) + "\n";
	replace_file(path, data);
}

} // namespace

// !esquecer: a própria pessoa, ou o streamer por ela. Precisa ser repetido, porque não tem volta.
void Session::ask_forget(const Message &m, const std::string &rest)
{
	std::string user = m.user, who = name(m.user);

	if (!rest.empty() && m.role == Role::streamer) {
		std::string wanted = fold(rest.starts_with("@") ? rest.substr(1) : rest);

		user.clear();
		for (const auto &[id, p] : people_)
			if (fold(p.login) == wanted || fold(p.name) == wanted)
				user = id;
		if (user.empty())
			user = memory_->find_person(wanted);
		if (user.empty()) {
			notice("Não encontrei essa pessoa nesta campanha.");
			return;
		}
		who = clean_text(rest);
	}

	auto asked = forget_asked_.find(user);

	if (asked == forget_asked_.end() || now_ - asked->second > 60'000) {
		forget_asked_[user] = now_;
		notice(who + ": isto troca o nome por \"alguém\" em todas as expedições e apaga o que a "
			     "pessoa escreveu. Não tem volta. Repita !esquecer em até 60 s.");
		return;
	}
	forget_asked_.erase(asked);

	drop_person(user); // antes de soltar o arquivo: pode haver um sorteio a registrar
	forgetting_.push_back(user);
	save_state();
	forget();
	notice(forgetting_.empty() ? "Pronto. Se a pessoa falar de novo, volta a ser registrada."
				   : "Um dos registros não pôde ser mudado. Tento de novo quando o programa "
				     "abrir.");
}

void Session::forget()
{
	const int current = expedition_ ? expedition_->number() : 0;
	Aliases to;

	if (forgetting_.empty())
		return;
	for (const auto &user : forgetting_) {
		std::string alias = alias_start;

		for (int i = 0; i < 16; ++i)
			alias += "0123456789abcdef"[draw_number(16)];
		to[user] = alias;
		people_.erase(user);
		spoke_.erase(user);
		missed_.erase(user);
		answered_.erase("conquistas " + user);
		std::erase_if(written_, [&](const auto &w) { return text_of(w.second, "quem") == user; });
		for (auto &o : tie_)
			std::replace(o.voters.begin(), o.voters.end(), user, alias);
		if (fallback_)
			std::replace(fallback_->voters.begin(), fallback_->voters.end(), user, alias);
	}
	noted_.clear();
	expedition_.reset(); // solta o arquivo

	bool all = true;

	for (const Campaign &c : campaigns())
		for (int n : numbers_in(c.directory))
			try { // um arquivo com problema não protege os outros
				revise(expedition_file(c.directory, n), to, true);
			} catch (const std::exception &e) {
				all = false;
				say(Output::Kind::log, std::string("Ao esquecer uma pessoa: ") + e.what());
			}
	if (all)
		forgetting_.clear();
	save_state();
	if (current) { // a mesma partida, sem o nome
		Expedition::Recovery info;

		load_memory(current);
		expedition_ = Expedition::recover(path_of(current), options(current), info);
		if (!expedition_)
			throw JournalError("o registro da expedição sumiu");
	}
}

// dias_de_nomes: as expedições que acabaram há mais tempo ficam sem os nomes
void Session::forget_old_names()
{
	if (!settings_.keep_names_days || !hooks_.wall)
		return;

	const std::int64_t limit = hooks_.wall() - std::int64_t{ settings_.keep_names_days } * 86'400;

	for (const Campaign &c : campaigns()) {
		std::vector<int> numbers = numbers_in(c.directory);

		if (!numbers.empty()) // a última pode ser retomada
			numbers.pop_back();
		for (int n : numbers) {
			const fs::path path = expedition_file(c.directory, n);

			try {
				const std::vector<json> lines = read_lines(path);
				std::int64_t last = 0;
				Aliases to;

				for (const json &line : lines) {
					const std::string id = text_of(line, "id");

					last = std::max(last, line.value("hora", std::int64_t{ 0 }));
					if (text_of(line, "t") == "pessoa" && !id.starts_with(alias_start) &&
					    !to.count(id))
						to[id] = alias_start + std::to_string(n) + "-" +
							 std::to_string(to.size() + 1);
				}
				if (last && last < limit && !to.empty())
					revise(path, to, false);
			} catch (const std::exception &e) {
				say(Output::Kind::log, std::string("Ao tirar nomes antigos: ") + e.what());
			}
		}
	}
}

} // namespace advent
