// O chat jogando: votação, modos, perguntas, moderação e reinício. Não sabe de onde vêm as
// mensagens nem que horas são: quem chama informa os dois, e os testes correm sem esperar.
#pragma once

#include <deque>
#include <filesystem>
#include <functional>
#include <map>
#include <optional>
#include <set>
#include <string>
#include <vector>

#include "advent/host/ballot.hpp"
#include "advent/host/expedition.hpp"
#include "advent/host/memory.hpp"
#include "advent/host/scene.hpp"
#include "advent/host/settings.hpp"

namespace advent {

struct Message {
	std::string id;    // da mensagem, para quando for apagada
	std::string user;  // identificador que não muda
	std::string login; // nome usado em "!bloquear"
	std::string name;  // como aparece
	std::string text;
	Role role = Role::everyone;
	std::optional<int> account_days; // idade da conta, se conhecida
};

struct Output {
	enum class Kind {
		game,   // o texto do jogo
		notice, // da sessão, para o chat
		log     // só para quem opera o programa
	};
	Kind kind;
	std::string text;
	std::vector<adv_event> events; // só os que podem ser públicos
};

// O que se pode mostrar da sessão, sem nada do jogo que o texto não tenha dito
struct View {
	enum class Phase { playing, question, confirming, tie, restart_vote, over, paused };
	struct Line {
		std::string label;
		std::size_t votes;
		std::vector<std::string> voters; // nomes, em ordem de voto
	};
	Phase phase = Phase::playing;
	Mode mode = Mode::democracy;
	int expedition = 0;
	std::vector<Line> options;     // mais votadas antes
	std::optional<Millis> left;    // tempo da votação, da vez ou da espera
	std::string holder;            // quem controla, no rodízio e no sorteio
	std::vector<std::string> queue;
};

// Uma história separada das outras, com as próprias expedições, conquistas e vestígios
struct Campaign {
	int id = 0; // 0 é a principal
	std::string name;
	std::filesystem::path directory;
};

class Session {
public:
	struct Hooks {
		std::function<std::uint32_t()> seed;  // uma nova a cada chamada
		std::function<std::int64_t()> wall;   // segundos desde 1970; pode faltar
		bool sync = true;                     // esperar o disco
	};

	// directory guarda o estado da sessão, as expedições da campanha principal, uma por
	// arquivo, e as outras campanhas em pastas
	Session(Settings settings, std::filesystem::path directory, Hooks hooks);
	Session(const Session &) = delete; // a expedição avisa esta sessão a cada passo
	Session &operator=(const Session &) = delete;

	// Retoma a última expedição, ou começa uma. fresh: começa outra de qualquer jeito.
	// campaign: o nome da campanha, criada se não existir; vazio, a última usada.
	// Lança FileError, JournalError ou RuleError.
	void start(Millis now, bool fresh = false, const std::string &campaign = "");

	void message(Millis now, const Message &message);
	void message_deleted(Millis now, const std::string &id);
	void user_removed(Millis now, const std::string &user); // expulso ou suspenso
	void tick(Millis now);

	// Quando chamar tick() se nada acontecer antes
	std::optional<Millis> deadline() const;

	std::vector<Output> take_output();
	View view() const;

	void close(); // encerramento normal: grava um instantâneo

	const Expedition &expedition() const { return *expedition_; }
	const History &history() const { return history_; } // a cena e o mapa
	const Memory &memory() const { return *memory_; }
	const Campaign &campaign() const { return campaign_; }
	std::vector<Campaign> campaigns() const;
	const Settings &settings() const { return settings_; }
	std::vector<std::string> blocked() const;   // nomes
	std::vector<std::string> forbidden() const; // palavras

private:
	struct Person {
		std::string name, login;
		Role role = Role::everyone;
		std::optional<Millis> active; // último comando, no relógio da sessão
	};
	using Timer = std::optional<Millis>; // no relógio da sessão, que para na pausa

	Settings settings_;
	std::filesystem::path directory_;
	Hooks hooks_;
	Campaign campaign_;
	std::shared_ptr<const Rules> rules_;
	History history_;
	std::optional<Memory> memory_;
	std::optional<Expedition> expedition_;
	std::vector<Output> output_;
	std::uint64_t random_ = 0;

	Millis now_ = 0;
	Millis stopped_ = 0; // tempo total em pausa
	bool paused_ = false;
	bool stopped_by_error_ = false;
	Millis paused_at_ = 0;

	std::map<std::string, Person> people_;
	std::map<std::string, Millis> spoke_;
	std::map<std::string, Millis> answered_; // para não repetir avisos
	std::map<std::string, std::string> noted_; // nomes já no registro
	std::map<std::string, std::string> blocked_;
	std::vector<Forbidden> forbidden_;
	Mode configured_mode_; // para saber se !modo e !tempo mudaram a configuração
	Millis configured_round_;
	Charting configured_charting_;
	std::set<Aid> configured_aids_;
	bool configured_relics_, configured_hints_;

	Ballot ballot_;
	Timer round_end_;
	bool quorum_warned_ = false;
	std::set<std::string> vetoed_, only_;
	std::optional<Ballot::Option> fallback_; // vence se o novo turno não decidir
	std::vector<Ballot::Option> tie_;
	Timer tie_end_;
	Timer confirm_end_;
	bool restart_vote_ = false;
	Timer restart_at_;
	Timer restart_asked_;

	std::deque<std::string> queue_; // no rodízio, o primeiro tem a vez
	std::string announced_;
	std::map<std::string, int> missed_;
	std::string controller_; // no sorteio
	Timer turn_end_, control_end_;
	Timer next_direct_;

	const adv_game &game() const { return expedition_->game(); }
	Millis clock() const { return (paused_ ? paused_at_ : now_) - stopped_; }
	Timer next_timer() const;
	void fire(Millis at);

	void say(Output::Kind kind, std::string text);
	void notice(std::string text) { say(Output::Kind::notice, std::move(text)); }
	bool once(const std::string &what, Millis interval);
	void game_text(const Reply &reply);
	std::string name(const std::string &user) const;
	std::uint64_t draw_number(std::uint64_t below);
	void introduce(const std::string &user);
	void note_draw(const nlohmann::json &among, const std::string &drawn);
	void save_state() const;
	void load_state();
	std::filesystem::path path_of(int number) const;
	Expedition::Options options(int number);

	void order(const Message &m, const std::string &text);
	void run_order(Order order, const Message &m, const std::string &rest);
	void play_text(const Message &m, const std::string &text);
	bool may_speak(const Message &m, int length = 0); // letras; 0: o limite comum
	bool is_forbidden(const Intent &intent) const;

	void reset_round();
	void reset_all();
	Millis round_length() const;
	void vote(const Message &m, const Intent &intent);
	void withdraw();
	void resolve_round();
	void resolve_tie(std::vector<Ballot::Option> tied);
	void finish(const Ballot::Option &winner, const std::string &origin);
	bool execute(const Intent &intent, const std::string &origin,
		     const std::vector<std::string> &who, const std::string &credit);
	void stop(const FileError &error);
	void settle(bool advance);
	void ended();
	void answer_confirm(bool yes, const std::string &user);

	void open(bool fresh); // a última expedição da campanha, ou outra
	void begin_expedition(int number);
	void ask_restart();
	void resolve_restart();
	void restart();
	void undo(std::size_t count, const std::string &user);

	void set_mode(Mode mode);
	void start_turn();
	void pass_turn();
	void draw_controller(std::string leaving);
	void drop_person(std::string user);
	void block(const Message &m, const std::string &rest);
	void veto(const std::string &rest);
	void choose(const Message &m, const std::string &rest);
	std::string standings() const;

	// O mapa: em charting.cpp
	std::deque<std::pair<std::string, nlohmann::json>> written_; // mensagem, e como desfazer
	void write_map(Order order, const Message &m, std::string rest);
	void remember_place(const Message &m, std::string rest);
	int place_in(std::string &rest) const;
	bool draw(const Message &m, nlohmann::json change);
	std::string presentable(const Message &m, const std::string &text, int limit);
	void remember_message(const Message &m, nlohmann::json undo);
	void unwrite(const std::string &message);
	void erase_writings(const std::string &user);
	void note_safely(const std::string &type, const nlohmann::json &data);
	void settle_charting();

	// A memória da comunidade: em remembering.cpp
	std::map<std::string, std::pair<int, int>> carved_; // mensagem → vestígio
	std::map<std::string, Millis> forget_asked_;
	std::vector<std::string> forgetting_; // pedidos que ainda não terminaram

	std::vector<int> numbers_in(const std::filesystem::path &directory) const;
	void load_memory(int before); // as expedições anteriores a esta
	void remember_order(Order order, const Message &m, const std::string &rest);
	void do_remember_order(Order order, const Message &m, const std::string &rest);
	void celebrate(bool old = false); // grava e anuncia o que se ganhou
	void show_recap(int number);
	void carve(const Message &m, const std::string &rest);
	void judge(bool approve, const std::string &rest);
	void bury(int expedition, int n);
	void mark_end(); // a inscrição do programa, quando a expedição acabou mal
	void find_relic();
	void ask_last_words();
	void choose_campaign(const Message &m, const std::string &rest);
	int find_campaign(const std::string &name) const; // -1 se não existe
	int create_campaign(const std::string &name);
	void enter_campaign(int id);
	void ask_forget(const Message &m, const std::string &rest);
	void forget();
	void forget_old_names();

	std::set<std::string> offered_; // dicas já oferecidas, com a expedição
	void offer_hint();
	void give_hint(const Message &m);
};

} // namespace advent
