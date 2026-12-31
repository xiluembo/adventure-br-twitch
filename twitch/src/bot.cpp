#include "advent/twitch/bot.hpp"

#include <chrono>

namespace advent::twitch {
namespace {

constexpr Millis hour = 3'600'000;
constexpr Millis noticeable = 5'000; // queda que vale avisar ao chat

Millis steady()
{
	using namespace std::chrono;

	return duration_cast<milliseconds>(steady_clock::now().time_since_epoch()).count();
}

void earliest(std::optional<Millis> &first, std::optional<Millis> other)
{
	if (other && (!first || *other < *first))
		first = other;
}

} // namespace

Bot::Bot(Config config, Settings settings, std::filesystem::path directory,
	 Session::Hooks hooks, Print print)
	: config_(std::move(config)), settings_(settings), hooks_(hooks),
	  print_(std::move(print)),
	  auth_(config_.endpoints, config_.client, config_.credentials),
	  api_(config_.endpoints, auth_),
	  link_(config_.endpoints.events, config_.endpoints.local),
	  session_(settings, std::move(directory), hooks)
{
}

Bot::~Bot()
{
	{
		std::lock_guard lock(mutex_);

		closing_ = true;
		jobs_.clear();
	}
	work_.notify_all();
	if (worker_.joinable())
		worker_.join();
	sockets_.clear();
}

void Bot::post(Task task)
{
	std::lock_guard lock(mutex_);

	mail_.push_back(std::move(task));
	wake_.notify_one();
}

void Bot::job(Task task, bool first)
{
	std::lock_guard lock(mutex_);

	if (first)
		jobs_.push_front(std::move(task));
	else
		jobs_.push_back(std::move(task));
	work_.notify_one();
}

void Bot::work()
{
	for (;;) {
		Task task;
		{
			std::unique_lock lock(mutex_);

			work_.wait(lock, [&] { return closing_ || !jobs_.empty(); });
			if (closing_)
				return;
			task = std::move(jobs_.front());
			jobs_.pop_front();
		}
		try {
			task();
		} catch (const std::exception &e) {
			post([this, why = std::string(e.what())] {
				quit(1, "erro inesperado: " + why);
			});
		}
	}
}

void Bot::stop()
{
	post([this] { done_ = true; });
}

void Bot::quit(int result, const std::string &why)
{
	done_ = true;
	result_ = result;
	print_(why);
}

void Bot::type(std::string line)
{
	post([this, line = std::move(line)] {
		Message m;

		if (!started_ || !link_.up()) {
			print_("Ainda não: o jogo espera a conexão com a Twitch.");
			return;
		}
		m.id = "terminal";
		m.user = channel_.id;
		m.login = m.name = channel_.login;
		m.text = line;
		m.role = Role::streamer;
		session_.message(played_, m);
	});
}

// ---- Login ----

void Bot::sign_in()
{
	check_at_.reset();
	job([this] {
		Auth::State state = auth_.check();
		std::string error = auth_.error();
		Account account = auth_.account(), channel = account;

		if (state == Auth::State::ready && !config_.channel.empty() &&
		    config_.channel != account.login) {
			bool found = true;
			auto user = api_.find_user(config_.channel, found);

			if (!found) {
				post([this] {
					quit(1, "O canal \"" + config_.channel + "\" não existe.");
				});
				return;
			}
			channel = user.value_or(Account{});
			if (!user) {
				state = api_.login_lost() ? Auth::State::login_needed
							  : Auth::State::offline;
				error = api_.error();
			}
		}
		post([=, this] { signed_in(state, account, channel, error); });
	});
}

void Bot::signed_in(Auth::State state, const Account &account, const Account &channel,
		    const std::string &error)
{
	Millis now = steady();

	if (state == Auth::State::login_needed) {
		lose_login();
		return;
	}
	if (state == Auth::State::offline) {
		// Quem já está jogando continua: a conferência fica para daqui a pouco
		if (!failures_)
			print_("A Twitch não respondeu (" + error + "). Vou tentar de novo.");
		check_at_ = now + std::min<Millis>(60'000, Millis(2'000) << std::min(failures_, 5));
		++failures_;
		return;
	}
	if (!error.empty())
		print_("Aviso: " + error);
	failures_ = 0;
	check_at_ = now + hour;
	if (stage_ == Stage::playing)
		return;
	print_("Conta: " + account.login + ". Canal: " + channel.login + ".");
	stage_ = Stage::playing;
	speaker_ = account;
	channel_ = channel;
	outbox_.set_privileged(account.id == channel.id);
	link_.start(now);
}

void Bot::lose_login()
{
	if (stage_ == Stage::waiting_login && poll_at_)
		return; // já está esperando
	link_.stop();
	stage_ = Stage::waiting_login;
	check_at_.reset();
	ask_login();
}

void Bot::ask_login()
{
	poll_at_.reset();
	job([this] {
		auto device = auth_.begin_login();
		std::string error = auth_.error();

		post([=, this] {
			Millis now = steady();

			if (!device) {
				print_("Não consegui pedir o login (" + error +
				       "). Vou tentar de novo.");
				device_until_ = 0;
				poll_at_ = now + 10'000;
				return;
			}
			device_ = *device;
			device_until_ = now + device->lifetime * Millis(1000);
			poll_at_ = now + device->interval * Millis(1000);
			print_("Para entrar, abra " + device->url +
			       "\ncom a conta que vai falar no chat, e confira o código: " +
			       device->user_code);
		});
	});
}

void Bot::poll_login()
{
	poll_at_.reset();
	if (steady() >= device_until_) {
		ask_login();
		return;
	}
	job([this, device = device_] {
		Auth::Poll poll = auth_.poll_login(device);
		std::string error = auth_.error();

		post([=, this] {
			switch (poll) {
			case Auth::Poll::done:
				print_("Login feito.");
				if (!error.empty())
					print_("Aviso: " + error);
				sign_in();
				return;
			case Auth::Poll::expired:
				print_("O código não vale mais (" + error + ").");
				ask_login();
				return;
			case Auth::Poll::slower:
				device_.interval += 5;
				break;
			default:
				break;
			}
			poll_at_ = steady() + device_.interval * Millis(1000);
		});
	});
}

// ---- Conexão ----

void Bot::obey()
{
	for (auto &order : link_.take()) {
		switch (order.what) {
		case Do::What::connect: {
			int id = order.connection;

			sockets_[id] = std::make_unique<Socket>(
				order.text,
				[this, id](std::string text) {
					post([this, id, text = std::move(text)] {
						link_.received(steady(), id, text);
					});
				},
				[this, id](std::string why) {
					post([this, id, why = std::move(why)] {
						if (link_.up())
							print_("A conexão foi encerrada: " + why);
						link_.closed(steady(), id);
					});
				});
			break;
		}
		case Do::What::drop:
			if (auto it = sockets_.find(order.connection); it != sockets_.end())
				it->second->hang_up();
			break;
		case Do::What::subscribe:
			subscribe(order.text);
			break;
		case Do::What::deliver:
			deliver(*order.envelope);
			break;
		case Do::What::up:
			print_("Conectado ao chat.");
			if (!started_) {
				started_ = true;
				session_.start(played_, fresh_, config_.campaign);
			} else if (down_since_ && steady() - *down_since_ >= noticeable) {
				outbox_.push("A conexão caiu por um momento, e o jogo esperou. "
					     "Se o seu voto não contou, mande de novo.");
			}
			down_since_.reset();
			break;
		case Do::What::down:
			print_("Sem conexão com o chat. O jogo espera.");
			down_since_ = steady();
			break;
		case Do::What::revoked:
			if (order.text == "authorization_revoked") {
				print_("A autorização foi retirada.");
				lose_login();
			} else {
				quit(1, "A Twitch encerrou o acesso ao chat: " + order.text);
			}
			break;
		}
	}
	for (auto it = sockets_.begin(); it != sockets_.end();)
		it = it->second->finished() ? sockets_.erase(it) : std::next(it);
}

// A Twitch espera 10 segundos por uma assinatura, então passa na frente
void Bot::subscribe(const std::string &session)
{
	job([this, session, channel = channel_.id] {
		nlohmann::json who = { { "broadcaster_user_id", channel },
				       { "user_id", auth_.account().id } };
		int status = api_.subscribe("channel.chat.message", who, session);
		bool lost = api_.login_lost();
		std::string error = api_.error();
		bool ok = status == 409 || (status >= 200 && status < 300);

		for (const char *event :
		     { "channel.chat.message_delete", "channel.chat.clear_user_messages" }) {
			int more = ok ? api_.subscribe(event, who, session) : 200;

			if (more != 409 && (more < 200 || more >= 300))
				post([this, event, why = api_.error()] {
					print_(std::string("Aviso: sem ") + event + " (" + why +
					       "). Mensagens apagadas podem continuar valendo.");
				});
		}
		post([=, this] {
			if (lost) {
				lose_login();
			} else if (status == 403) {
				quit(1, "A conta não pode ler o chat desse canal: " + error);
			} else {
				if (!ok)
					print_("Não consegui assinar o chat: " + error);
				link_.subscribed(steady(), session, ok);
			}
		});
	}, true);
}

void Bot::deliver(const Envelope &e)
{
	if (!e.payload.contains("event") || !started_)
		return;

	const auto &event = e.payload["event"];

	if (e.subscription == "channel.chat.message") {
		if (auto m = read_message(event, speaker_.id))
			hear(std::move(*m));
	} else if (e.subscription == "channel.chat.message_delete") {
		std::string id = text_at(event, "/message_id");

		std::erase_if(held_, [&](const Message &m) { return m.id == id; });
		for (auto &[user, waiting] : strangers_)
			std::erase_if(waiting, [&](const Message &m) { return m.id == id; });
		session_.message_deleted(played_, id);
	} else if (e.subscription == "channel.chat.clear_user_messages") {
		std::string user = text_at(event, "/target_user_id");

		strangers_.erase(user);
		session_.user_removed(played_, user);
	}
}

// ---- Chat ----

void Bot::hear(Message m)
{
	if (m.user == speaker_.id) {
		switch (outbox_.mine(m.id, m.text)) {
		case Outbox::Mine::yes:
			return;
		case Outbox::Mine::wait:
			held_.push_back(std::move(m));
			return;
		case Outbox::Mine::no:
			break;
		}
	}
	if (settings_.min_account_days > 0 && m.role < Role::moderator) {
		auto age = ages_.find(m.user);

		if (age == ages_.end()) {
			auto &waiting = strangers_[m.user];

			if (waiting.size() < 3)
				waiting.push_back(std::move(m));
			ask_ages();
			return;
		}
		m.account_days = age->second;
	}
	session_.message(played_, m);
}

void Bot::ask_ages()
{
	std::vector<std::string> ids;

	if (asking_ages_ || strangers_.empty())
		return;
	asking_ages_ = true;
	for (const auto &[user, waiting] : strangers_)
		if (ids.size() < 100)
			ids.push_back(user);
	job([this, ids] {
		auto created = api_.created(ids);

		post([this, ids, created] {
			std::int64_t today = std::chrono::duration_cast<std::chrono::seconds>(
				std::chrono::system_clock::now().time_since_epoch()).count();

			asking_ages_ = false;
			for (const auto &id : ids) {
				auto waiting = strangers_.extract(id);
				auto at = created.find(id);

				if (at == created.end())
					continue; // sem saber a idade, não participa por ora
				ages_[id] = static_cast<int>((today - at->second) / 86'400);
				if (waiting)
					for (auto &m : waiting.mapped())
						hear(std::move(m));
			}
			ask_ages();
		});
	});
}

void Bot::send()
{
	if (!link_.up())
		return;

	auto text = outbox_.take(steady());

	if (!text)
		return;
	job([this, channel = channel_.id, text = *text] {
		Sent sent = api_.send(channel, text);
		bool lost = api_.login_lost();

		post([=, this] {
			if (sent.result == Sent::Result::unknown)
				print_("Não sei se uma mensagem chegou ao chat: " + sent.why);
			else if (sent.result == Sent::Result::refused)
				print_("Mensagem não enviada: " + sent.why);
			outbox_.sent(steady(), sent);
			for (auto &m : std::exchange(held_, {}))
				hear(std::move(m));
			if (lost)
				lose_login();
		});
	});
}

void Bot::show()
{
	auto said = session_.take_output();

	for (const auto &out : said) {
		print_(out.kind == Output::Kind::game ? "\n" + out.text + "\n" : "** " + out.text);
		if (out.kind != Output::Kind::log && !outbox_.push(out.text))
			print_("Fila cheia: uma mensagem antiga não foi para o chat.");
	}
	if (started_ && config_.watch)
		config_.watch(session_, said, link_.up());
}

// ---- Tempo ----

void Bot::advance(Millis now)
{
	if (started_ && link_.up())
		played_ += now - last_;
	last_ = now;
}

std::optional<Millis> Bot::next_time() const
{
	std::optional<Millis> first = link_.deadline();

	earliest(first, check_at_);
	earliest(first, poll_at_);
	if (link_.up()) {
		earliest(first, outbox_.deadline());
		if (started_)
			if (auto at = session_.deadline())
				earliest(first, last_ + (*at - played_));
	}
	return first;
}

int Bot::run(bool fresh)
{
	fresh_ = fresh;
	last_ = steady();
	worker_ = std::thread([this] { work(); });
	sign_in();
	while (!done_) {
		std::deque<Task> mail;
		{
			std::unique_lock lock(mutex_);
			auto until = next_time();
			auto awake = [&] { return !mail_.empty(); };

			if (until)
				wake_.wait_for(lock,
					       std::chrono::milliseconds(
						       std::max<Millis>(0, *until - steady())),
					       awake);
			else
				wake_.wait(lock, awake);
			mail.swap(mail_);
		}
		// Um recado pode derrubar ou levantar a conexão: o relógio anda antes de cada um
		for (auto &task : mail) {
			advance(steady());
			task();
			obey();
		}

		Millis now = steady();

		advance(now);
		link_.tick(now);
		obey();
		if (check_at_ && now >= *check_at_)
			sign_in();
		if (poll_at_ && now >= *poll_at_)
			poll_login();
		if (started_ && link_.up())
			session_.tick(played_);
		show();
		send();
	}
	link_.stop();
	obey();
	if (started_)
		session_.close();
	return result_;
}

} // namespace advent::twitch
