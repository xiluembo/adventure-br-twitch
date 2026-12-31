// Um arquivo que só cresce e sobrevive a quedas, e a troca atômica de um arquivo pequeno.
#pragma once

#include <cstdint>
#include <filesystem>
#include <stdexcept>
#include <string>

namespace advent {

struct FileError : std::runtime_error {
	using std::runtime_error::runtime_error;
};

class AppendFile {
public:
	AppendFile() = default;
	~AppendFile();
	AppendFile(AppendFile &&other) noexcept;
	AppendFile &operator=(AppendFile &&other) noexcept;
	AppendFile(const AppendFile &) = delete;
	AppendFile &operator=(const AppendFile &) = delete;

	// Só um processo por vez pode abrir um arquivo. Os erros são FileError.
	static AppendFile open(const std::filesystem::path &path, bool create);

	std::string read_all();
	void truncate(std::uint64_t size);

	// Ou grava tudo, ou nada. sync: só volta quando estiver no disco.
	void append(const std::string &data, bool sync);

private:
	int fd_ = -1;
	std::uint64_t size_ = 0;
	std::filesystem::path path_;

	void close() noexcept;
	[[noreturn]] void fail(const char *what) const;
};

// Quem ler o arquivo verá o conteúdo antigo ou o novo, nunca uma parte.
void replace_file(const std::filesystem::path &path, const std::string &data);

std::string read_file(const std::filesystem::path &path);

std::string to_utf8(const std::filesystem::path &path);

} // namespace advent
