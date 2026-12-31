#include "advent/hud/look.hpp"

#include <stdexcept>

namespace advent::hud {

using nlohmann::json;

namespace {

// Em porcentagem da tela
json box(int x, int y, int width, int height)
{
	return { { "x", x }, { "y", y }, { "l", width }, { "a", height }, { "ver", true } };
}

[[noreturn]] void refuse(const std::string &what) { throw std::invalid_argument(what); }

double number(const json &j, const std::string &where, double low, double high)
{
	if (!j.is_number() || !(j.get<double>() >= low && j.get<double>() <= high))
		refuse(where + ": use um número de " + std::to_string(static_cast<int>(low)) +
		       " a " + std::to_string(static_cast<int>(high)));
	return j;
}

void check_box(json &to, const json &from, const std::string &where)
{
	if (!from.is_object())
		refuse(where + ": não é um quadro");
	for (const auto &[key, value] : from.items()) {
		std::string name = where + "." + key;

		if (key == "ver") {
			if (!value.is_boolean())
				refuse(name + ": use true ou false");
		} else if (key == "x" || key == "y") {
			number(value, name, 0, 100);
		} else if (key == "l" || key == "a") {
			number(value, name, 1, 100);
		} else {
			refuse(name + ": não existe");
		}
		to[key] = value;
	}
}

} // namespace

json default_look()
{
	return { { "tema", "noite" },
		 { "letra", 100 },
		 { "movimento", true },
		 { "nomes", true },
		 { "som", { { "efeitos", 70 }, { "ambiente", 40 }, { "musica", 25 } } },
		 { "horizontal",
		   { { "cena", box(0, 0, 100, 100) },
		     { "lugar", box(2, 3, 62, 8) },
		     { "situacao", box(2, 12, 62, 6) },
		     { "avisos", box(2, 45, 62, 15) },
		     { "texto", box(2, 62, 62, 35) },
		     { "mapa", box(66, 3, 32, 40) },
		     { "votos", box(66, 45, 32, 28) },
		     { "inventario", box(66, 75, 32, 22) },
		     { "notas", box(40, 19, 24, 18) },
		     { "legendas", box(2, 38, 40, 6) },
		     { "conquistas", box(2, 26, 36, 11) } } },
		 { "vertical",
		   { { "cena", box(0, 0, 100, 40) },
		     { "lugar", box(3, 2, 94, 5) },
		     { "situacao", box(3, 34, 94, 4) },
		     { "texto", box(3, 41, 94, 21) },
		     { "votos", box(3, 63, 45, 18) },
		     { "mapa", box(50, 63, 47, 18) },
		     { "inventario", box(3, 82, 45, 16) },
		     { "avisos", box(50, 82, 47, 16) },
		     { "notas", box(50, 19, 47, 14) },
		     { "legendas", box(3, 28, 46, 5) },
		     { "conquistas", box(3, 18, 46, 9) } } } };
}

json check_look(const json &wanted, const std::function<bool(const std::string &)> &has_theme)
{
	json look = default_look();

	if (!wanted.is_object())
		refuse("a aparência precisa ser um objeto");
	for (const auto &[key, value] : wanted.items()) {
		if (key == "tema") {
			if (!value.is_string() || !has_theme(value))
				refuse("tema: não existe " + value.dump());
			look[key] = value;
		} else if (key == "som") {
			if (!value.is_object())
				refuse("som: não é uma lista de volumes");
			for (const auto &[name, volume] : value.items()) {
				if (!look[key].contains(name))
					refuse("som." + name + ": não existe");
				look[key][name] = number(volume, "som." + name, 0, 100);
			}
		} else if (key == "letra") {
			look[key] = number(value, key, 50, 250);
		} else if (key == "movimento" || key == "nomes") {
			if (!value.is_boolean())
				refuse(key + ": use true ou false");
			look[key] = value;
		} else if (key == "horizontal" || key == "vertical") {
			if (!value.is_object())
				refuse(key + ": não é uma lista de quadros");
			for (const auto &[name, where] : value.items()) {
				if (!look[key].contains(name))
					refuse(key + "." + name + ": não existe");
				check_box(look[key][name], where, key + "." + name);
			}
		} else {
			refuse(key + ": não existe");
		}
	}
	return look;
}

} // namespace advent::hud
