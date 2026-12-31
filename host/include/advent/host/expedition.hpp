// Uma partida e o seu registro em disco. O registro é a fonte da verdade: nada é mostrado
// antes de estar gravado, e repeti-lo devolve a mesma partida.
#pragma once

#include <cstdint>
#include <deque>
#include <filesystem>
#include <functional>
#include <optional>
#include <string>
#include <vector>

#include <nlohmann/json.hpp>

#include "advent/event.h"
#include "advent/game.h"
#include "advent/host/file.hpp"
#include "advent/host/intent.hpp"

namespace advent {

struct JournalError : std::runtime_error {
	using std::runtime_error::runtime_error;
};

// O que o jogo respondeu
struct Reply {
	std::string text;
	std::vector<adv_event> events; // todos, inclusive os internos
	bool needs_object = false;     // "Pegar o quê?"
	bool needs_action = false;     // "O que você quer fazer com a lâmpada?"
};

// O que mudou na partida, para quem a acompanha: o HUD e, depois, o diário. Retomar uma
// expedição conta todos os passos dela de novo, na mesma ordem.
struct Step {
	enum class Kind {
		began,    // reply é o começo do jogo
		played,
		undone,   // reply é a resposta de antes das ações desfeitas
		restored, // continuou de um instantâneo: não se sabe o que veio antes
		noted     // uma linha que não é da partida: o mapa, um nome, um sorteio
	};
	Kind kind;
	std::string label;    // a ação, nas formas principais; "" se foi automática
	const Reply &reply;
	const adv_game &game; // tem o que o público não pode saber
	std::size_t back = 0; // ações desfeitas
	const nlohmann::json *line = nullptr; // a do registro; falta só em restored
};

class Expedition {
public:
	// Quantas entradas dá para desfazer. Mudar o número invalida registros antigos.
	static constexpr std::size_t undo_limit = 50;

	struct Options {
		std::uint32_t fixes = ADV_RULES_FIXED;
		std::uint32_t seed = 0;
		int number = 1;
		int checkpoint_every = 25; // entradas entre dois instantâneos
		bool sync = true;          // esperar o disco a cada entrada
		std::function<std::int64_t()> wall; // segundos desde 1970
		std::function<void(const Step &)> watch;
	};

	struct Recovery {
		bool torn = false;    // a última linha estava pela metade
		int  diverged = 0;    // linha a partir da qual valeu um instantâneo, ou 0
	};

	static Expedition begin(const std::filesystem::path &path, const Options &options);

	// nullopt: o arquivo não chegou a ter começo. sync e checkpoint_every vêm de options;
	// o resto, do registro. Erros são FileError ou JournalError.
	static std::optional<Expedition> recover(const std::filesystem::path &path,
						 const Options &options, Recovery &info);

	// Só para ver: conta os passos a options.watch, sem mexer no arquivo nem prendê-lo. O
	// que volta não pode receber ações.
	static std::optional<Expedition> look(const std::filesystem::path &path,
					      const Options &options, Recovery &info);

	// Entrega uma linha ao jogo. extra vai junto no registro. Se não conseguir gravar,
	// lança FileError e a partida fica como estava.
	Reply submit(const std::string &line, const std::string &said,
		     const nlohmann::json &extra);

	// Volta count entradas, ou o que der. Devolve quantas voltou.
	std::size_t undo(std::size_t count, const nlohmann::json &extra);

	// Anota algo que não muda a partida
	void note(const std::string &type, const nlohmann::json &data);

	void checkpoint();

	const adv_game &game() const { return now_.game; }
	const Reply &last() const { return now_.reply; } // a última resposta mostrada
	int entries() const { return now_.entries; }
	int number() const { return number_; }
	std::size_t undoable() const { return past_.size(); }

private:
	struct Moment {
		adv_game game{};
		Reply reply;
		int entries = 0;
	};

	AppendFile file_;
	Options options_;
	int number_ = 1;
	int since_checkpoint_ = 0;
	Moment now_;
	std::deque<Moment> past_;

	void write(nlohmann::json &line); // e põe a hora nela
	// O registro inteiro, em memória. Devolve quantos bytes dele valem, ou 0.
	std::size_t load(const std::string &data, const std::filesystem::path &path, Recovery &info);
	void remember();
	void tell(Step::Kind kind, const std::string &label = "", std::size_t back = 0,
		  const nlohmann::json *line = nullptr);
	std::string label_of(const std::string &line, const std::string &said) const;
	bool replay(const nlohmann::json &line);
};

std::string hash_text(const adv_game &game);

// Onde fica o registro da expedição de número number
std::filesystem::path expedition_file(const std::filesystem::path &directory, int number);

} // namespace advent
