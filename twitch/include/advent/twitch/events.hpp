// As mensagens do EventSub da Twitch, e o que delas vira uma mensagem de chat
#pragma once

#include <optional>
#include <string>

#include <nlohmann/json.hpp>

#include "advent/host/session.hpp"

namespace advent::twitch {

struct Envelope {
	std::string id;   // da entrega: a Twitch pode repetir
	std::string type; // session_welcome, notification...
	std::string subscription; // channel.chat.message...
	nlohmann::json payload;
};

// nullopt se não estiver no formato esperado
std::optional<Envelope> read_envelope(const std::string &text);

// Um texto do payload, por exemplo at(p, "/session/id"); vazio se não houver
std::string text_at(const nlohmann::json &json, const char *pointer);

// O evento channel.chat.message. self é a conta que fala pelo jogo: responder a ela não
// atrapalha o comando. nullopt: mensagem de outro canal, no chat compartilhado.
std::optional<Message> read_message(const nlohmann::json &event, const std::string &self);

} // namespace advent::twitch
