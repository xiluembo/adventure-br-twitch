// Roteiros: um chat com hora marcada, para testes e demonstrações. O formato está em
// docs/SESSAO.md.
#include <charconv>
#include <cstdio>
#include <fstream>

#include "chat.hpp"

namespace chatsim {
namespace {

using namespace advent;

struct ScriptError : std::runtime_error {
	using std::runtime_error::runtime_error;
};

class Script {
public:
	explicit Script(const std::filesystem::path &directory) : directory_(directory) {}

	void run(const std::string &line);
	void finish();

private:
	std::filesystem::path directory_;
	Settings settings_;
	std::uint32_t seed_ = 1;
	Chat chat_;
	std::optional<Session> session_;
	Millis now_ = 0;
	std::string shown_; // desde a última linha que não era conferência
	bool checking_ = false;

	void open();
	void collect();
	void directive(const std::string &line);
};

void Script::open()
{
	Session::Hooks hooks;

	if (session_)
		return;
	hooks.seed = [this] { return seed_; };
	hooks.sync = false;
	session_.emplace(settings_, directory_, hooks);
	session_->start(now_);
	collect();
}

void Script::collect()
{
	for (const auto &out : session_->take_output()) {
		print(out);
		shown_ += out.text + "\n";
	}
}

void Script::directive(const std::string &line)
{
	auto space = line.find(' ');
	std::string name = line.substr(1, space - 1);
	std::string rest = space == std::string::npos ? "" : line.substr(space + 1);

	if (name == "config" || name == "semente") {
		if (session_ && name == "config")
			throw ScriptError("@config precisa vir antes do chat");
		if (name == "config")
			settings_ = Settings::from_json(nlohmann::json::parse(rest));
		else
			seed_ = static_cast<std::uint32_t>(std::stoul(rest));
		return;
	}
	open();
	if (name == "apagar")
		session_->message_deleted(now_, chat_.last_id(rest));
	else if (name == "banir")
		session_->user_removed(now_, "id-" + rest);
	else if (name == "queda" || name == "fechar") {
		std::string before = hash_text(session_->expedition().game());

		if (name == "fechar")
			session_->close();
		session_.reset(); // sem avisar, como se o programa tivesse sido morto
		open();
		if (hash_text(session_->expedition().game()) != before)
			throw ScriptError("a partida voltou diferente");
	} else {
		throw ScriptError("não conheço @" + name);
	}
}

void Script::run(const std::string &line)
{
	if (line.empty() || line[0] == '#')
		return;
	if (line[0] == '?') {
		bool absent = line.starts_with("?!");
		std::string text = line.substr(absent ? 2 : 1);

		text.erase(0, text.find_first_not_of(' '));
		open();
		if ((shown_.find(text) != std::string::npos) == absent)
			throw ScriptError((absent ? "não devia aparecer: " : "não apareceu: ") + text);
		checking_ = true;
		return;
	}
	if (checking_)
		shown_.clear();
	checking_ = false;

	if (line[0] == '@') {
		directive(line);
	} else if (line[0] == '+') {
		open();
		now_ += static_cast<Millis>(std::stod(line.substr(1)) * 1000);
		std::printf("[%lld:%02lld]\n", static_cast<long long>(now_ / 60'000),
			    static_cast<long long>(now_ / 1000 % 60));
		session_->tick(now_);
	} else {
		auto m = chat_.read(line);

		if (!m)
			throw ScriptError("não entendi a linha");
		open();
		std::printf("%s\n", line.c_str());
		session_->message(now_, *m);
	}
	if (session_)
		collect();
}

// O registro sozinho devolve a mesma partida
void Script::finish()
{
	directive("@queda");
}

} // namespace

int run_script(const std::filesystem::path &file, const std::filesystem::path &directory)
{
	std::ifstream in(file, std::ios::binary);
	Script script(directory);
	std::string line;
	int number = 0;

	if (!in) {
		std::fprintf(stderr, "%s: não consegui abrir\n", to_utf8(file).c_str());
		return 2;
	}
	try {
		while (std::getline(in, line)) {
			++number;
			if (!line.empty() && line.back() == '\r')
				line.pop_back();
			script.run(line);
		}
		script.finish();
	} catch (const std::exception &e) {
		std::fflush(stdout);
		std::fprintf(stderr, "%s:%d: %s\n", to_utf8(file).c_str(), number, e.what());
		return 1;
	}
	return 0;
}

} // namespace chatsim
