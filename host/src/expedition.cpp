#include "advent/host/expedition.hpp"

#include <algorithm>
#include <cstdio>
#include <utility>

#include "advent/text_pt_BR.h"

namespace advent {

using nlohmann::json;

namespace {

constexpr int journal_version = 1;

struct Hearing {
	const adv_heard *heard;
	Reply reply;
};

void hear_text(void *ctx, const char *s, std::size_t len)
{
	static_cast<Hearing *>(ctx)->reply.text.append(s, len);
}

void hear_speech(void *ctx, const adv_speech *speech)
{
	static const adv_language language = { "pt_BR", &adv_text_pt_BR, &adv_lexicon_pt_BR };
	auto *h = static_cast<Hearing *>(ctx);

	if (speech->kind == ADV_SAY_PHRASE && speech->id == ADV_PHRASE_WHAT)
		h->reply.needs_object = true;
	if (speech->kind == ADV_SAY_PHRASE && speech->id == ADV_PHRASE_DO_WHAT)
		h->reply.needs_action = true;
	adv_language_render(&language, h->heard, speech, hear_text, h);
}

void hear_event(void *ctx, const adv_event *event)
{
	static_cast<Hearing *>(ctx)->reply.events.push_back(*event);
}

adv_out listen(Hearing &h) { return { hear_speech, hear_event, &h }; }

Reply start(adv_game &game, std::uint32_t fixes, std::uint32_t seed)
{
	Hearing h{ nullptr, {} };
	adv_out out = listen(h);

	adv_init(&game);
	adv_setup(&game, fixes, seed);
	adv_start(&game, &out, 0);
	return std::move(h.reply);
}

Reply play(adv_game &game, const std::string &line, const std::string &said)
{
	adv_heard heard;
	Hearing h{ nullptr, {} };
	adv_out out = listen(h);

	adv_hear(&adv_lexicon_pt_BR, static_cast<adv_pending>(game.pending), said.c_str(),
		 &heard);
	if (line == heard.line)
		h.heard = &heard;
	adv_submit(&game, &out, line.c_str());
	return std::move(h.reply);
}

std::string to_hex(const unsigned char *data, std::size_t size)
{
	std::string s;

	for (; size--; ++data) {
		s += "0123456789abcdef"[*data >> 4];
		s += "0123456789abcdef"[*data & 15];
	}
	return s;
}

bool from_hex(const std::string &s, unsigned char *data, std::size_t size)
{
	auto digit = [](char c) {
		return c >= '0' && c <= '9' ? c - '0' : c >= 'a' && c <= 'f' ? c - 'a' + 10 : -1;
	};

	if (s.size() != 2 * size)
		return false;
	for (std::size_t i = 0; i < size; ++i) {
		int high = digit(s[2 * i]), low = digit(s[2 * i + 1]);

		if (high < 0 || low < 0)
			return false;
		data[i] = static_cast<unsigned char>(high << 4 | low);
	}
	return true;
}

} // namespace

std::string hash_text(const adv_game &game)
{
	std::uint64_t h = adv_state_hash(&game);
	std::string s(16, '0');

	for (int i = 15; i >= 0; --i, h >>= 4)
		s[static_cast<std::size_t>(i)] = "0123456789abcdef"[h & 15];
	return s;
}

void Expedition::write(json &line)
{
	if (options_.wall)
		line["hora"] = options_.wall();
	// "replace": um nome com UTF-8 inválido não pode impedir a gravação
	file_.append(line.dump(-1, ' ', false, json::error_handler_t::replace) + "\n",
		     options_.sync);
}

void Expedition::remember()
{
	past_.push_back(now_);
	if (past_.size() > undo_limit)
		past_.pop_front();
}

void Expedition::tell(Step::Kind kind, const std::string &label, std::size_t back,
		      const json *line)
{
	if (options_.watch)
		options_.watch({ kind, label, now_.reply, now_.game, back, line });
}

// O registro só guarda o que foi dito: o nome da ação sai dali, ao jogar e ao retomar
std::string Expedition::label_of(const std::string &line, const std::string &said) const
{
	if (!options_.watch || line.empty())
		return "";

	auto intent = understand(said, static_cast<adv_pending>(now_.game.pending),
				 now_.game.fixes);

	return intent ? intent->label : said;
}

Expedition Expedition::begin(const std::filesystem::path &path, const Options &options)
{
	Expedition e;

	e.options_ = options;
	e.number_ = options.number;
	e.now_.reply = start(e.now_.game, options.fixes, options.seed);
	e.file_ = AppendFile::open(path, true);

	json line = { { "t", "inicio" },
		      { "versao", journal_version },
		      { "expedicao", options.number },
		      { "correcoes", e.now_.game.fixes },
		      { "semente", options.seed },
		      { "hash", hash_text(e.now_.game) } };

	e.write(line);
	e.tell(Step::Kind::began, "", 0, &line);
	return e;
}

Reply Expedition::submit(const std::string &line, const std::string &said, const json &extra)
{
	Moment next = now_;
	std::string label = label_of(line, said);
	json record = { { "t", "entrada" } };

	next.reply = play(next.game, line, said);
	++next.entries;
	record["n"] = next.entries;
	record["linha"] = line;
	record["dito"] = said;
	record["hash"] = hash_text(next.game);
	record.update(extra);
	write(record);

	remember();
	now_ = std::move(next);
	tell(Step::Kind::played, label, 0, &record);
	if (++since_checkpoint_ >= options_.checkpoint_every) {
		try {
			checkpoint();
		} catch (const FileError &) {
			// A entrada já está gravada; o instantâneo tenta de novo na próxima.
		}
	}
	return now_.reply;
}

std::size_t Expedition::undo(std::size_t count, const json &extra)
{
	json record = { { "t", "desfazer" } };

	count = std::min(count, past_.size());
	if (!count)
		return 0;

	const Moment &back = past_[past_.size() - count];

	record["voltas"] = count;
	record["hash"] = hash_text(back.game);
	record.update(extra);
	write(record);
	now_ = back;
	past_.resize(past_.size() - count);
	tell(Step::Kind::undone, "", count, &record);
	return count;
}

void Expedition::note(const std::string &type, const json &data)
{
	json record = { { "t", type } };

	record.update(data);
	write(record);
	tell(Step::Kind::noted, "", 0, &record);
}

void Expedition::checkpoint()
{
	unsigned char data[ADV_SNAPSHOT_SIZE];

	adv_snapshot(&now_.game, data);

	json line = { { "t", "instantaneo" },
		      { "n", now_.entries },
		      { "dados", to_hex(data, sizeof(data)) },
		      { "texto", now_.reply.text } };

	write(line);
	since_checkpoint_ = 0;
}

// Repete uma linha do registro. false: o resultado não foi o gravado.
bool Expedition::replay(const json &line)
{
	const std::string type = line.at("t");

	if (type == "entrada") {
		const std::string typed = line.at("linha"), said = line.at("dito");
		const std::string label = label_of(typed, said);

		remember();
		now_.reply = play(now_.game, typed, said);
		now_.entries = line.at("n");
		tell(Step::Kind::played, label, 0, &line);
		return line.at("hash") == hash_text(now_.game);
	}
	if (type == "desfazer") {
		std::size_t count = line.at("voltas");

		if (!count || count > past_.size())
			return false;
		now_ = past_[past_.size() - count];
		past_.resize(past_.size() - count);
		tell(Step::Kind::undone, "", count, &line);
		return line.at("hash") == hash_text(now_.game);
	}
	if (type != "instantaneo")
		tell(Step::Kind::noted, "", 0, &line);
	return true;
}

std::optional<Expedition> Expedition::recover(const std::filesystem::path &path,
					      const Options &options, Recovery &info)
{
	Expedition e;

	e.options_ = options;
	e.file_ = AppendFile::open(path, false);

	const std::string data = e.file_.read_all();
	const std::size_t whole = e.load(data, path, info);

	if (!whole)
		return std::nullopt;
	if (info.torn)
		e.file_.truncate(whole);
	return e;
}

std::optional<Expedition> Expedition::look(const std::filesystem::path &path,
					   const Options &options, Recovery &info)
{
	Expedition e;

	e.options_ = options;
	return e.load(read_file(path), path, info) ? std::optional(std::move(e)) : std::nullopt;
}

std::size_t Expedition::load(const std::string &data, const std::filesystem::path &path,
			     Recovery &info)
{
	std::vector<json> lines;
	auto where = [&](std::size_t i) {
		return to_utf8(path) + ":" + std::to_string(i + 1) + ": ";
	};

	info = {};

	std::size_t whole = data.rfind('\n') + 1; // npos + 1 é 0

	for (std::size_t from = 0, to; from < whole; from = to + 1) {
		to = data.find('\n', from);
		lines.push_back(json::parse(data.begin() + static_cast<std::ptrdiff_t>(from),
					    data.begin() + static_cast<std::ptrdiff_t>(to),
					    nullptr, false));
		if (!lines.back().is_object() || !lines.back().contains("t") ||
		    !lines.back()["t"].is_string())
			throw JournalError(where(lines.size() - 1) + "linha estragada");
	}
	if (lines.empty())
		return 0;

	std::size_t i = 0;

	try {
		const json &first = lines[0];
		bool same;

		if (first["t"] != "inicio")
			throw JournalError(where(0) + "não é o registro de uma expedição");
		if (first.at("versao").get<int>() > journal_version)
			throw JournalError(where(0) + "gravado por uma versão mais nova do jogo");
		number_ = first.at("expedicao");
		now_.reply = start(now_.game, first.at("correcoes"), first.at("semente"));
		same = first.at("hash") == hash_text(now_.game);
		tell(Step::Kind::began, "", 0, &first);

		for (i = 1; same && i < lines.size(); ++i)
			same = replay(lines[i]);
		while (!same) {
			// As regras mudaram desde a gravação. O próximo instantâneo resolve.
			unsigned char snapshot[ADV_SNAPSHOT_SIZE];
			std::size_t at = i ? i - 1 : 0;

			if (!info.diverged)
				info.diverged = static_cast<int>(at) + 1;
			for (i = at + 1; i < lines.size() && lines[i]["t"] != "instantaneo";)
				++i;
			if (i == lines.size())
				throw JournalError(where(at) +
						   "esta versão do jogo não repete a partida gravada");
			if (!from_hex(lines[i].at("dados").get<std::string>(), snapshot,
				      sizeof(snapshot)) ||
			    adv_restore(&now_.game, snapshot, sizeof(snapshot)) != ADV_RESTORE_OK)
				throw JournalError(where(i) + "instantâneo inválido");
			now_.reply = {};
			now_.reply.text = lines[i].at("texto");
			now_.entries = lines[i].at("n");
			past_.clear();
			tell(Step::Kind::restored);
			same = true;
			for (++i; same && i < lines.size(); ++i)
				same = replay(lines[i]);
		}
	} catch (const json::exception &) {
		throw JournalError(where(std::min(i, lines.size() - 1)) + "linha estragada");
	}

	info.torn = whole < data.size();
	return whole;
}

std::filesystem::path expedition_file(const std::filesystem::path &directory, int number)
{
	char file[32];

	std::snprintf(file, sizeof(file), "expedicao-%04d.jsonl", number);
	return directory / file;
}

} // namespace advent
