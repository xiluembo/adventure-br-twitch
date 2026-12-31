#include "advent/twitch/socket.hpp"

#include <httplib.h>

#include "advent/twitch/http.hpp"

namespace advent::twitch {
namespace {

std::string talk(const std::string &url, const std::atomic<bool> &stop,
		 const std::function<void(std::string)> &text)
{
	using namespace httplib::ws;

	WebSocketClient client(url);
	std::string message;

	client.set_connection_timeout(8);
	client.set_write_timeout(5);
	client.set_websocket_ping_interval(0); // a Twitch desliga quem manda algo além de pong
	client.set_websocket_max_message_length(1 << 20);
	client.set_read_timeout(std::chrono::milliseconds(200)); // para notar hang_up()
	if (auto proxy = proxy_for(url))
		client.set_proxy(proxy->host, proxy->port);

	auto result = client.connect();

	if (!result)
		return httplib::to_string(result.error());
	while (!stop) {
		switch (client.read(message)) {
		case Text:
			if (!stop)
				text(message);
			break;
		case Fail: {
			std::string why = std::to_string(static_cast<int>(client.close_status()));

			return client.close_reason().empty() ? why
							     : why + " " + client.close_reason();
		}
		default:
			break;
		}
	}
	return "";
}

} // namespace

Socket::Socket(std::string url, std::function<void(std::string)> text,
	       std::function<void(std::string)> closed)
	: thread_([this, url = std::move(url), text = std::move(text),
		   closed = std::move(closed)] {
		std::string why;

		try {
			why = talk(url, stop_, text);
		} catch (const std::exception &e) {
			why = e.what();
		}
		if (!stop_)
			closed(why);
		finished_ = true;
	})
{
}

Socket::~Socket()
{
	hang_up();
	thread_.join();
}

} // namespace advent::twitch
