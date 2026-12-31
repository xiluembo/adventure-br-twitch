#include "advent/hud/server.hpp"

#include <algorithm>
#include <chrono>
#include <fstream>
#include <iterator>
#include <optional>
#include <random>
#include <regex>
#include <stdexcept>
#include <vector>

#include <httplib.h>

#include "advent/host/file.hpp"
#include "advent/hud/look.hpp"

namespace advent::hud {

namespace fs = std::filesystem;
using nlohmann::json;
using namespace std::chrono_literals;

namespace {

constexpr int max_streams = 24;
constexpr std::size_t max_body = 64 * 1024;
constexpr auto heartbeat = 10s;
const char *const key_file = "painel.chave";
const char *const look_file = "aparencia.json";

std::string new_key()
{
	std::random_device random;
	std::string key;

	for (int i = 0; i < 32; ++i)
		key += "0123456789abcdef"[random() & 15];
	return key;
}

bool same_key(const std::string &a, const std::string &b)
{
	unsigned char different = a.size() != b.size();

	for (std::size_t i = 0; i < a.size(); ++i)
		different |= static_cast<unsigned char>(a[i] ^ (i < b.size() ? b[i] : 0));
	return !different;
}

const char *type_of(const std::string &extension)
{
	static const std::pair<const char *, const char *> types[] = {
		{ ".html", "text/html; charset=utf-8" }, { ".css", "text/css; charset=utf-8" },
		{ ".js", "text/javascript; charset=utf-8" }, { ".png", "image/png" },
		{ ".webp", "image/webp" }, { ".jpg", "image/jpeg" }, { ".jpeg", "image/jpeg" },
		{ ".gif", "image/gif" }, { ".svg", "image/svg+xml" }, { ".ogg", "audio/ogg" },
		{ ".mp3", "audio/mpeg" }, { ".m4a", "audio/mp4" }, { ".flac", "audio/flac" },
		{ ".wav", "audio/wav" },
	};

	for (const auto &[from, to] : types)
		if (extension == from)
			return to;
	return "application/octet-stream";
}

// O arquivo vai inteiro, e o navegador pergunta sempre se mudou: trocar uma imagem no disco
// basta para ela aparecer da próxima vez
void send_file(const httplib::Request &q, httplib::Response &r, const fs::path &path)
{
	std::error_code error;
	auto size = fs::file_size(path, error);
	auto time = fs::last_write_time(path, error).time_since_epoch().count();
	std::ifstream file(path, std::ios::binary);

	if (error || !file) {
		r.status = 404;
		return;
	}

	std::string tag = "\"" + std::to_string(time) + "-" + std::to_string(size) + "\"";

	r.set_header("Cache-Control", "no-cache");
	r.set_header("ETag", tag);
	if (q.get_header_value("If-None-Match") == tag) {
		r.status = 304;
		return;
	}
	r.set_content(std::string(std::istreambuf_iterator<char>(file), {}),
		      type_of(path.extension().string()));
}

Options with_web(Options options)
{
	if (options.web.empty())
		options.web = find_web();
	if (!fs::is_regular_file(options.web / "hud.html"))
		throw std::runtime_error("não achei as páginas do HUD em " + to_utf8(options.web));
	return options;
}

} // namespace

struct Server::Http {
	httplib::Server server;
};

Server::Server(Options options)
	: options_(with_web(std::move(options))), http_(std::make_unique<Http>()),
	  media_({ options_.web, options_.pictures, options_.sounds, options_.themes })
{
	auto &s = http_->server;
	fs::path file = options_.directory / key_file;

	fs::create_directories(options_.directory);
	if (fs::exists(file))
		key_ = read_file(file);
	while (!key_.empty() && key_.back() <= ' ')
		key_.pop_back();
	if (key_.size() != 32 || key_.find_first_not_of("0123456789abcdef") != std::string::npos) {
		key_ = new_key();
		replace_file(file, key_ + "\n");
	}

	// O padrão da biblioteca deixaria dois programas na mesma porta
	s.set_socket_options([](socket_t sock) {
#ifdef _WIN32
		httplib::set_socket_opt(sock, SOL_SOCKET, SO_EXCLUSIVEADDRUSE, 1);
#else
		httplib::set_socket_opt(sock, SOL_SOCKET, SO_REUSEADDR, 1);
#endif
	});
	s.new_task_queue = [] { return new httplib::ThreadPool(8, max_streams + 24); };
	s.set_payload_max_length(max_body);
	s.set_read_timeout(5);
	s.set_write_timeout(5);
	s.set_keep_alive_timeout(5);
	if (options_.port) {
		port_ = s.bind_to_port(options_.address, options_.port) ? options_.port : -1;
	} else {
		port_ = s.bind_to_any_port(options_.address);
	}
	if (port_ <= 0)
		throw std::runtime_error("a porta " + std::to_string(options_.port) +
					 " já está em uso; feche o outro programa ou use --porta");
	load_look();
	publish_media();
	routes();
	thread_ = std::thread([this] { http_->server.listen_after_bind(); });
	s.wait_until_ready();
	watcher_ = std::thread([this] { watch_files(); });
}

Server::~Server()
{
	{
		std::lock_guard lock(mutex_);

		closing_ = true;
	}
	changed_.notify_all();
	watcher_.join();
	http_->server.stop();
	thread_.join();
}

void Server::publish(const std::string &channel, const json &data, bool secret)
{
	// Texto do chat pode ter UTF-8 inválido, que não pode derrubar o HUD
	std::string text = data.dump(-1, ' ', false, json::error_handler_t::replace);
	std::lock_guard lock(mutex_);
	Channel &c = channels_[channel];

	if (c.version && c.text == text)
		return;
	c.text = std::move(text);
	c.secret = secret;
	c.since = std::chrono::steady_clock::now();
	++c.version;
	changed_.notify_all();
}

void Server::load_look()
{
	fs::path path = options_.directory / look_file;
	json look = default_look();

	if (fs::exists(path)) {
		try {
			json saved = json::parse(read_file(path));

			// O arquivo do tema pode ter sido apagado; o resto da aparência ainda vale
			if (saved.is_object() && saved.contains("tema") && saved["tema"].is_string() &&
			    !has_theme(saved["tema"]))
				saved.erase("tema");
			look = check_look(saved, [this](const auto &id) { return has_theme(id); });
		} catch (const std::exception &e) {
			throw std::runtime_error(to_utf8(path) + ": " + e.what());
		}
	}
	publish("aparencia", look);
}

void Server::save_look(const json &wanted)
{
	json look = check_look(wanted, [this](const auto &id) { return has_theme(id); });

	replace_file(options_.directory / look_file, look.dump(2) + "\n");
	publish("aparencia", look);
}

bool Server::has_theme(const std::string &id)
{
	std::lock_guard lock(media_mutex_);

	return media_.theme(id).has_value();
}

// Com media_mutex_, ou antes de haver outra linha de execução
void Server::publish_media()
{
	publish("midia", { { "versao", media_version_ } });
	publish("arquivos", { { "temas", media_.themes() }, { "problema", media_.problem() } }, true);
	if (!shown_.is_null())
		publish_scene();
}

void Server::publish_scene()
{
	publish("cena", media_.scene(shown_));

	json now = media_.background(shown_);

	now["n"] = effects_;
	now["efeitos"] = heard_;
	publish("som", now);
}

void Server::show(const json &state, const std::vector<std::string> &sounds)
{
	std::lock_guard lock(media_mutex_);
	json before = shown_.is_null() ? json() : media_.background(shown_);

	shown_ = state;
	if (!sounds.empty()) {
		++effects_;
		heard_ = media_.effects(sounds);
	} else if (heard_.is_null() || media_.background(shown_) != before) {
		heard_ = json::array(); // os de antes já tocaram
	}
	publish_scene();
}

// Trocar um arquivo basta para ele aparecer: não precisa reiniciar nem recarregar
void Server::watch_files()
{
	for (;;) {
		{
			std::unique_lock lock(mutex_);

			if (changed_.wait_for(lock, 1s, [this] { return closing_; }))
				return;
		}

		std::lock_guard lock(media_mutex_);

		if (!media_.refresh())
			continue;
		++media_version_;
		heard_ = json::array();
		publish_media();
	}
}

void Server::routes()
{
	auto &s = http_->server;
	const std::string port = ":" + std::to_string(port_);
	auto ours = [port](const std::string &host) {
		return host == "localhost" + port || host == "127.0.0.1" + port;
	};

	s.set_pre_routing_handler([=, this](const httplib::Request &q, httplib::Response &r) {
		using Result = httplib::Server::HandlerResponse;
		const std::string origin = q.get_header_value("Origin");

		r.set_header("X-Content-Type-Options", "nosniff");
		r.set_header("Cross-Origin-Resource-Policy", "same-origin");
		r.set_header("Referrer-Policy", "no-referrer");
		r.set_header("Content-Security-Policy",
			     "default-src 'none'; script-src 'self'; style-src 'self'; "
			     "img-src 'self'; connect-src 'self'; frame-src 'self'; "
			     "frame-ancestors 'self'; base-uri 'none'; form-action 'none'");
		// Um site qualquer pode apontar o nome dele para 127.0.0.1, ou mandar o
		// navegador fazer pedidos aqui. O nome e a origem denunciam os dois.
		if (!ours(q.get_header_value("Host")) ||
		    (!origin.empty() && (origin.rfind("http://", 0) != 0 || !ours(origin.substr(7))))) {
			r.status = 403;
			return Result::Handled;
		}
		if (q.path.rfind("/painel/", 0) == 0 && !same_key(q.get_header_value("X-Chave"), key_)) {
			r.status = 401;
			return Result::Handled;
		}
		return Result::Unhandled;
	});

	s.Get("/", [](const httplib::Request &, httplib::Response &r) { r.set_redirect("/hud"); });
	for (const char *page : { "hud", "painel", "mapa", "texto", "diario" })
		s.Get(std::string("/") + page, [=, this](const auto &q, auto &r) {
			send_file(q, r, options_.web / (std::string(page) + ".html"));
		});
	s.Get(R"(/(js|css)/([a-z-]+)\.(js|css))", [this](const auto &q, auto &r) {
		if (q.matches[1] != q.matches[3]) {
			r.status = 404;
			return;
		}
		send_file(q, r, options_.web / q.matches[1].str() /
					(q.matches[2].str() + "." + q.matches[3].str()));
	});
	s.Get(R"(/diario/([0-9]{1,9})\.json)", [this](const auto &q, auto &r) {
		const std::string diary = options_.diary ? options_.diary(std::stoi(q.matches[1])) : "";

		r.set_header("Cache-Control", "no-store");
		if (diary.empty())
			r.status = 404;
		else
			r.set_content(diary, "application/json");
	});

	auto send = [](const auto &q, auto &r, const std::optional<fs::path> &path) {
		if (path)
			send_file(q, r, *path);
		else
			r.status = 404;
	};
	auto find = [this](auto f) {
		std::lock_guard lock(media_mutex_);

		return f(media_);
	};

	s.Get(R"(/imagens/([a-z]+)/([a-z0-9-]+))", [=](const auto &q, auto &r) {
		send(q, r, find([&](const Media &m) { return m.picture(q.matches[1], q.matches[2]); }));
	});
	s.Get(R"(/sons/([a-z0-9-]+))", [=](const auto &q, auto &r) {
		send(q, r, find([&](const Media &m) { return m.sound(q.matches[1]); }));
	});
	s.Get(R"(/temas/([a-z0-9-]+)\.css)", [=](const auto &q, auto &r) {
		send(q, r, find([&](const Media &m) { return m.theme(q.matches[1]); }));
	});

	auto stream = [this](httplib::Response &r, bool secret) {
		{
			std::lock_guard lock(mutex_);

			if (streams_ >= max_streams) {
				r.status = 503;
				return;
			}
			++streams_;
		}
		r.set_header("Cache-Control", "no-store");
		r.set_chunked_content_provider(
			"text/event-stream",
			[this, secret, sent = std::map<std::string, int>()](
				std::size_t, httplib::DataSink &sink) mutable {
				std::string out;
				std::unique_lock lock(mutex_);
				auto news = [&] {
					for (const auto &[name, c] : channels_)
						if ((secret || !c.secret) && sent[name] != c.version)
							return true;
					return false;
				};

				// Quem fechou a página libera logo a vaga
				for (auto quiet = 0s; !closing_ && !news() && quiet < heartbeat;
				     quiet += 1s) {
					changed_.wait_for(lock, 1s,
							  [&] { return closing_ || news(); });
					lock.unlock();
					bool there = sink.is_writable();
					lock.lock();
					if (!there)
						return false;
				}
				if (closing_)
					return false;
				for (const auto &[name, c] : channels_) {
					if ((c.secret && !secret) || sent[name] == c.version)
						continue;
					sent[name] = c.version;

					auto age = std::chrono::duration_cast<std::chrono::milliseconds>(
						std::chrono::steady_clock::now() - c.since);

					out += "event: " + name + "\ndata: {\"idade\":" +
					       std::to_string(age.count()) + ",\"dados\":" + c.text +
					       "}\n\n";
				}
				lock.unlock();
				if (out.empty())
					out = ": ainda aqui\n\n";
				return sink.write(out.data(), out.size());
			},
			[this](bool) {
				std::lock_guard lock(mutex_);

				--streams_;
			});
	};

	s.Get("/eventos", [=](const auto &, auto &r) { stream(r, false); });
	s.Get("/painel/eventos", [=](const auto &, auto &r) { stream(r, true); });

	auto refuse = [](httplib::Response &r, const std::string &why) {
		r.status = 400;
		r.set_content(json{ { "erro", why } }.dump(-1, ' ', false,
							   json::error_handler_t::replace),
			      "application/json");
	};

	s.Post("/painel/comando", [=, this](const auto &q, auto &r) {
		json j = json::parse(q.body, nullptr, false);

		if (!j.is_object() || !j.contains("texto") || !j["texto"].is_string())
			return refuse(r, "falta o texto");

		std::string text = j["texto"];

		if (text.empty() || text.size() > 500 ||
		    std::any_of(text.begin(), text.end(),
				[](unsigned char c) { return c < 32 || c == 127; }))
			return refuse(r, "texto vazio, comprido demais ou com mais de uma linha");
		if (options_.command)
			options_.command(text);
		r.status = 204;
	});
	s.Post("/painel/aparencia", [=, this](const auto &q, auto &r) {
		try {
			save_look(json::parse(q.body));
			r.status = 204;
		} catch (const json::exception &) {
			refuse(r, "não é JSON");
		} catch (const std::exception &e) {
			refuse(r, e.what());
		}
	});
}

} // namespace advent::hud
