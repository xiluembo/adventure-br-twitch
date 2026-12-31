#include "advent/twitch/outbox.hpp"

#include <algorithm>
#include <cstring>

namespace advent::twitch {

const char mark[] = "\xF0\x9F\x95\xAF\xEF\xB8\x8F "; // vela e seletor de emoji

namespace {

constexpr std::size_t longest = 450; // o limite da Twitch é 500, com a marca
constexpr std::size_t longest_queue = 40;
constexpr Millis window = 30'000;    // da contagem de mensagens da Twitch
constexpr int most_tries = 5;

bool continues(char c) { return (static_cast<unsigned char>(c) & 0xC0) == 0x80; }

std::size_t letters(const std::string &s)
{
	return static_cast<std::size_t>(
		std::count_if(s.begin(), s.end(), [](char c) { return !continues(c); }));
}

// Um espaço no lugar de vários
std::string squeeze(const std::string &s)
{
	std::string out;

	for (char c : s) {
		if (c == ' ' || c == '\t' || c == '\r' || c == '\n') {
			if (!out.empty() && out.back() != ' ')
				out += ' ';
		} else {
			out += c;
		}
	}
	while (!out.empty() && out.back() == ' ')
		out.pop_back();
	return out;
}

bool starts_upper(const std::string &s)
{
	unsigned char a = static_cast<unsigned char>(s[0]);

	if (a == 0xC3 && s.size() > 1) // de À a Þ
		return static_cast<unsigned char>(s[1]) < 0x9F;
	return a >= 'A' && a <= 'Z';
}

// Só o que não é a marca, sem depender do seletor de emoji
std::string bare(const std::string &text)
{
	std::string s = squeeze(text);

	if (s.compare(0, 4, mark, 4) == 0)
		s.erase(0, 4);
	if (s.compare(0, 3, mark + 4, 3) == 0)
		s.erase(0, 3);
	return squeeze(s);
}

void keep(std::deque<std::string> &list, std::string item)
{
	list.push_back(std::move(item));
	if (list.size() > 200)
		list.pop_front();
}

} // namespace

std::string flatten(const std::string &text)
{
	std::string out, last;
	std::size_t from = 0;

	while (from <= text.size()) {
		auto end = std::min(text.find('\n', from), text.size());
		std::string line = squeeze(text.substr(from, end - from));

		from = end + 1;
		if (!line.empty()) {
			// Linhas curtas sem pontuação são itens; as compridas, uma frase dobrada
			bool item = !last.empty() && letters(last) < 40 &&
				    !std::strchr(".!?:;,\"')", last.back()) && starts_upper(line);

			if (!out.empty())
				out += item ? ", " : " ";
			out += line;
		}
		last = line;
	}
	return out;
}

std::vector<std::string> split(const std::string &text, std::size_t most)
{
	std::vector<std::string> parts;
	std::string rest = text;

	while (letters(rest) > most) {
		std::size_t end = 0, word = 0, sentence = 0;

		for (std::size_t n = 0; end < rest.size(); ++end) {
			if (!continues(rest[end]) && ++n > most)
				break;
			if (rest[end] == ' ') {
				word = end;
				if (end && std::strchr(".!?:", rest[end - 1]))
					sentence = end;
			}
		}
		if (sentence >= end / 3)
			word = sentence;
		if (word)
			end = word;
		parts.push_back(rest.substr(0, end));
		rest.erase(0, end + (word ? 1 : 0));
	}
	if (!rest.empty())
		parts.push_back(rest);
	return parts;
}

bool Outbox::push(const std::string &text)
{
	bool fits = true;

	for (auto &part : split(flatten(text), longest))
		queue_.push_back(std::move(part));
	while (queue_.size() > longest_queue) {
		queue_.pop_front();
		fits = false;
	}
	return fits;
}

// Moderadores: 100 mensagens a cada 30 segundos. Os outros: 20, e uma por segundo.
Millis Outbox::next_time() const
{
	std::size_t most = privileged_ ? 80 : 18;
	Millis at = not_before_;

	if (!times_.empty())
		at = std::max(at, times_.back() + (privileged_ ? 300 : 1'200));
	if (times_.size() >= most)
		at = std::max(at, times_[times_.size() - most] + window);
	return at;
}

std::optional<Millis> Outbox::deadline() const
{
	return flying_ || queue_.empty() ? std::nullopt : std::optional(next_time());
}

std::optional<std::string> Outbox::take(Millis now)
{
	if (flying_ || queue_.empty() || now < next_time())
		return std::nullopt;

	std::string text = std::move(queue_.front());

	queue_.pop_front();
	// Com fila, junta o que couber
	while (queue_.size() > 2 && letters(text) + 3 + letters(queue_.front()) <= longest) {
		text += " | " + queue_.front();
		queue_.pop_front();
	}
	flying_ = mark + text;
	times_.push_back(now);
	if (times_.size() > 100)
		times_.pop_front();
	return flying_;
}

void Outbox::sent(Millis now, const Sent &s)
{
	if (!flying_)
		return;

	std::string text = std::exchange(flying_, std::nullopt).value();

	if (!s.id.empty())
		keep(ids_, s.id);
	if (s.result == Sent::Result::unknown)
		keep(doubtful_, bare(text));
	not_before_ = now + s.wait;
	if ((s.result == Sent::Result::later || s.result == Sent::Result::repeated) &&
	    ++tries_ < most_tries) {
		text.erase(0, std::strlen(mark));
		if (s.result == Sent::Result::repeated)
			text += " ·";
		queue_.push_front(std::move(text));
		return;
	}
	tries_ = 0;
}

Outbox::Mine Outbox::mine(const std::string &id, const std::string &text) const
{
	std::string s = squeeze(text);

	if (s.compare(0, 4, mark, 4) == 0 ||
	    std::find(ids_.begin(), ids_.end(), id) != ids_.end() ||
	    std::find(doubtful_.begin(), doubtful_.end(), bare(text)) != doubtful_.end())
		return Mine::yes;
	return flying_ ? Mine::wait : Mine::no;
}

} // namespace advent::twitch
