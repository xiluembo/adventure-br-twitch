#include "advent/host/file.hpp"

#include <cerrno>
#include <cstring>
#include <fstream>
#include <iterator>
#include <utility>

#include <fcntl.h>
#include <sys/stat.h>
#ifdef _WIN32
#include <io.h>
#include <share.h>
#else
#include <sys/file.h>
#include <unistd.h>
#endif

namespace advent {
namespace {

#ifdef _WIN32
int open_locked(const std::filesystem::path &path, bool create)
{
	int fd = -1;
	int flags = _O_RDWR | _O_BINARY | _O_NOINHERIT | (create ? _O_CREAT | _O_EXCL : 0);

	errno = _wsopen_s(&fd, path.c_str(), flags, _SH_DENYWR, _S_IREAD | _S_IWRITE);
	return fd;
}
long long read_some(int fd, char *to, std::size_t n)
{
	return _read(fd, to, static_cast<unsigned>(n));
}
long long write_some(int fd, const char *from, std::size_t n)
{
	return _write(fd, from, static_cast<unsigned>(n));
}
bool seek(int fd, std::uint64_t at)
{
	return _lseeki64(fd, static_cast<long long>(at), SEEK_SET) >= 0;
}
bool cut(int fd, std::uint64_t size)
{
	return _chsize_s(fd, static_cast<long long>(size)) == 0;
}
bool sync_disk(int fd) { return _commit(fd) == 0; }
void close_fd(int fd) { _close(fd); }
#else
int open_locked(const std::filesystem::path &path, bool create)
{
	int fd = ::open(path.c_str(), O_RDWR | O_CLOEXEC | (create ? O_CREAT | O_EXCL : 0),
			0600);

	if (fd >= 0 && ::flock(fd, LOCK_EX | LOCK_NB) != 0 && errno == EWOULDBLOCK) {
		::close(fd);
		errno = EBUSY;
		return -1;
	}
	return fd;
}
long long read_some(int fd, char *to, std::size_t n) { return ::read(fd, to, n); }
long long write_some(int fd, const char *from, std::size_t n) { return ::write(fd, from, n); }
bool seek(int fd, std::uint64_t at)
{
	return ::lseek(fd, static_cast<off_t>(at), SEEK_SET) >= 0;
}
bool cut(int fd, std::uint64_t size) { return ::ftruncate(fd, static_cast<off_t>(size)) == 0; }
bool sync_disk(int fd) { return ::fsync(fd) == 0; }
void close_fd(int fd) { ::close(fd); }
#endif

} // namespace

std::string to_utf8(const std::filesystem::path &path)
{
	auto s = path.u8string();

	return std::string(s.begin(), s.end());
}

AppendFile::~AppendFile() { close(); }

AppendFile::AppendFile(AppendFile &&other) noexcept
	: fd_(std::exchange(other.fd_, -1)), size_(other.size_), path_(std::move(other.path_))
{
}

AppendFile &AppendFile::operator=(AppendFile &&other) noexcept
{
	if (this != &other) {
		close();
		fd_ = std::exchange(other.fd_, -1);
		size_ = other.size_;
		path_ = std::move(other.path_);
	}
	return *this;
}

void AppendFile::close() noexcept
{
	if (fd_ >= 0)
		close_fd(fd_);
	fd_ = -1;
}

void AppendFile::fail(const char *what) const
{
	int error = errno;
	std::string text = to_utf8(path_) + ": " + what;

	if (error)
		text += std::string(": ") + std::strerror(error);
	throw FileError(text);
}

AppendFile AppendFile::open(const std::filesystem::path &path, bool create)
{
	AppendFile f;

	f.path_ = path;
	errno = 0;
	f.fd_ = open_locked(path, create);
	if (f.fd_ < 0)
		f.fail(errno == EBUSY || errno == EACCES ? "em uso por outro programa, ou sem permissão"
							 : "não consegui abrir");
	return f;
}

std::string AppendFile::read_all()
{
	std::string data;
	char part[1 << 16];
	long long n;

	if (!seek(fd_, 0))
		fail("não consegui ler");
	while ((n = read_some(fd_, part, sizeof(part))) != 0) {
		if (n < 0 && errno == EINTR)
			continue;
		if (n < 0)
			fail("não consegui ler");
		data.append(part, static_cast<std::size_t>(n));
	}
	size_ = data.size();
	return data;
}

void AppendFile::truncate(std::uint64_t size)
{
	if (!cut(fd_, size) || !seek(fd_, size))
		fail("não consegui gravar");
	size_ = size;
}

void AppendFile::append(const std::string &data, bool sync)
{
	std::size_t done = 0;

	errno = 0;
	while (done < data.size()) {
		long long n = write_some(fd_, data.data() + done, data.size() - done);

		if (n < 0 && errno == EINTR)
			continue;
		if (n <= 0)
			break;
		done += static_cast<std::size_t>(n);
	}
	if (done == data.size() && (!sync || sync_disk(fd_))) {
		size_ += done;
		return;
	}

	int error = errno;

	if (cut(fd_, size_)) // meia linha seria descartada na volta de qualquer jeito
		seek(fd_, size_);
	errno = error;
	fail("não consegui gravar");
}

void replace_file(const std::filesystem::path &path, const std::string &data)
{
	std::filesystem::path temporary = path;
	std::error_code error;

	temporary += ".novo";
	std::filesystem::remove(temporary, error); // sobra de uma queda
	{
		AppendFile f = AppendFile::open(temporary, true);

		f.append(data, true);
	}
	std::filesystem::rename(temporary, path, error);
	if (error)
		throw FileError(to_utf8(path) + ": " + error.message());
}

std::string read_file(const std::filesystem::path &path)
{
	std::ifstream in(path, std::ios::binary);

	if (!in)
		throw FileError(to_utf8(path) + ": não consegui abrir");
	return std::string(std::istreambuf_iterator<char>(in), {});
}

} // namespace advent
