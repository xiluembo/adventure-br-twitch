#include "advent/host/folders.hpp"

#include <cstdlib>
#include <string>

namespace advent {

namespace fs = std::filesystem;

fs::path environment_path(const char *name)
{
#ifdef _WIN32
	std::wstring wide(name, name + std::char_traits<char>::length(name));
	const wchar_t *value = _wgetenv(wide.c_str());
#else
	const char *value = std::getenv(name);
#endif
	return value ? fs::path(value) : fs::path();
}

fs::path user_folder(const char *variable, const char *fallback)
{
#ifdef _WIN32
	(void)variable;
	(void)fallback;

	fs::path base = environment_path("LOCALAPPDATA");
#else
	fs::path base = environment_path(variable);

	if (base.empty() || base.is_relative())
		base = environment_path("HOME") / fallback;
#endif
	return base / "adventure-br";
}

fs::path default_expeditions()
{
	std::error_code error;

	if (fs::is_directory("expedicoes", error))
		return "expedicoes";
	return user_folder("XDG_DATA_HOME", ".local/share") / "expedicoes";
}

} // namespace advent
