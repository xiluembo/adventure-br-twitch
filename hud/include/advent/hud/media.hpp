// Imagens, sons e temas: o que vale para cada situação, pelos manifestos, e onde está cada
// arquivo. Só olha para o que já é público, então a mídia não conta nada que o texto não disse.
#pragma once

#include <filesystem>
#include <optional>
#include <string>
#include <vector>

#include <nlohmann/json.hpp>

namespace advent::hud {

class Media {
public:
	struct Folders {
		std::filesystem::path web; // com imagens/, sons/ e temas/
		std::filesystem::path pictures, sounds, themes; // do usuário, na frente; podem faltar
	};

	explicit Media(Folders folders);

	// Confere o disco. true se algum arquivo mudou, surgiu ou sumiu.
	bool refresh();

	// Por que um manifesto não vale; enquanto isso, fica o que valia antes. "" se está bem.
	const std::string &problem() const { return problem_; }

	// As imagens da cena, de baixo para cima. state é o do canal "estado".
	nlohmann::json scene(const nlohmann::json &state) const;

	// Os efeitos pedidos, e o ambiente e a música da situação
	nlohmann::json effects(const std::vector<std::string> &names) const;
	nlohmann::json background(const nlohmann::json &state) const;

	std::optional<std::filesystem::path> picture(const std::string &kind, const std::string &id) const;
	std::optional<std::filesystem::path> sound(const std::string &id) const;
	std::optional<std::filesystem::path> theme(const std::string &id) const;

	// Todos os temas, com o nome que está no comentário do começo do arquivo
	nlohmann::json themes() const;

private:
	Folders folders_;
	std::string seen_, problem_;
	nlohmann::json pictures_, sounds_;

	std::string look_at_disk() const;
	void load();
};

} // namespace advent::hud
