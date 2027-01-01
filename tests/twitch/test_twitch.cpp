// O chat da Twitch, sem a Twitch. Uso: test_twitch <teste>
#include <algorithm>
#include <chrono>
#include <cstdio>
#include <cstring>
#include <fstream>
#include <random>

#include "advent/host/file.hpp"
#include "advent/text_en.h"
#include "advent/text_pt_BR.h"
#include "advent/twitch/bot.hpp"
#include "fake.hpp"

using namespace advent;
using namespace advent::twitch;
using nlohmann::json;
namespace fs = std::filesystem;

namespace {

int failures;

#define CHECK(cond)                                                                       \
	do {                                                                              \
		if (!(cond)) {                                                            \
			std::printf("%s:%d: falhou: %s\n", __FILE__, __LINE__, #cond);    \
			++failures;                                                       \
		}                                                                         \
	} while (0)

fs::path clean_directory(const std::string &name)
{
	fs::path p = fs::path("pasta-de-teste-twitch") / name;

	fs::remove_all(p);
	fs::create_directories(p);
	return p;
}

bool has(const std::string &text, const std::string &part)
{
	return text.find(part) != std::string::npos;
}

int count(const std::string &text, const std::string &part)
{
	int n = 0;

	for (auto at = text.find(part); at != std::string::npos; at = text.find(part, at + 1))
		++n;
	return n;
}

// Um jogo rodando em outra linha de execução, contra a Twitch de mentira
class Game {
public:
	Game(FakeTwitch &fake, const std::string &name, Settings settings, bool logged = true,
	     const std::string &channel = "")
		: fake_(fake), directory_(clean_directory(name))
	{
		config_.endpoints = fake.endpoints();
		config_.client = "cliente-de-teste";
		config_.channel = channel;
		config_.credentials = directory_ / "login" / "twitch.json";
		settings_ = settings;
		if (logged) {
			Auth auth(config_.endpoints, config_.client, config_.credentials);
			auto device = auth.begin_login();

			CHECK(device && auth.poll_login(*device) == Auth::Poll::done);
		}
		open();
	}

	~Game()
	{
		close();
		// Nenhuma chave pode aparecer fora do arquivo de login
		std::string all = log();

		for (const auto &file : fs::recursive_directory_iterator(directory_))
			if (file.is_regular_file() && file.path() != config_.credentials)
				all += read_file(file.path());
		for (const auto &s : fake_.secrets())
			CHECK(!has(all, s));
		for (const auto &p : fake_.problems()) {
			std::printf("a Twitch recusaria: %s\n", p.c_str());
			++failures;
		}
		if (failures)
			std::printf("---- terminal ----\n%s------------------\n", log().c_str());
	}

	void open()
	{
		Session::Hooks hooks;

		hooks.seed = [] { return 3u; };
		hooks.sync = false;
		bot_ = std::make_unique<Bot>(config_, settings_, directory_, hooks,
					     [this](const std::string &line) {
						     std::lock_guard lock(mutex_);

						     log_ += line + "\n";
						     changed_.notify_all();
					     });
		result_ = -1;
		thread_ = std::thread([this] {
			try {
				result_ = bot_->run();
			} catch (const std::exception &e) {
				std::lock_guard lock(mutex_);

				log_ += std::string("exceção: ") + e.what() + "\n";
				result_ = 99;
			}
		});
	}

	int close()
	{
		if (thread_.joinable()) {
			bot_->stop();
			thread_.join();
		}
		return result_;
	}

	int ended() // sozinho
	{
		thread_.join();
		return result_;
	}

	std::string log()
	{
		std::lock_guard lock(mutex_);

		return log_;
	}

	std::string chat()
	{
		std::string all;

		for (const auto &s : fake_.sent())
			all += s + "\n";
		return all;
	}

	// Espera o texto aparecer n vezes no terminal
	bool sees(const std::string &text, int n = 1) { return wait([&] { return count(log(), text) >= n; }, text); }
	bool chat_sees(const std::string &text, int n = 1) { return wait([&] { return count(chat(), text) >= n; }, text); }

	template <class F> bool wait(F f, const std::string &what)
	{
		auto end = std::chrono::steady_clock::now() + std::chrono::seconds(20);

		while (!f()) {
			if (std::chrono::steady_clock::now() > end) {
				std::printf("não aconteceu: %s\n", what.c_str());
				++failures;
				return false;
			}
			std::this_thread::sleep_for(std::chrono::milliseconds(5));
		}
		return true;
	}

	void type(const std::string &line) { bot_->type(line); }
	const Config &config() const { return config_; }
	const fs::path &directory() const { return directory_; }

private:
	FakeTwitch &fake_;
	fs::path directory_;
	Config config_;
	Settings settings_;
	std::unique_ptr<Bot> bot_;
	std::thread thread_;
	std::mutex mutex_;
	std::condition_variable changed_;
	std::string log_;
	std::atomic<int> result_ = -1;
};

Settings quick()
{
	Settings s;

	s.round = 400;
	s.resurrect_round = 400;
	s.user_interval = 0;
	return s;
}

// Sai da pergunta inicial
void begin(Game &g)
{
	g.sees("Você quer instruções?");
	g.type("!forçar não");
	g.sees("Você está no fim de uma estrada");
}

// ---- Sem rede ----

json message(const std::string &text, json extra = json::object())
{
	json j = { { "broadcaster_user_id", "100" }, { "chatter_user_id", "7" },
		   { "chatter_user_login", "ana" }, { "chatter_user_name", "Ana" },
		   { "message_id", "m1" }, { "badges", json::array() },
		   { "message", { { "text", text } } } };

	j.update(extra);
	return j;
}

json badge(const char *set) { return { { { "set_id", set }, { "id", "1" } } }; }

void run_events()
{
	auto m = read_message(message("norte"), "100");

	CHECK(m && m->id == "m1" && m->user == "7" && m->login == "ana" && m->name == "Ana");
	CHECK(m && m->text == "norte" && m->role == Role::everyone && !m->account_days);
	const std::pair<const char *, Role> roles[] = {
		{ "broadcaster", Role::streamer },   { "moderator", Role::moderator },
		{ "lead_moderator", Role::moderator }, { "vip", Role::vip },
		{ "subscriber", Role::subscriber },  { "founder", Role::subscriber },
		{ "premium", Role::everyone },
	};
	for (const auto &[set, role] : roles)
		CHECK(read_message(message("x", { { "badges", badge(set) } }), "100")->role == role);
	json two = badge("subscriber");
	two.push_back(badge("vip")[0]);
	CHECK(read_message(message("x", { { "badges", two } }), "100")->role == Role::vip);
	CHECK(read_message(message("x", { { "chatter_user_id", "100" } }), "9")->role ==
	      Role::streamer);

	// Chat compartilhado: só o público deste canal
	CHECK(!read_message(message("x", { { "source_broadcaster_user_id", "55" } }), "100"));
	CHECK(read_message(message("x", { { "source_broadcaster_user_id", "100" } }), "100"));
	CHECK(read_message(message("x", { { "source_broadcaster_user_id", nullptr } }), "100"));

	auto fragments = [](json list) {
		std::string all;

		for (const auto &f : list)
			all += f["text"].get<std::string>();
		return message(all, { { "message", { { "text", all }, { "fragments", list } } } });
	};
	json text = { { "type", "text" }, { "text", "norte " } };
	json emote = { { "type", "emote" }, { "text", "Kappa" } };
	json us = { { "type", "mention" }, { "text", "@canal" }, { "mention", { { "user_id", "100" } } } };
	json other = { { "type", "mention" }, { "text", "@bia" }, { "mention", { { "user_id", "8" } } } };

	CHECK(read_message(fragments({ text, emote }), "100")->text == "norte ");
	CHECK(understand(read_message(fragments({ us, text }), "100")->text, ADV_WAIT_COMMAND, ADV_RULES_FIXED));
	CHECK(!understand(read_message(fragments({ other, text }), "100")->text, ADV_WAIT_COMMAND, ADV_RULES_FIXED));
	json gif = { { "type", "gif" }, { "text", "https://exemplo" } };
	json reply = message("@Canal norte", { { "reply", { { "parent_user_id", "100" } } } });

	CHECK(read_message(fragments({ text, gif }), "100")->text == "norte ");
	CHECK(read_message(reply, "100")->text == " norte");
	CHECK(read_message(reply, "9")->text == "@Canal norte");
	reply["message"]["text"] = "@Canal";
	CHECK(read_message(reply, "100")->text == "");
	CHECK(read_message(message("\1" "ACTION norte\1"), "100")->text == "norte");
	CHECK(read_message(message("norte \xF3\xA0\x80\x80"), "100")->text == "norte ");

	// Nada disso pode derrubar o jogo
	for (const char *bad : { "", "null", "[]", "{}", "{\"metadata\":3}", "{\"metadata\":{}}", "{",
				 "{\"metadata\":{\"message_type\":7}}", "\xFF\xFE" })
		CHECK(!read_envelope(bad));
	for (const char *odd : { "[1]", "null", "3" })
		CHECK(read_envelope(std::string("{\"metadata\":{\"message_type\":\"x\"},\"payload\":") +
				    odd + "}")->payload.is_object());
	for (const json &bad : { json(), json(3), json::array(), json::object(),
				 json{ { "badges", 3 }, { "message", "x" } },
				 message("x", { { "badges", { 1, "a", nullptr } } }),
				 message("x", { { "message", { { "fragments", { 1, nullptr } } } } }) })
		read_message(bad, "100");
	CHECK(!read_message(json::object(), "100"));
}

std::string welcome(const std::string &session, int keepalive)
{
	return json{ { "metadata", { { "message_id", session }, { "message_type", "session_welcome" } } },
		     { "payload", { { "session", { { "id", session },
						   { "keepalive_timeout_seconds", keepalive } } } } } }.dump();
}

std::string note(const std::string &id)
{
	return json{ { "metadata", { { "message_id", id }, { "message_type", "notification" },
				     { "subscription_type", "channel.chat.message" } } },
		     { "payload", json::object() } }.dump();
}

std::string move_to(const std::string &url)
{
	return json{ { "metadata", { { "message_id", "r" }, { "message_type", "session_reconnect" } } },
		     { "payload", { { "session", { { "reconnect_url", url } } } } } }.dump();
}

// A conexão contra uma Twitch que falha ao acaso, por horas de relógio simulado
void run_link(unsigned from, unsigned to)
{
	for (unsigned seed = from; seed < to; ++seed) {
		std::mt19937 random(seed);
		auto chance = [&](unsigned one_in) { return random() % one_in == 0; };
		struct Server {
			bool welcomed = false, follows = false;
			std::string session;
			Millis heard = 0;
		};
		std::map<int, Server> open;
		std::map<std::string, int> delivered;
		Link link("wss://eventsub.wss.twitch.tv/ws", false);
		Millis now = 0, healthy_since = 0;
		std::vector<std::pair<Millis, std::string>> pending; // assinaturas
		int notes = 0;
		bool was_up = false;

		link.start(now);
		for (int step = 0; step < 3000; ++step) {
			bool bad = step < 2000 && (step / 100) % 2;

			if (bad)
				healthy_since = now;
			for (const auto &d : link.take()) {
				switch (d.what) {
				case Do::What::connect:
					CHECK(!open.count(d.connection));
					CHECK(has(d.text, ".twitch.tv/"));
					open[d.connection] = { false, has(d.text, "novo"), "", now };
					break;
				case Do::What::drop:
					open.erase(d.connection);
					break;
				case Do::What::subscribe:
					pending.emplace_back(now + random() % 3000, d.text);
					break;
				case Do::What::deliver:
					CHECK(++delivered[d.envelope->id] == 1);
					break;
				case Do::What::up:
					CHECK(!was_up);
					was_up = true;
					break;
				case Do::What::down:
					CHECK(was_up);
					was_up = false;
					break;
				case Do::What::revoked:
					CHECK(false);
				}
			}
			CHECK(open.size() <= 2);
			CHECK(was_up == link.up());
			if (now - healthy_since > 180'000)
				CHECK(link.up());

			Millis next = now + 1 + random() % 2000;

			if (auto at = link.deadline(); at && *at < next)
				next = std::max(now, *at);
			now = next;
			link.tick(now);

			std::vector<int> ids;
			for (const auto &[id, s] : open)
				ids.push_back(id);
			for (int id : ids) {
				Server &s = open[id];

				if (bad && chance(8)) {
					open.erase(id);
					link.closed(now, id);
					continue;
				}
				if (bad && chance(3))
					continue; // muda
				if (!s.welcomed) {
					s.welcomed = true;
					s.session = "s" + std::to_string(id);
					link.received(now, id, welcome(s.session, 10));
				} else {
					std::string n = "n" + std::to_string(chance(3) ? notes : ++notes);

					link.received(now, id, note(n));
					if (chance(bad ? 20 : 200))
						link.received(now, id, move_to(
							bad && chance(4) ? "wss://outro.example/ws" :
									   "wss://x.twitch.tv/ws?novo"));
					if (chance(50))
						link.received(now, id + 100'000, note("fantasma"));
				}
			}
			for (auto &[at, session] : std::exchange(pending, {})) {
				if (at > now)
					pending.emplace_back(at, session);
				else
					link.subscribed(now, session, !(bad && chance(3)));
			}
		}
		CHECK(!delivered.count("fantasma"));
		link.stop();
		for (const auto &d : link.take())
			if (d.what == Do::What::drop)
				open.erase(d.connection);
		CHECK(open.empty() && !link.deadline());
	}

}

void run_link_rules()
{
	// As esperas crescem até um minuto
	Link link("wss://a.twitch.tv/ws", false);
	Millis now = 0;
	std::vector<Millis> waits;

	link.start(now);
	for (int i = 0; i < 10; ++i) {
		for (const auto &d : link.take())
			if (d.what == Do::What::connect)
				link.closed(now, d.connection);
		waits.push_back(*link.deadline() - now);
		now = *link.deadline();
		link.tick(now);
	}
	CHECK((waits == std::vector<Millis>{ 0, 1000, 2000, 4000, 8000, 16000, 32000, 60000, 60000, 60000 }));

	// O endereço novo não recebe, e o antigo já se foi, em qualquer ordem: começa de novo
	for (bool old_first : { true, false }) {
		for (bool by_time : { true, false }) {
			Link l("wss://a.twitch.tv/ws", false);
			bool down = false, again = false;

			l.start(0);
			l.received(0, 1, welcome("s", 600));
			l.subscribed(0, "s", true);
			l.received(0, 1, move_to("wss://b.twitch.tv/ws"));
			l.take();
			l.closed(1, old_first ? 1 : 2);
			CHECK(l.up() && l.take().empty());
			if (by_time && old_first)
				l.tick(*l.deadline());
			else
				l.closed(2, old_first ? 2 : 1);
			CHECK(!l.up() && l.deadline());
			l.tick(l.deadline().value_or(0));
			for (const auto &d : l.take()) {
				down = down || d.what == Do::What::down;
				again = again || (d.what == Do::What::connect &&
						  d.text == "wss://a.twitch.tv/ws");
			}
			CHECK(down && again);
		}
	}

	// Um endereço de fora da Twitch nunca é seguido
	for (const char *url : { "wss://twitch.tv.example/ws", "ws://a.twitch.tv/ws", "http://a.twitch.tv",
				 "wss://example/.twitch.tv", "wss://x@example?.twitch.tv", "", ".twitch.tv",
				 "wss://example\\.twitch.tv", "wss://example#.twitch.tv/" }) {
		Link l("wss://a.twitch.tv/ws", false);

		l.start(0);
		l.take();
		l.received(0, 1, welcome("s", 10));
		l.subscribed(0, "s", true);
		l.take();
		l.received(0, 1, move_to(url));
		for (const auto &d : l.take())
			CHECK(d.what != Do::What::connect);
	}
}

std::string letters_only(const std::string &s)
{
	std::string out;

	for (char c : s)
		if (!std::strchr(" ,\n\t", c))
			out += c;
	return out;
}

// O chat mostra uma linha: nada se perde, e o que é diferente continua diferente
void run_texts()
{
	for (const adv_text *t : { &adv_text_pt_BR, &adv_text_en }) {
		std::map<std::string, std::string> seen;
		int n = 0;

		auto check = [&](const char *raw) {
			if (!raw || !*raw)
				return;

			std::string text = raw, flat = flatten(text), joined;

			++n;
			CHECK(letters_only(flat) == letters_only(text));
			CHECK(!has(flat, "\n") && !has(flat, "  "));
			for (const auto &part : split(flat, 100)) {
				CHECK(!part.empty() && part.front() != ' ' && part.back() != ' ');
				joined += part;
			}
			CHECK(letters_only(joined) == letters_only(text));

			auto [it, first] = seen.emplace(flat, letters_only(text));
			CHECK(first || it->second == letters_only(text));
		};
		for (auto *s : t->place_long)
			check(s);
		for (auto *s : t->place_short)
			check(s);
		for (auto *s : t->message)
			check(s);
		for (auto &states : t->object)
			for (auto *s : states)
				check(s);
		CHECK(n > 400);
	}

	// Frases dobradas não ganham vírgulas; listas ganham
	for (auto *s : adv_text_pt_BR.place_long)
		if (s)
			CHECK(count(flatten(s), ",") == count(s, ","));
	CHECK(flatten("Você está carregando o seguinte:\nMolho de chaves\nLâmpada de latão\n") ==
	      "Você está carregando o seguinte: Molho de chaves, Lâmpada de latão");
	CHECK(flatten("Tesouros:      0\nSobrevivência: 30\nÁgua: 1") ==
	      "Tesouros: 0, Sobrevivência: 30, Água: 1");
	CHECK(flatten("\n\n   Boas-vindas à\n\n   Aventura!  \n\n") == "Boas-vindas à Aventura!");
	CHECK(flatten("") == "" && flatten(" \n ") == "");

	CHECK((split("Uma frase. Outra frase.", 12) == std::vector<std::string>{ "Uma frase.", "Outra frase." }));
	CHECK((split("ããããã", 2) == std::vector<std::string>{ "ãã", "ãã", "ã" }));
	CHECK((split("abc", 3) == std::vector<std::string>{ "abc" }) && split("", 3).empty());
}

// A fila de envio, com o ritmo que a Twitch permite e o reconhecimento do próprio eco
void run_outbox()
{
	for (bool privileged : { true, false }) {
		Outbox box;
		std::vector<Millis> times;
		std::mt19937 random(1);
		std::string wanted, got;
		int next = 0;

		box.set_privileged(privileged);
		for (Millis now = 0; now < 600'000; now += 1 + random() % 200) {
			if (now < 500'000 && random() % (privileged ? 5 : 15) == 0) {
				std::string text = "m" + std::to_string(next++) + ".";

				CHECK(box.push(text));
				wanted += text;
			}
			CHECK(!box.deadline() || *box.deadline() > now || !box.empty());
			if (auto text = box.take(now)) {
				CHECK(!box.take(now) && !box.deadline());
				CHECK(text->rfind(mark, 0) == 0);

				Sent s;
				int luck = random() % 10;

				s.result = luck == 0 ? Sent::Result::later : Sent::Result::ok;
				s.wait = luck == 0 ? 700 : 0;
				s.id = luck == 0 ? "" : "id" + std::to_string(times.size());
				times.push_back(now);
				if (luck) {
					std::string part = text->substr(std::strlen(mark));

					for (auto at = part.find(" | "); at != std::string::npos; at = part.find(" | "))
						part.erase(at, 3);
					got += part;
				}
				box.sent(now, s);
				CHECK(s.id.empty() || box.mine(s.id, "norte") == Outbox::Mine::yes);
			}
		}
		CHECK(got == wanted && box.empty());
		for (std::size_t i = 0, first = 0; i < times.size(); ++i) {
			while (times[i] - times[first] >= 30'000)
				++first;
			CHECK(i - first + 1 <= (privileged ? 100u : 20u));
			if (i && !privileged)
				CHECK(times[i] - times[i - 1] >= 1000);
		}
	}

	Outbox box;

	box.push("Você está em um labirinto.");
	auto text = box.take(0);

	CHECK(text && *text == std::string(mark) + "Você está em um labirinto.");
	CHECK(box.mine("x", *text) == Outbox::Mine::yes);
	CHECK(box.mine("x", "\xF0\x9F\x95\xAF qualquer") == Outbox::Mine::yes); // sem o seletor
	CHECK(box.mine("x", "norte") == Outbox::Mine::wait);
	box.sent(0, {}); // sem resposta: pode ter saído
	CHECK(box.mine("x", "Você está em  um labirinto.") == Outbox::Mine::yes);
	CHECK(box.mine("x", "norte") == Outbox::Mine::no);

	// Recusada por repetição: sai diferente. Por outro motivo: não insiste
	box.push("OK");
	CHECK(!box.take(1000)); // uma por segundo
	CHECK(box.take(1500) == std::string(mark) + "OK");
	box.sent(1500, { Sent::Result::repeated, "", "", 0 });
	CHECK(box.take(3000) == std::string(mark) + "OK ·");
	box.sent(3000, { Sent::Result::refused, "", "", 0 });
	CHECK(box.empty());

	// Uma falha que não passa não prende a fila para sempre
	box.push("a");
	for (int i = 0; i < 5; ++i) {
		CHECK(box.take(10'000 + i * 10'000));
		box.sent(10'000 + i * 10'000, { Sent::Result::later, "", "", 5000 });
		CHECK(i == 4 || !box.take(10'000 + i * 10'000 + 4999));
	}
	CHECK(box.empty());

	bool all = true;
	for (int i = 0; i < 60; ++i)
		all = box.push(std::string(400, 'a')) && all;
	CHECK(!all);
}

void run_times()
{
	CHECK(parse_time("1970-01-02T00:00:01Z") == 86'401);
	CHECK(parse_time("2024-02-29T12:00:00.123Z") == 1'709'208'000);
	CHECK(!parse_time("2023-02-29T12:00:00Z") && !parse_time("ontem") && !parse_time(""));
	CHECK(encode("a b&c/ã~") == "a%20b%26c%2F%C3%A3~");
	CHECK(form({ { "a", "1 2" }, { "b", "=" } }) == "a=1%202&b=%3D");
}

// ---- Com a Twitch de mentira ----

// Uma transmissão curta: votação, conversa, papéis, fim ruim e reinício
void run_play()
{
	FakeTwitch fake;
	Settings settings = quick();

	settings.restart = Restart::vote;
	settings.round = 700;

	Game g(fake, "partida", settings);

	g.chat_sees("Você quer instruções?");
	fake.chat("ana", "sim"); // instruções demais para uma mensagem só
	g.chat_sees("diante de uma casinha");
	fake.chat("ana", "casa");
	fake.chat("bia", "entrar na casa");
	fake.chat("caio", "oi, gente! tudo bem?");
	fake.chat("davi", "norte");
	g.chat_sees("Você está dentro de uma casa");
	CHECK(!has(g.chat(), "oi, gente") && !has(g.chat(), "ravina de uns 6"));
	fake.chat("ana", "pegar lâmpada Kappa"); // sem fragmento de emote: é conversa
	fake.chat("bia", "!forçar pegar chaves"); // não é o streamer
	fake.chat("canal", "!forçar pegar lâmpada");
	g.chat_sees("pegar lâmpada (canal)");
	fake.chat("canal", "inventário");
	g.chat_sees("Lâmpada de latão");
	CHECK(has(g.chat(), "carregando o seguinte: Lâmpada de latão"));
	CHECK(!has(g.chat(), "Molho de chaves"));
	fake.chat("bia", "!pausar");
	fake.chat("dora", "!pausar", { "moderator" });
	g.chat_sees("ausa");
	fake.chat("dora", "!continuar", { "moderator" });
	fake.chat("canal", "!forçar desistir");
	g.chat_sees("Você quer mesmo desistir");
	fake.chat("canal", "!confirmar");
	g.sees("Começar outra expedição?");
	fake.chat("ana", "sim");
	fake.chat("bia", "sim");
	g.chat_sees("Expedição nº 2");
	CHECK(g.close() == 0);
	CHECK(fs::exists(g.directory() / "expedicao-0002.jsonl"));
	CHECK(!has(g.log(), "Aviso") && !has(g.log(), "Fila cheia") && !has(g.log(), "enviada"));
	CHECK(fake.validations() == 1); // a próxima seria daqui a uma hora

	// Fechar e abrir retoma a mesma partida, sem pedir login
	g.open();
	g.chat_sees("retomada");
	CHECK(fake.logins() == 1);
}

// A conta do jogo é a do streamer. Nada do que o jogo diz pode virar voto ou comando, chegue
// o eco antes ou depois da resposta, com ou sem a marca, e nem quando a resposta se perde.
void run_echo(const std::string &when)
{
	FakeTwitch fake;
	bool lost = when == "perdida";

	fake.echo = when == "antes" ? FakeTwitch::Echo::before :
		    when == "nunca" ? FakeTwitch::Echo::none : FakeTwitch::Echo::after;
	fake.strip_mark = true;

	Settings settings = quick();

	// Sem votação: qualquer eco aceito viraria uma ação na hora
	settings.mode = Mode::direct;
	settings.direct_interval = 0;

	Game g(fake, "eco-" + when, settings);
	int lines = 0;

	begin(g);
	for (const char *line : { "casa", "sair", "casa", "pegar lâmpada", "inventário",
				  "dizer norte", "n", "dizer sul" }) {
		if (lost && ++lines == 8) { // a resposta se perde, e só o texto identifica o eco
			auto l = fake.lock();

			fake.hang_send = true;
		}
		fake.chat("canal", line);
		g.sees(std::string("▸ ") + (line[0] == 'n' ? "norte" : line));
	}
	std::this_thread::sleep_for(std::chrono::milliseconds(lost ? 9500 : 600));
	fake.chat("canal", "olhar"); // o streamer continua sendo ouvido
	g.sees("▸ olhar");
	std::this_thread::sleep_for(std::chrono::milliseconds(300));
	CHECK(count(g.log(), "▸") == 10); // só o que foi digitado
}

void run_login()
{
	FakeTwitch fake;
	{
		auto l = fake.lock();

		fake.approve = false;
	}
	Game g(fake, "login", quick(), false);

	g.sees("https://www.twitch.tv/activate");
	g.sees("ABCDEFGH");
	g.type("norte");
	g.sees("Ainda não");
	std::this_thread::sleep_for(std::chrono::milliseconds(1500)); // ao menos um "pendente"
	{
		auto l = fake.lock();

		fake.device_expires = true;
	}
	g.sees("ABCDEFGH", 2);
	{
		auto l = fake.lock();

		fake.approve = true;
	}
	g.sees("Login feito.");
	g.sees("Conta: canal. Canal: canal.");
	g.chat_sees("Você quer instruções?");
	g.close();

	fs::path file = g.config().credentials;

	CHECK(fs::exists(file));
#ifndef _WIN32
	CHECK((fs::status(file).permissions() & fs::perms::all) ==
	      (fs::perms::owner_read | fs::perms::owner_write));
	CHECK((fs::status(file.parent_path()).permissions() & fs::perms::all) == fs::perms::owner_all);
#endif

	// Outro aplicativo não usa este login
	Auth other(fake.endpoints(), "outro-cliente", file);
	CHECK(other.check() == Auth::State::login_needed);

	// Arquivo estragado: novo login, sem travar
	replace_file(file, "{lixo");
	CHECK(Auth(fake.endpoints(), "cliente-de-teste", file).check() == Auth::State::login_needed);

	// Esquecer revoga e apaga
	Auth again(fake.endpoints(), "cliente-de-teste", file);
	auto device = again.begin_login();
	CHECK(device && again.poll_login(*device) == Auth::Poll::done);
	CHECK(again.check() == Auth::State::ready && again.account().login == "canal");
	std::string copy = read_file(file);
	again.forget();
	CHECK(!fs::exists(file) && again.check() == Auth::State::login_needed);
	replace_file(file, copy); // revogada: nem uma cópia serve
	CHECK(Auth(fake.endpoints(), "cliente-de-teste", file).check() == Auth::State::login_needed);

	// Uma autorização com menos permissões não serve
	{
		auto l = fake.lock();

		fake.scopes = { "user:read:chat" };
	}
	Auth few(fake.endpoints(), "cliente-de-teste", file);
	device = few.begin_login();
	CHECK(device && few.poll_login(*device) == Auth::Poll::done);
	CHECK(few.check() == Auth::State::login_needed);
	{
		auto l = fake.lock();

		fake.scopes = { "user:read:chat", "user:write:chat" };
	}

	// Fora do ar não é o mesmo que sem login
	Auth last(fake.endpoints(), "cliente-de-teste", file);
	device = last.begin_login();
	CHECK(device && last.poll_login(*device) == Auth::Poll::done);
	{
		auto l = fake.lock();

		fake.api_status = 503;
	}
	CHECK(last.check() == Auth::State::offline);
	CHECK(last.refresh() == Auth::State::offline);
	{
		auto l = fake.lock();

		fake.api_status = 0;
	}
	CHECK(last.check() == Auth::State::ready);
}

// A chave vence no meio do jogo: renova sem ninguém perceber, e guarda a nova
void run_refresh()
{
	FakeTwitch fake;
	Game g(fake, "renovacao", quick());

	begin(g);
	for (int i = 1; i <= 3; ++i) {
		fake.expire_access();
		fake.chat("ana", i % 2 ? "casa" : "sair");
		g.chat_sees(i == 1 ? "Você está dentro de uma casa" :
			    i == 2 ? "Você está de novo no fim da estrada" : "Você está dentro da casa");
		CHECK(fake.refreshes() >= i);
	}
	CHECK(!has(g.log(), "não enviada"));
	g.close();
	fake.expire_access();
	g.open(); // com a chave guardada por último
	g.chat_sees("retomada");
	CHECK(fake.logins() == 1);

	// Sem renovação, pede outro login e volta ao mesmo jogo
	fake.expire_all();
	g.type("!votos");
	g.sees("Login feito.");
	g.sees("Conectado ao chat.", 3);
	g.type("!forçar inventário");
	g.sees("inventário (canal)");
	CHECK(fake.logins() == 2);
}

// Queda no meio da votação: o relógio para, os votos ficam, e a expedição é a mesma
void run_drop()
{
	FakeTwitch fake;
	Settings settings = quick();

	settings.round = 3000;

	Game g(fake, "queda", settings);

	begin(g);
	fake.chat("ana", "casa");
	g.type("!votos");
	g.sees("casa");
	{
		auto l = fake.lock();

		fake.api_status = 503; // a volta demora
	}
	fake.hang_up();
	g.sees("O jogo espera");
	std::this_thread::sleep_for(std::chrono::milliseconds(6000)); // o dobro da rodada
	CHECK(!has(g.log(), "dentro de uma casa"));
	{
		auto l = fake.lock();

		fake.api_status = 0;
	}
	g.sees("Conectado ao chat.", 2);
	g.chat_sees("A conexão caiu por um momento");
	fake.chat("bia", "casa");
	g.sees("casa (2 de 2 votos)");
	g.sees("Você está dentro de uma casa");
}

// A troca de servidor pedida pela Twitch: sem assinar de novo e sem perder nem repetir
void run_reconnect()
{
	FakeTwitch fake;
	Settings settings = quick();

	settings.mode = Mode::direct;
	settings.direct_interval = 0;

	Game g(fake, "reconexao", settings);

	begin(g);
	int before = fake.subscriptions();

	for (int i = 0; i < 5; ++i) {
		int open = fake.connections();

		fake.reconnect();
		fake.chat("ana", i % 2 ? "sair" : "casa");
		fake.repeat_last(); // a mesma entrega, duas vezes
		g.wait([&] { return fake.connections() == open + 1; }, "nova conexão");
		std::this_thread::sleep_for(std::chrono::milliseconds(400));
	}
	g.sees("Você está dentro da casa", 2);
	CHECK(fake.subscriptions() == before);
	CHECK(count(g.log(), "Conectado ao chat.") == 1 && !has(g.log(), "O jogo espera"));
	CHECK(count(g.log(), "▸ casa (ana)") == 3);

	// Um endereço suspeito não é seguido: começa de novo
	fake.reconnect("ws://example.com/ws");
	g.sees("Conectado ao chat.", 2);
	CHECK(fake.subscriptions() > before);
}

// Sem notícias além do combinado, a conexão caiu, mesmo que o sistema não avise
void run_silence()
{
	FakeTwitch fake;
	{
		auto l = fake.lock();

		fake.keepalive = 1;
	}
	Game g(fake, "mudo", quick());

	begin(g);
	std::this_thread::sleep_for(std::chrono::seconds(7));
	CHECK(count(g.log(), "Conectado") == 1); // com keepalive, fica
	{
		auto l = fake.lock();

		fake.silent = true;
	}
	g.sees("O jogo espera");
	{
		auto l = fake.lock();

		fake.silent = false;
	}
	g.sees("Conectado ao chat.", 2);
}

void run_revoke()
{
	FakeTwitch fake;
	Game g(fake, "revogacao", quick());

	begin(g);
	fake.revoke("authorization_revoked");
	g.sees("A autorização foi retirada.");
	g.sees("Conectado ao chat.", 2); // depois de outro login
	CHECK(fake.logins() == 2);
	fake.revoke("chat_user_banned");
	CHECK(g.ended() == 1);
	CHECK(has(g.log(), "encerrou o acesso ao chat: chat_user_banned"));

	// Assinatura recusada: 403 não tem conserto; o resto, tenta de novo
	{
		auto l = fake.lock();

		fake.subscribe_status = 500;
	}
	g.open();
	g.sees("Não consegui assinar o chat");
	g.sees("Conectado ao chat.", 3);
	g.close();
	{
		auto l = fake.lock();

		fake.subscribe_status = 403;
	}
	g.open();
	CHECK(g.ended() == 1);
	CHECK(has(g.log(), "não pode ler o chat"));
}

void run_moderation()
{
	FakeTwitch fake;
	Settings settings = quick();

	settings.round = 1500;

	Game g(fake, "moderacao", settings);

	begin(g);
	std::string id = fake.chat("ana", "norte");
	fake.chat("bia", "sul");
	fake.chat("caio", "casa");
	fake.remove_message(id);
	fake.remove_user("bia");
	g.sees("casa (1 de 1 voto)");
	fake.raw("{lixo");
	fake.raw("{\"metadata\":{\"message_type\":\"notification\"},\"payload\":{\"event\":7}}");
	fake.event("channel.chat.message", nullptr);
	fake.event("channel.chat.message", { { "message_id", 3 } });
	fake.chat("ana", "sair");
	g.sees("sair (1 de 1 voto)");
}

void run_age()
{
	FakeTwitch fake;
	Settings settings = quick();

	settings.min_account_days = 30;
	settings.round = 1500;
	{
		auto l = fake.lock();

		fake.created["u-velha"] = "2015-03-01T10:00:00Z";
		fake.created["u-nova"] = "2999-01-01T00:00:00Z";
	}
	Game g(fake, "idade", settings);

	begin(g);
	fake.chat("nova", "norte");
	fake.chat("fantasma", "sul");
	fake.chat("velha", "casa");
	g.sees("casa (1 de 1 voto)");
}

void run_refusals()
{
	FakeTwitch fake;
	Settings settings = quick();

	settings.mode = Mode::direct;
	settings.direct_interval = 0;

	Game g(fake, "recusas", settings);

	begin(g);
	g.chat_sees("casinha de tijolos");
	{
		auto l = fake.lock();

		fake.send_status = 429;
	}
	fake.chat("ana", "casa");
	g.chat_sees("Você está dentro de uma casa"); // chega mesmo assim
	{
		auto l = fake.lock();

		fake.send_drop = "msg_duplicate";
	}
	fake.chat("ana", "pegar chaves");
	g.chat_sees("pegar chaves (ana) ·");
	{
		auto l = fake.lock();

		fake.send_drop = "msg_rejected";
	}
	fake.chat("ana", "pegar lâmpada");
	g.sees("msg_rejected");

	Auth ready(fake.endpoints(), "cliente-de-teste", g.config().credentials);
	const std::pair<const char *, Sent::Result> reasons[] = {
		{ "unique_mode", Sent::Result::repeated }, { "slow_mode", Sent::Result::later },
		{ "automod_held", Sent::Result::refused },
	};
	CHECK(ready.check() == Auth::State::ready);
	for (const auto &[code, result] : reasons) {
		{
			auto l = fake.lock();

			fake.send_drop = code;
		}
		CHECK(Api(fake.endpoints(), ready).send("100", "a").result == result);
	}
	fake.chat("ana", "inventário");
	g.chat_sees("Molho de chaves, Lâmpada");

	// Se nem conectou, a mensagem não saiu: pode tentar de novo. Erro da Twitch: não se sabe
	Endpoints nowhere{ "http://127.0.0.1:1", "http://127.0.0.1:1", "", true };
	Auth auth(nowhere, "cliente-de-teste", g.directory() / "nada.json");
	CHECK(Api(nowhere, auth).send("1", "a").result == Sent::Result::later);
	{
		auto l = fake.lock();

		fake.api_status = 500;
	}
	CHECK(Api(fake.endpoints(), auth).send("1", "a").result == Sent::Result::unknown);
}

void run_other()
{
	FakeTwitch fake;
	{
		Game g(fake, "outro", quick(), true, "outro");

		g.sees("Conta: canal. Canal: outro.");
		g.chat_sees("Você quer instruções?");
	}
	Game g(fake, "inexistente", quick(), true, "ninguem");

	CHECK(g.ended() == 1);
	CHECK(has(g.log(), "O canal \"ninguem\" não existe."));
}

#ifdef _WIN32
#define popen _popen
#define pclose _pclose
#endif

std::string output_of(const std::string &command)
{
	std::string all;
	char part[512];
#ifdef _WIN32
	FILE *p = popen(("\"" + command + "\"").c_str(), "r");
#else
	FILE *p = popen(command.c_str(), "r");
#endif

	while (p && std::fgets(part, sizeof(part), p))
		all += part;
	if (p)
		all += "código " + std::to_string(pclose(p) != 0);
	return all;
}

// O executável de verdade
void run_program(const std::string &program, const std::string &extra)
{
	FakeTwitch fake;
	fs::path dir = clean_directory(extra.empty() ? "programa" : "programa-hud");
	std::string start = "\"" + program + "\" --servidor " + fake.url() +
			    " --cliente cliente-de-teste --credenciais \"" +
			    to_utf8(dir / "login.json") + "\" --pasta \"" + to_utf8(dir / "jogo") + "\"" + extra;
	// Sem --config, vale o configuracao.json da pasta das expedições
	const fs::path settings = extra.empty() ? dir / "config.json" : dir / "jogo" / "configuracao.json";

	fs::create_directories(dir / "jogo");
	{
		std::ofstream(settings) << "{ \"modo\": \"direto\" }";
	}
	std::thread streamer([&] {
		auto end = std::chrono::steady_clock::now() + std::chrono::seconds(30);
		std::string all;
		bool answered = false;

		while (std::chrono::steady_clock::now() < end && !has(all, "casinha")) {
			all.clear();
			for (const auto &s : fake.sent())
				all += s;
			if (!answered && has(all, "instruções?")) {
				answered = true;
				fake.chat("ana", "não");
			}
			std::this_thread::sleep_for(std::chrono::milliseconds(20));
		}
		CHECK(has(all, "casinha"));
		fake.revoke("user_removed"); // termina sozinho
	});
#ifdef _WIN32
	std::string quiet = " 2>&1 < NUL";
#else
	std::string quiet = " 2>&1 < /dev/null";
#endif
	std::string out = output_of(
		start + (extra.empty() ? " --config \"" + to_utf8(settings) + "\"" : "") + quiet);

	streamer.join();
	CHECK(has(out, "ABCDEFGH") && has(out, "Conta: canal") && has(out, "casinha"));
	CHECK(has(out, "código 1"));
	CHECK(fake.problems().empty());
	for (const auto &s : fake.secrets())
		CHECK(!has(out, s));

	const size_t said = fake.sent().size();

	out = output_of(start + " --verificar" + quiet);
	CHECK(has(out, "ok      Eventos do chat") && has(out, "Tudo certo.") && has(out, "código 0"));
	CHECK(has(out, "Páginas para o OBS") == !extra.empty());
	CHECK(fake.sent().size() == said && fake.problems().empty());
	for (const auto &s : fake.secrets())
		CHECK(!has(out, s));

	out = output_of("\"" + program + "\" --verificar --servidor http://127.0.0.1:1 --credenciais \"" +
			to_utf8(dir / "nenhum.json") + "\" --pasta \"" + to_utf8(dir / "jogo") + "\"" + quiet);
	CHECK(has(out, "FALHOU  Login da Twitch") && has(out, "FALHOU  Eventos do chat") && has(out, "código 1"));

	out = output_of(start + " --esquecer-login" + quiet);
	CHECK(has(out, "Login apagado.") && has(out, "código 0") && !fs::exists(dir / "login.json"));

	const std::string exe = "\"" + program + "\"";
	for (const char *bad : { " --servidor http://example.com:80", " --servidor http://127.0.0.1:80@x",
				 " --servidor https://127.0.0.1:80", " --servidor http://127.0.0.1:",
				 " --servidor http://127.0.0.1:80", " --canal", " --nada" })
		CHECK(has(output_of(exe + bad + quiet), "código 1"));
	CHECK(has(output_of(exe + " --help" + quiet), "código 0"));
	if (failures)
		std::printf("%s\n", out.c_str());
}

} // namespace

int main(int argc, char **argv)
{
	std::setvbuf(stdout, nullptr, _IONBF, 0); // para ver algo se o teste travar

	std::string test = argc > 1 ? argv[1] : "";
	const std::map<std::string, void (*)()> tests = {
		{ "eventos", run_events },     { "conexao", run_link_rules },
		{ "textos", run_texts },       { "caixa", run_outbox },
		{ "horas", run_times },        { "partida", run_play },
		{ "login", run_login },
		{ "renovacao", run_refresh },  { "queda", run_drop },
		{ "reconexao", run_reconnect }, { "mudo", run_silence },
		{ "revogacao", run_revoke },   { "moderacao", run_moderation },
		{ "idade", run_age },          { "recusas", run_refusals },
		{ "outro", run_other },
	};

	if (auto t = tests.find(test); t != tests.end() && argc == 2)
		t->second();
	else if (test == "conexao" && argc > 3) // quedas ao acaso
		run_link(static_cast<unsigned>(std::atoi(argv[2])),
			 static_cast<unsigned>(std::atoi(argv[3])));
	else if (test == "eco" && argc > 2)
		run_echo(argv[2]);
	else if (test == "programa" && argc > 2)
		run_program(argv[2], argc > 3 ? std::string(" ") + argv[3] : "");
	else
		return 2;
	return failures != 0;
}
