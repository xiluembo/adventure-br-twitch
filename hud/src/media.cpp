#include "advent/hud/media.hpp"

#include <algorithm>
#include <map>
#include <stdexcept>
#include <system_error>

#include "advent/host/file.hpp"
#include "advent/host/names.hpp"
#include "advent/host/scene.hpp"

namespace advent::hud {

namespace fs = std::filesystem;
using nlohmann::json;

namespace {

const std::vector<std::string> picture_types = { ".png", ".webp", ".jpg", ".jpeg", ".gif", ".svg" };
const std::vector<std::string> sound_types = { ".ogg", ".mp3", ".m4a", ".flac", ".wav" };
const std::vector<std::string> layers = { "fundo", "estado", "objetos", "escuridao" };
const std::vector<std::string> kinds = { "locais", "objetos", "camadas" };

[[noreturn]] void refuse(const std::string &what) { throw std::invalid_argument(what); }

template <class T> bool in(const std::vector<T> &list, const T &item)
{
	return std::find(list.begin(), list.end(), item) != list.end();
}

// Nada de barras nem pontos: um nome não sai da pasta dele
bool plain(const std::string &id)
{
	return !id.empty() && id.size() < 80 &&
	       id.find_first_not_of("abcdefghijklmnopqrstuvwxyz0123456789-") == std::string::npos;
}

std::optional<fs::path> find_file(const fs::path &folder, const std::string &id,
				  const std::vector<std::string> &types)
{
	std::error_code error;

	if (folder.empty() || !plain(id))
		return std::nullopt;
	for (const auto &type : types)
		if (fs::is_regular_file(folder / (id + type), error))
			return folder / (id + type);
	return std::nullopt;
}

// ---- conferência dos manifestos -----------------------------------------------

void check_when(const json &when, const std::string &where)
{
	if (!when.is_object())
		refuse(where + ": \"quando\" não é um objeto");
	for (const auto &[key, value] : when.items()) {
		const std::string name = where + ".quando." + key;

		if (key == "fechando" || key == "anoes" || key == "fim") {
			if (!value.is_boolean())
				refuse(name + ": use true ou false");
			continue;
		}
		if (key != "lugar" && key != "objetos" && key != "maos" && key != "lampada")
			refuse(name + ": não existe");
		if (!value.is_array() || value.empty())
			refuse(name + ": use uma lista");
		for (const auto &id : value) {
			static const std::vector<std::string> lamps = { "ausente", "apagada", "acesa",
									"fraca", "gasta" };
			bool known = id.is_string() &&
				     (key == "lampada" ? in(lamps, id.get<std::string>())
						       : known_picture(key == "lugar" ? "locais" : "objetos", id));

			if (!known)
				refuse(name + ": não conheço " + id.dump());
		}
	}
}

void check_keys(const json &rule, const std::vector<std::string> &allowed, const std::string &where)
{
	if (!rule.is_object())
		refuse(where + ": não é um objeto");
	for (const auto &[key, value] : rule.items()) {
		if (!in(allowed, key))
			refuse(where + "." + key + ": não existe");
		if (key == "quando")
			check_when(value, where);
		if ((key == "arquivo" || key == "legenda") && !value.is_string())
			refuse(where + "." + key + ": use um texto");
	}
}

json check_pictures(const json &m)
{
	int i = 0;

	if (!m.is_object() || m.size() != 1 || !m.contains("camadas") || !m["camadas"].is_array())
		refuse("use {\"camadas\": [...]}");
	for (const auto &rule : m["camadas"]) {
		const std::string where = "camadas[" + std::to_string(i++) + "]";

		check_keys(rule, { "camada", "arquivo", "x", "y", "l", "opacidade", "quando" }, where);
		if (!rule.contains("camada") || !rule["camada"].is_string() || !in(layers, rule["camada"].get<std::string>()))
			refuse(where + ".camada: use fundo, estado, objetos ou escuridao");
		if (!rule.contains("arquivo"))
			refuse(where + ": falta \"arquivo\"");

		const std::string file = rule["arquivo"];
		const auto slash = file.find('/');
		const std::string id = slash == std::string::npos ? "" : file.substr(slash + 1);

		if (!in(kinds, file.substr(0, slash)) || (id != "{lugar}" && !plain(id)))
			refuse(where + ".arquivo: use locais/, objetos/ ou camadas/ e o nome, sem .png");
		for (const char *key : { "x", "y", "l", "opacidade" })
			if (rule.contains(key) && (!rule[key].is_number_integer() || rule[key] < 0 || rule[key] > 100))
				refuse(where + "." + key + ": use um número inteiro de 0 a 100");
	}
	return m;
}

json check_sounds(const json &m)
{
	if (!m.is_object())
		refuse("não é um objeto");
	for (const auto &[part, rules] : m.items()) {
		int i = 0;

		if (part == "efeitos") {
			if (!rules.is_object())
				refuse(part + ": não é um objeto");
			for (const auto &[name, rule] : rules.items()) {
				if (!in(Scene::all_sounds(), name))
					refuse(part + "." + name + ": o jogo não tem esse efeito");
				check_keys(rule, { "arquivo", "legenda" }, part + "." + name);
			}
		} else if (part == "ambientes" || part == "musicas") {
			if (!rules.is_array())
				refuse(part + ": não é uma lista");
			for (const auto &rule : rules)
				check_keys(rule, { "arquivo", "legenda", "quando" },
					   part + "[" + std::to_string(i++) + "]");
		} else {
			refuse(part + ": use efeitos, ambientes ou musicas");
		}
	}
	return m;
}

// ---- situação -----------------------------------------------------------------

bool shows(const json &list, const json &wanted)
{
	return std::any_of(list.begin(), list.end(), [&](const json &thing) {
		return std::find(wanted.begin(), wanted.end(), thing["id"]) != wanted.end();
	});
}

// Todas as condições precisam valer; em uma lista, basta um item
bool applies(const json &rule, const json &state)
{
	if (!rule.contains("quando"))
		return true;
	for (const auto &[key, value] : rule["quando"].items()) {
		bool ok = key == "fechando" ? state["fechando"] == value
			  : key == "anoes"  ? (state["anoes"] > 0) == value.get<bool>()
			  : key == "fim"    ? !state["fim"].is_null() == value.get<bool>()
			  : key == "objetos" ? shows(state["objetos"], value)
			  : key == "maos"    ? shows(state["inventario"], value)
			  : key == "lugar"
				  ? !state["lugar"].is_null() &&
					    std::find(value.begin(), value.end(), state["lugar"]["id"]) != value.end()
				  : std::find(value.begin(), value.end(), state["lampada"]) != value.end();

		if (!ok)
			return false;
	}
	return true;
}

} // namespace

Media::Media(Folders folders) : folders_(std::move(folders))
{
	refresh();
	if (pictures_.is_null() || sounds_.is_null())
		throw std::runtime_error(problem_);
}

std::string Media::look_at_disk() const
{
	const fs::path web = folders_.web;
	std::vector<fs::path> places = { web / "sons", web / "temas", folders_.sounds, folders_.themes };
	std::map<std::string, std::string> files;
	std::string all;

	for (const auto &pictures : { web / "imagens", folders_.pictures }) {
		if (pictures.empty())
			continue;
		places.push_back(pictures);
		for (const auto &kind : kinds)
			places.push_back(pictures / kind);
	}
	for (const auto &folder : places) {
		std::error_code error;

		if (folder.empty())
			continue;
		for (fs::directory_iterator f(folder, error), end; !error && f != end; f.increment(error)) {
			std::error_code gone; // pode sumir enquanto se olha

			if (!f->is_regular_file(gone))
				continue;
			files[to_utf8(f->path())] =
				std::to_string(f->file_size(gone)) + " " +
				std::to_string(f->last_write_time(gone).time_since_epoch().count());
		}
	}
	for (const auto &[name, state] : files)
		all += name + " " + state + "\n";
	return all;
}

bool Media::refresh()
{
	std::string now = look_at_disk();

	if (now == seen_)
		return false;
	seen_ = std::move(now);
	load();
	return true;
}

void Media::load()
{
	auto read = [&](const fs::path &own, const fs::path &usual, json (*check)(const json &),
			json &kept) {
		std::error_code error;
		fs::path path = !own.empty() && fs::is_regular_file(own / "manifest.json", error)
					? own / "manifest.json"
					: usual / "manifest.json";

		try {
			kept = check(json::parse(read_file(path)));
		} catch (const json::parse_error &e) {
			problem_ = to_utf8(path) + ": não é JSON, perto da posição " + std::to_string(e.byte);
		} catch (const std::exception &e) {
			problem_ = to_utf8(path) + ": " + e.what();
		}
	};

	problem_.clear();
	read(folders_.pictures, folders_.web / "imagens", check_pictures, pictures_);
	read(folders_.sounds, folders_.web / "sons", check_sounds, sounds_);
}

json Media::scene(const json &state) const
{
	json out = json::array();
	const std::string place = state["lugar"].is_null() ? "" : state["lugar"]["id"].get<std::string>();

	for (const auto &layer : layers) {
		for (const auto &rule : pictures_["camadas"]) {
			if (rule["camada"] != layer || !applies(rule, state))
				continue;

			std::string file = rule["arquivo"];
			const auto slash = file.find('/');
			std::string id = file.substr(slash + 1);

			if (id == "{lugar}")
				id = place;
			if (id.empty() || !picture(file.substr(0, slash), id))
				continue;
			out.push_back({ { "camada", layer },
					{ "arquivo", file.substr(0, slash + 1) + id },
					{ "x", rule.value("x", 50) },
					{ "y", rule.value("y", 50) },
					{ "l", rule.value("l", 100) },
					{ "opacidade", rule.value("opacidade", 100) } });
			if (layer == "fundo")
				break; // um só: as variantes vêm antes da imagem comum
		}
	}
	return out;
}

namespace {

json sound_json(const Media &media, const json &rule)
{
	std::string file = rule.value("arquivo", "");

	return { { "som", media.sound(file) ? file : "" }, { "legenda", rule.value("legenda", "") } };
}

} // namespace

json Media::effects(const std::vector<std::string> &names) const
{
	json out = json::array();

	for (const auto &name : names)
		if (sounds_.contains("efeitos") && sounds_["efeitos"].contains(name))
			out.push_back(sound_json(*this, sounds_["efeitos"][name]));
	return out;
}

json Media::background(const json &state) const
{
	json out = { { "ambiente", nullptr }, { "musica", nullptr } };

	for (const auto &[part, name] : { std::pair("ambientes", "ambiente"), std::pair("musicas", "musica") }) {
		if (!sounds_.contains(part))
			continue;
		for (const auto &rule : sounds_[part]) {
			if (applies(rule, state)) {
				out[name] = sound_json(*this, rule);
				break;
			}
		}
	}
	return out;
}

std::optional<fs::path> Media::picture(const std::string &kind, const std::string &id) const
{
	if (!in(kinds, kind))
		return std::nullopt;
	if (!folders_.pictures.empty())
		if (auto own = find_file(folders_.pictures / kind, id, picture_types))
			return own;
	return find_file(folders_.web / "imagens" / kind, id, picture_types);
}

std::optional<fs::path> Media::sound(const std::string &id) const
{
	if (auto own = find_file(folders_.sounds, id, sound_types))
		return own;
	return find_file(folders_.web / "sons", id, sound_types);
}

std::optional<fs::path> Media::theme(const std::string &id) const
{
	if (auto own = find_file(folders_.themes, id, { ".css" }))
		return own;
	return find_file(folders_.web / "temas", id, { ".css" });
}

json Media::themes() const
{
	std::map<std::string, std::string> found;
	json out = json::array();

	for (const auto &folder : { folders_.web / "temas", folders_.themes }) {
		std::error_code error;

		if (folder.empty())
			continue;
		for (fs::directory_iterator f(folder, error), end; !error && f != end; f.increment(error)) {
			const std::string id = to_utf8(f->path().stem());

			if (f->path().extension() != ".css" || !plain(id))
				continue;

			std::string css, title = id;

			try {
				css = read_file(f->path());
			} catch (const FileError &) {
				continue;
			}
			if (css.starts_with("/*"))
				if (auto close = css.find("*/"); close != std::string::npos && close < 80)
					title = css.substr(2, close - 2);
			title.erase(0, title.find_first_not_of(" \t"));
			title.erase(title.find_last_not_of(" \t") + 1);
			found[id] = title;
		}
	}
	for (const auto &[id, title] : found)
		out.push_back({ { "id", id }, { "nome", title } });
	return out;
}

} // namespace advent::hud
