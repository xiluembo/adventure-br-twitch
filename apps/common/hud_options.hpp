// As opções do HUD, iguais em todos os programas. Sem o HUD compilado, elas só avisam.
#pragma once

#include <cstdio>
#include <functional>
#include <memory>
#include <optional>
#include <stdexcept>
#include <string>

#include "advent/host/file.hpp"
#include "advent/host/session.hpp"

#define ADVENT_HUD_USAGE \
	"  --hud                  mostra o jogo em páginas para o OBS, e abre o painel\n" \
	"  --porta <n>            porta das páginas (padrão: 9134)\n" \
	"  --imagens <pasta>      suas imagens, em locais/, objetos/ e camadas/\n" \
	"  --sons <pasta>         seus sons\n" \
	"  --temas <pasta>        seus temas, em .css\n" \
	"  --web <pasta>          outra cópia das páginas\n" \
	"  --escutar 0.0.0.0      em um contêiner, atende de fora dele. Fora de um, não use\n"

#ifdef ADVENT_HAS_HUD
#include "advent/hud/hud.hpp"
#endif

namespace advent {

class HudOptions {
public:
	bool wanted = false;

	// Consome a opção em argv[i], se for do HUD
	bool read(int argc, char **argv, int &i)
	{
		std::string arg = argv[i];

		if (arg == "--hud") {
			wanted = true;
			return true;
		}
		if (arg != "--porta" && arg != "--imagens" && arg != "--sons" && arg != "--temas" &&
		    arg != "--web" && arg != "--escutar")
			return false;
		if (++i >= argc)
			throw std::runtime_error(arg + ": falta o valor");

		std::string value = argv[i];

		if (arg == "--imagens") {
			pictures_ = argv[i];
		} else if (arg == "--sons") {
			sounds_ = argv[i];
		} else if (arg == "--temas") {
			themes_ = argv[i];
		} else if (arg == "--web") {
			web_ = argv[i];
		} else if (arg == "--escutar") {
			if (value != "127.0.0.1" && value != "0.0.0.0")
				throw std::runtime_error("--escutar: use 127.0.0.1 ou 0.0.0.0");
			address_ = value;
		} else {
			if (value.empty() || value.size() > 5 ||
			    value.find_first_not_of("0123456789") != std::string::npos ||
			    std::stoi(value) > 65535)
				throw std::runtime_error("--porta: use um número de 0 a 65535");
			port_ = std::stoi(value);
		}
		return true;
	}

#ifdef ADVENT_HAS_HUD
	void open(const std::filesystem::path &directory, std::function<void(std::string)> command)
	{
		if (!wanted)
			return;

		hud::Options o = options(directory);

		o.command = std::move(command);
		hud_ = std::make_unique<hud::Hud>(std::move(o));
		std::printf("%s\n\n", hud_->greeting().c_str());
		std::fflush(stdout);
	}

	void update(const Session &session, const std::vector<Output> &said, bool running = true)
	{
		if (hud_)
			hud_->update(session, said, running);
	}

	hud::Hud *get() { return hud_.get(); }

	// Abre as páginas e fecha. "" se deu certo, e nada sem --hud.
	std::optional<std::string> problem(const std::filesystem::path &directory) const
	{
		if (!wanted)
			return std::nullopt;
		try {
			hud::Server server(options(directory));

			return "";
		} catch (const std::exception &e) {
			return e.what();
		}
	}
#else
	void open(const std::filesystem::path &, std::function<void(std::string)>)
	{
		if (wanted)
			throw std::runtime_error("compilado sem o HUD; use -DADVENT_BUILD_HUD=ON");
	}
	void update(const Session &, const std::vector<Output> &, bool = true) {}
	std::optional<std::string> problem(const std::filesystem::path &) const { return std::nullopt; }
#endif

private:
	int port_ = 9134;
	std::string address_ = "127.0.0.1";
	std::filesystem::path pictures_, sounds_, themes_, web_;
#ifdef ADVENT_HAS_HUD
	std::unique_ptr<hud::Hud> hud_;

	hud::Options options(const std::filesystem::path &directory) const
	{
		hud::Options o;

		o.port = port_;
		o.address = address_;
		o.web = web_;
		o.pictures = pictures_;
		o.sounds = sounds_;
		o.themes = themes_;
		o.directory = directory;
		return o;
	}
#endif
};

} // namespace advent
