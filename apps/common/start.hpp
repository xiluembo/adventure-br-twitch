// O começo igual dos programas com sessão: onde ficam as expedições, e a configuração
#pragma once

#include <cstdio>
#include <string>

#include "advent/host/file.hpp"
#include "advent/host/folders.hpp"
#include "advent/host/settings.hpp"

namespace advent {

// Com o caminho no erro: quem editou o arquivo precisa saber qual é
inline Settings read_settings(const std::filesystem::path &path)
{
	try {
		return Settings::from_json(nlohmann::json::parse(read_file(path), nullptr, true, true));
	} catch (const nlohmann::json::exception &e) {
		throw SettingsError(to_utf8(path) + ": não é um JSON válido. " + e.what());
	} catch (const SettingsError &e) {
		throw SettingsError(to_utf8(path) + ": " + e.what());
	}
}

// given: o arquivo de --config. Sem ele, configuracao.json na pasta das expedições, se houver.
inline Settings find_settings(const std::filesystem::path &given, const std::filesystem::path &directory)
{
	const std::filesystem::path usual = directory / "configuracao.json";
	std::error_code error;

	if (!given.empty())
		return read_settings(given);
	return std::filesystem::exists(usual, error) ? read_settings(usual) : Settings();
}

// Quem não escolheu a pasta precisa saber onde ela está
inline std::filesystem::path find_directory(const std::filesystem::path &given)
{
	if (!given.empty())
		return given;

	const std::filesystem::path usual = default_expeditions();

	std::printf("Expedições em: %s\n\n", to_utf8(std::filesystem::absolute(usual)).c_str());
	std::fflush(stdout);
	return usual;
}

} // namespace advent
