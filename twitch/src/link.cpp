#include "advent/twitch/link.hpp"

#include <algorithm>

namespace advent::twitch {
namespace {

constexpr Millis welcome_time = 15'000; // para conectar e ser recebida
constexpr Millis slack = 5'000;         // atraso tolerado além do combinado
constexpr Millis longest_wait = 60'000;
constexpr std::size_t remembered = 2'000;

// "wss://a.b:1/c" -> "a.b"
std::string host_of(const std::string &url)
{
	auto from = url.find("://");

	if (from == std::string::npos)
		return "";
	from += 3;
	return url.substr(from, url.find_first_of("/:?#@\\", from) - from);
}

} // namespace

void Link::push(Do::What what, int connection, std::string text)
{
	out_.push_back({ what, connection, std::move(text), std::nullopt });
}

std::vector<Do> Link::take() { return std::exchange(out_, {}); }

void Link::open(std::optional<Connection> &slot, Millis now, const std::string &url)
{
	slot = Connection{ ++last_id_, "", 15'000, now + welcome_time };
	push(Do::What::connect, slot->id, url);
}

void Link::drop(std::optional<Connection> &slot)
{
	if (slot)
		push(Do::What::drop, slot->id);
	slot.reset();
}

void Link::start(Millis now)
{
	stop();
	on_ = true;
	attempts_ = 0;
	open(current_, now, url_);
}

void Link::stop()
{
	on_ = false;
	drop(next_);
	drop(current_);
	retry_at_.reset();
	if (std::exchange(up_, false))
		push(Do::What::down);
}

// Recomeça do zero, esperando cada vez mais: 0, 1, 2, 4... 60 segundos
void Link::fail(Millis now)
{
	drop(next_);
	drop(current_);
	if (up_ && now - up_since_ >= longest_wait)
		attempts_ = 0;
	retry_at_ = now + (attempts_ ? std::min(longest_wait, Millis(1000) << (attempts_ - 1)) : 0);
	attempts_ = std::min(attempts_ + 1, 10);
	if (std::exchange(up_, false))
		push(Do::What::down);
}

bool Link::repeated(const std::string &id)
{
	if (id.empty())
		return false;
	if (!seen_.insert(id).second)
		return true;
	seen_order_.push_back(id);
	if (seen_order_.size() > remembered) {
		seen_.erase(seen_order_.front());
		seen_order_.pop_front();
	}
	return false;
}

bool Link::trusted(const std::string &url) const
{
	std::string host = host_of(url), end = ".twitch.tv";

	if (local_)
		return url.rfind("ws://", 0) == 0 && (host == "127.0.0.1" || host == "localhost");
	return url.rfind("wss://", 0) == 0 && host.size() > end.size() &&
	       host.compare(host.size() - end.size(), end.size(), end) == 0;
}

void Link::received(Millis now, int connection, const std::string &text)
{
	bool is_next = next_ && next_->id == connection;

	if (!is_next && (!current_ || current_->id != connection))
		return; // de uma conexão já largada

	Connection &c = is_next ? *next_ : *current_;
	auto e = read_envelope(text);

	if (!c.session.empty())
		c.until = now + c.silence;
	if (!e)
		return;
	if (e->type == "session_welcome") {
		nlohmann::json::json_pointer where("/session/keepalive_timeout_seconds");

		c.session = text_at(e->payload, "/session/id");
		if (e->payload.contains(where) && e->payload.at(where).is_number_integer())
			c.silence = std::clamp<Millis>(e->payload.at(where).get<Millis>(), 1, 600) *
					    1000 + slack;
		c.until = now + c.silence;
		if (is_next) { // as assinaturas vêm junto
			drop(current_);
			current_ = std::exchange(next_, std::nullopt);
		} else {
			push(Do::What::subscribe, c.id, c.session);
		}
	} else if (e->type == "session_reconnect") {
		std::string url = text_at(e->payload, "/session/reconnect_url");

		if (is_next || next_)
			return;
		if (up_ && trusted(url))
			open(next_, now, url);
		else
			fail(now);
	} else if (e->type == "revocation") {
		if (text_at(e->payload, "/subscription/type") == "channel.chat.message") {
			std::string why = text_at(e->payload, "/subscription/status");

			stop();
			push(Do::What::revoked, 0, why);
		}
	} else if (e->type == "notification" && !repeated(e->id)) {
		out_.push_back({ Do::What::deliver, 0, "", std::move(e) });
	}
}

void Link::closed(Millis now, int connection)
{
	if (next_ && next_->id == connection) {
		next_.reset();
		if (!current_)
			fail(now);
	} else if (current_ && current_->id == connection) {
		current_.reset();
		if (!next_)
			fail(now);
	}
}

void Link::subscribed(Millis now, const std::string &session, bool ok)
{
	if (!current_ || current_->session != session || up_)
		return;
	if (!ok) {
		fail(now);
		return;
	}
	up_ = true;
	up_since_ = now;
	push(Do::What::up);
}

void Link::tick(Millis now)
{
	if (!on_)
		return;
	if (next_ && now >= next_->until) {
		drop(next_);
		if (!current_)
			fail(now);
	}
	if (current_ && now >= current_->until) {
		if (next_)
			drop(current_);
		else
			fail(now);
	}
	if (retry_at_ && now >= *retry_at_) {
		retry_at_.reset();
		open(current_, now, url_);
	}
}

std::optional<Millis> Link::deadline() const
{
	std::optional<Millis> first = retry_at_;

	for (const auto *c : { &current_, &next_ })
		if (*c && (!first || (*c)->until < *first))
			first = (*c)->until;
	return first;
}

} // namespace advent::twitch
