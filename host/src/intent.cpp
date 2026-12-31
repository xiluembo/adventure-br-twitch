#include "advent/host/intent.hpp"

#include <vector>

#include "advent/text_pt_BR.h"
#include "advent/world.h"

namespace advent {
namespace {

// Dois comandos com a mesma chave têm o mesmo efeito. Quase tudo o que o motor usa são
// os códigos; só "dizer" e as palavras do gigante dependem da palavra em si.
std::string key_of(const adv_command &c)
{
	if (c.kind == ADV_PARSE_NOTICE)
		return "aviso " + std::to_string(c.message);
	if (c.kind == ADV_PARSE_WORDS)
		return "palavras";
	if (c.verb == SAY)
		return std::string("dizer ") + c.word1 + " " + c.word2;
	if (c.verb == FOO)
		return std::string("gigante ") + c.word1 + " " + c.word2;
	return std::to_string(c.verb) + "/" + std::to_string(c.object) + "/" +
	       std::to_string(c.motion);
}

std::string main_form(const std::string &english)
{
	const adv_form *f = adv_lexicon_main(&adv_lexicon_pt_BR, english.c_str());

	return f ? f->show : english;
}

std::string label_of(const adv_heard &heard)
{
	std::string label;

	for (const auto &w : heard.word)
		if (w.english[0])
			label += (label.empty() ? "" : " ") + main_form(w.english);
	return label;
}

bool same_line(const std::string &text, const std::string &line)
{
	adv_heard heard;

	adv_hear(&adv_lexicon_pt_BR, ADV_WAIT_COMMAND, text.c_str(), &heard);
	return heard.whole && line == heard.line;
}

// As palavras que o jogador usou, sem o resto da mensagem
std::string said_in(const adv_heard &heard)
{
	std::string said;

	for (const auto &w : heard.word) {
		if (!w.english[0])
			continue;
		if (!w.show[0])
			return label_of(heard);
		said += (said.empty() ? "" : " ") + std::string(w.show);
	}
	return said;
}

} // namespace

std::string fold(const std::string &text)
{
	std::vector<char> out(text.size() + 8); // adv_fold() quer folga

	adv_fold(out.data(), out.size(), text.c_str());
	return out.data();
}

std::optional<Intent> understand(const std::string &text, adv_pending pending,
				 std::uint32_t fixes)
{
	adv_heard heard;
	Intent intent;

	adv_hear(&adv_lexicon_pt_BR, pending, text.c_str(), &heard);
	if (!heard.whole)
		return std::nullopt;
	intent.line = heard.line;
	if (pending == ADV_WAIT_YESNO) {
		intent.said = intent.label = intent.key = intent.line == "y" ? "sim" : "não";
		return intent;
	}
	adv_parse(heard.line, fixes, &intent.command);
	switch (intent.command.kind) {
	case ADV_PARSE_COMMAND:
	case ADV_PARSE_NOTICE:
	case ADV_PARSE_WORDS:
		break;
	default: // o motor só responderia que não entendeu, e uma delas gasta um sorteio
		return std::nullopt;
	}
	intent.key = key_of(intent.command);
	intent.label = label_of(heard);
	intent.said = said_in(heard);
	if (!same_line(intent.said, intent.line))
		intent.said = intent.label;
	if (!same_line(intent.label, intent.line))
		return std::nullopt; // "dizer dar comida": só sobraria "dar"
	return intent;
}

std::optional<Forbidden> Forbidden::word(const std::string &text, std::uint32_t fixes)
{
	auto intent = understand(text, ADV_WAIT_COMMAND, fixes);
	Forbidden f;

	if (!intent || intent->command.word2[0])
		return std::nullopt;
	f.label_ = intent->label;
	f.key_ = intent->key;
	return f;
}

bool Forbidden::matches(const Intent &intent, std::uint32_t fixes) const
{
	if (intent.key == key_)
		return true;
	for (const char *word : { intent.command.word1, intent.command.word2 }) {
		adv_command alone;

		if (!*word)
			continue;
		adv_parse(word, fixes, &alone);
		if (key_of(alone) == key_)
			return true;
	}
	return false;
}

} // namespace advent
