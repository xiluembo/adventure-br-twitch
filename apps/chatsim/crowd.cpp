#include <cstdio>

#include "chat.hpp"

namespace chatsim {

using advent::Message;
using advent::Role;

std::optional<Message> Chat::read(const std::string &line)
{
	auto colon = line.find(':');
	std::string who = line.substr(0, colon);
	auto open = who.find('(');

	if (colon == std::string::npos || who.empty() || who.find(' ') != std::string::npos)
		return std::nullopt;
	if (open != std::string::npos) {
		Role role;

		if (who.back() != ')' ||
		    !advent::parse_role(who.substr(open + 1, who.size() - open - 2), role))
			return std::nullopt;
		who.resize(open);
		if (who.empty())
			return std::nullopt;
		roles_[who] = role;
	}
	return from(who, line.substr(colon + 1));
}

Message Chat::from(const std::string &name, const std::string &text)
{
	Message m;
	auto role = roles_.find(name);

	m.id = "m" + std::to_string(++count_);
	m.user = "id-" + name;
	m.login = m.name = name;
	m.text = text;
	if (role != roles_.end())
		m.role = role->second;
	last_[name] = m.id;
	return m;
}

std::string Chat::last_id(const std::string &name) const
{
	auto id = last_.find(name);

	return id == last_.end() ? "" : id->second;
}

void print(const advent::Output &output)
{
	switch (output.kind) {
	case advent::Output::Kind::game:
		std::printf("\n%s\n\n", output.text.c_str());
		break;
	case advent::Output::Kind::notice:
		std::printf("** %s\n", output.text.c_str());
		break;
	case advent::Output::Kind::log:
		std::printf("(registro) %s\n", output.text.c_str());
		break;
	}
}

Crowd::Crowd(int people, std::uint32_t seed) : random_(seed), people_(people) {}

Message Crowd::speak(Chat &chat, const advent::View &view)
{
	static const char *const moves[] = {
		"norte", "sul", "leste", "oeste", "n", "s", "entrar", "sair", "descer", "subir",
		"b", "c", "dentro", "voltar", "nordeste", "sudoeste", "ir para o norte", "casa",
	};
	static const char *const actions[] = {
		"pegar lâmpada", "pega a lanterna", "pegar chaves", "acender lâmpada", "olhar",
		"inventário", "abrir grade", "pegar comida", "pegar garrafa", "soltar o pássaro",
		"pegar gaiola", "balançar vara", "matar anão", "jogar machado", "largar comida",
		"beber água",
	};
	static const char *const talk[] = {
		"kkkkkkk", "que medo", "boa noite chat", "vai dar ruim", "alguém tem um mapa?",
		"eu avisei", "já estivemos aqui?", "F", "!discord", "não era por aí",
	};
	using Phase = advent::View::Phase;
	std::string name = "pessoa" + std::to_string(1 + below(static_cast<std::size_t>(people_)));
	std::string text;
	std::size_t dice = below(100);

	// Quanto mais gente, mais mensagens
	next_ += 500 + static_cast<advent::Millis>(below(12'000 / static_cast<std::size_t>(people_)));
	if (dice < 15)
		text = talk[below(std::size(talk))];
	else if (view.phase == Phase::question || view.phase == Phase::restart_vote)
		text = below(4) ? "sim" : "não";
	else if (dice < 45 && !view.options.empty())
		text = view.options[0].label;
	else if (dice < 80)
		text = moves[below(std::size(moves))];
	else
		text = actions[below(std::size(actions))];
	return chat.from(name, text);
}

} // namespace chatsim
