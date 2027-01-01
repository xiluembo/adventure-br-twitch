// Pequenos textos e números que a sessão usa em vários lugares.
#pragma once

#include <charconv>
#include <optional>
#include <string>

#include "advent/host/settings.hpp"
#include "advent/host/intent.hpp"
#include "advent/world.h"

namespace advent {

inline std::string trim(const std::string &s)
{
	auto from = s.find_first_not_of(" \t\r\n");

	return from == std::string::npos ? ""
					 : s.substr(from, s.find_last_not_of(" \t\r\n") - from + 1);
}

std::string clean_text(const std::string &s);
std::size_t letters(const std::string &s);

inline std::string seconds(Millis t)
{
	Millis s = (t + 999) / 1000;

	if (s >= 120 && s % 60 == 0)
		return std::to_string(s / 60) + " min";
	return std::to_string(s) + " s";
}

inline std::string plural(std::size_t n, const char *one, const char *many)
{
	return std::to_string(n) + " " + (n == 1 ? one : many);
}

inline std::optional<int> number(const std::string &s)
{
	int n = 0;
	auto [end, error] = std::from_chars(s.data(), s.data() + s.size(), n);

	if (s.empty() || error != std::errc() || end != s.data() + s.size())
		return std::nullopt;
	return n;
}

inline bool is_saving(const Intent &i)
{
	return i.command.verb == SUSPEND || i.command.verb == LOAD;
}

// Sem as quebras de linha
inline std::string one_line(const std::string &text)
{
	std::string out;

	for (char c : text) {
		if (c == '\n' || c == ' ') {
			if (!out.empty() && out.back() != ' ')
				out += ' ';
		} else {
			out += c;
		}
	}
	while (!out.empty() && out.back() == ' ')
		out.pop_back();
	return out;
}

} // namespace advent
