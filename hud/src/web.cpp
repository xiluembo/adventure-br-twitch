// Onde estão as páginas
#include "advent/hud/server.hpp"

#ifdef _WIN32
#include <windows.h>
#endif

namespace advent::hud {

namespace fs = std::filesystem;

namespace {

fs::path program()
{
#ifdef _WIN32
	std::wstring name(32768, L'\0');

	name.resize(GetModuleFileNameW(nullptr, name.data(), static_cast<DWORD>(name.size())));
	return name;
#else
	std::error_code error;

	return fs::read_symlink("/proc/self/exe", error);
#endif
}

} // namespace

fs::path find_web()
{
	fs::path here = program().parent_path();
	std::error_code error;

	for (const fs::path &path :
	     { here / ".." / ADVENT_WEB_RELATIVE, here / "web", fs::path(ADVENT_WEB_INSTALLED),
	       fs::path(ADVENT_WEB_SOURCE) })
		if (fs::is_regular_file(path / "hud.html", error))
			return path.lexically_normal();
	return ADVENT_WEB_INSTALLED;
}

} // namespace advent::hud
