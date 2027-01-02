// SPDX-License-Identifier: MIT
// Os eventos sem código rodando: o estado do jogo, os eventos de um projeto, e quem os faz passo a passo. Não conhece janela, som nem cena: o que há em
// volta é um `StoryWorld`. O jogador faz um de verdade, e os testes, um que só anota. O guia é docs/eventos.md.
#pragma once
#include <array>
#include <memory>
#include <set>

#include "atelie/data.h"
#include "atelie/event.h"
#include "atelie/language.h"
#include "atelie/match.h"

namespace atelie {

// As regras de herói do jogo, no script que `regras` diz. Sem script, vale o que está na ficha: vida e folego.
class HeroRules {
public:
    HeroRules() = default;
    HeroRules(const std::string& file, std::vector<ScriptFunction> functions, ScriptFiles files, std::string& why);
    Data make(const Cards&, const std::string& type, const std::string& name, int level, std::string& why);
    std::pair<long long, long long> full(const Cards&, const std::string& type, const Data& hero, std::string& why);  // a vida e o fôlego cheios dele

private:
    std::shared_ptr<Data> handed = std::make_shared<Data>();  // o que passa de um lado para o outro
    std::unique_ptr<Script> script;
};

// Chaves, variáveis, grupo, bolsa e dinheiro: tudo o que os eventos sabem do jogo. Mude por aqui, também com o jogo rodando.
class GameState {
public:
    static constexpr const char* Field = "jogo.eventos";    // onde fica na partida guardada
    static constexpr long long MostMoney = 1'000'000'000;
    std::set<std::string, std::less<>> switches;            // as ligadas. As `eu.NOME` vão com a cena e a peça na frente
    std::map<std::string, double, std::less<>> variables;   // as que não são zero
    std::vector<Data> heroes;                               // card, level, xp, hp, energy e o que mais o jogo puser neles
    std::map<std::string, long long, std::less<>> bag, kept;  // o do primeiro tipo de item; e o dos outros
    long long money = 0;
    size_t changes = 1;                                     // só cresce: quem muda por fora soma um

    bool on(std::string_view name) const { return switches.contains(name); }
    double number(std::string_view name) const { const auto i = variables.find(name); return i == variables.end() ? 0 : i->second; }
    void turn(const std::string& name, bool on);
    void set(const std::string& name, double value);
    Data* hero(std::string_view card);                      // nulo se não está no grupo
    Data group() const;                                     // {heroes, bag, money}: a tabela do contrato
    std::string set_group(const Data&);                     // por que não serve, ou nada
    std::string write(std::string& why) const;
    std::string read(const std::string& text);              // por que não deu, ou nada; se não deu, fica como estava
};
// O que um evento aponta, ou usa.
struct EventUse {
    std::string kind, name;                                 // chave, variavel, item, heroi, batalha, evento, cena, mapa, peca, tela, som, imagem ou texto
    std::string file, page, what;                           // `what`: a linha como ela está
    int line = 0;
    std::string command, scene = {};                        // `scene`: da peça, a cena em que ela tem de estar; vazia, a do evento
    std::string where() const;                              // arquivo: linha 12, pagina
};

// Os eventos de um projeto, com o que eles podem apontar.
class Tales {
public:
    Tales() = default;                                      // muda de dono, e não se copia: o que está pronto para rodar aponta para as linhas daqui
    Tales(Tales&&) = default;
    Tales& operator=(Tales&&) = default;
    std::string folder;
    StateFile state;
    Cards cards;
    Languages languages;
    struct Code { std::string event, page; const EventLines* lines; std::vector<int> jumps; std::vector<EventCommand::Order> orders; std::vector<bool> own; };  // `own`: a linha usa valores da peça
    static Code code(const std::string& event, const std::string& page, const EventLines&);
    std::map<std::string, EventFile, std::less<>> events;   // "bau", "vila/bau"
    bool any = false;                                       // o projeto tem a pasta eventos/
    std::map<std::string, std::string, std::less<>> at_hand;  // só no editor: o texto de uma cena, de um teste ou de um script que ainda não foi gravado, no lugar do que está no disco
    std::function<bool(const std::string& file)> may;       // se `uses` e `check` podem abrir um arquivo; sem ela, todos

    // Lê eventos/ inteira. O que tem defeito fica de fora, e vai para `flaws` com o arquivo e a linha. `may`: se ele pode ser aberto.
    static Tales load(const std::string& folder, Flaws& flaws, const std::function<bool(const std::string& file)>& may = {});
    static std::string file_of(const std::string& event) { return "eventos/" + event + std::string(EventFile::Ending); }
    const Code& code(const std::string& event, size_t page) const { return codes.find(event)->second[page]; }
    std::string item_type(std::string_view item) const;     // de que tipo de ficha ele é; vazio se não há
    std::string hero_type() const { return state.text("herois", "heroi"); }
    std::vector<std::string> item_types() const { auto t = state.texts("itens"); return t.empty() ? std::vector<std::string>{"item"} : t; }
    long long price(std::string_view item) const;           // o da ficha; −1 se ela não diz
    std::string card_name(std::string_view id) const;       // o campo nome do item, ou do herói; sem ele, o próprio
    bool needs_piece(const std::string& event) const;       // ele, ou um que ele chama, fala da peça dele: chave própria, valor ou `mover "eu"`
    void compile();                                         // depois de mudar `events`

    std::vector<EventUse> uses(const std::map<std::string, Scene>& scenes, Flaws& wrong) const;  // o mesmo, com as cenas já lidas. `wrong`: o valor que falta numa peça, ou que não serve
    std::vector<EventUse> uses() const;                     // de todos os eventos, das cenas, dos scripts e dos textos em cada idioma
    Flaws check() const;                                    // o que não existe, com o arquivo e a linha: lê as cenas, as telas e a pasta. Só para quem faz o jogo

private:
    std::map<std::string, std::vector<Code>, std::less<>> codes;
};

Arguments own_values(const Piece&);                         // os que ela dá ao evento dela: `valor.item` vem como item

// O que o evento pede a quem está em volta. Os que esperam uma resposta chamam `Story::answer` quando ela vem.
struct StoryAsk {
    enum Kind { Say, Choose, Number, Shop, Battle } kind = Say;
    std::string who, face, text;                            // já com os nomes e os números dentro
    std::vector<std::string> options;                       // as respostas, ou os itens da loja
    double least = 0, most = 99;
    bool followed = false;                                  // a fala: a escolha vem logo depois, e ela fica na tela sem esperar a pessoa
    bool sells = false;
    uint64_t seed = 0;                                      // da batalha; `text` é o grupo
};
struct StoryRoute { std::string piece; std::vector<std::string> steps; double speed = 2; bool repeats = false, through = false, waited = false; };
// O que uma linha da conversa leva à caixa: a fala, com quem e rosto de [evento] se ela não os diz, a escolha, com as respostas em
// `parts`, ou a pergunta do número. `l` já tem os valores da peça no lugar. O jogo e a prévia do editor passam os dois por aqui.
// `words` põe no idioma e enche as chaves; `hurt` recebe o que falta.
using StoryNote = std::function<void(const std::string&)>;
using StoryWords = std::function<std::string(const std::string&)>;
StoryAsk story_talk(const Tales&, const std::string& event, const EventLine& l, const std::vector<EventLine>& parts,
                    const Arguments& own, const StoryWords& words, const StoryNote& hurt);

struct StoryTrip {                                          // aonde `ir` leva; o que falta fica como está
    std::string scene, map;
    std::optional<std::array<int, 2>> cell;                 // na grade do mapa
    std::optional<Value> place;                             // ou uma peça, ou [x, y] em pontos
    std::string side;
};
class StoryWorld {
public:
    virtual ~StoryWorld() = default;
    virtual void ask(const StoryAsk&) = 0;
    virtual void walk(const StoryRoute&) = 0;
    virtual bool walking(const std::string& piece) = 0;
    virtual std::string go(const StoryTrip&) = 0;           // por que não deu, ou nada
    virtual bool going() { return false; }                  // ainda não chegou
    virtual std::string call(const std::string& function, const Arguments&) = 0;  // tocar, musica, abrir_tela, e os efeitos, como o script os chama
    virtual bool covered(const std::string& /*tela*/) { return false; }  // a tela que o evento abriu ainda está aberta
    virtual void tell(const std::string& function, const std::vector<Value>&) = 0;
    virtual std::string save(int slot) = 0;
    virtual std::string load(int slot, bool& found) = 0;    // traz o estado e vai para a cena
    virtual bool kept() { return false; }                   // há partida no espaço automático
    virtual void trouble(const std::string&) = 0;
    virtual Arguments own(const std::string& /*peça*/) { return {}; }  // os valores que ela dá ao evento, sem o "valor."
};

class Story {
public:
    static constexpr int MostInStep = 1000, MostInAll = 20000;  // comandos por passo, de um evento e de todos: o resto fica para o seguinte
    static constexpr size_t MostDeep = 50;                  // evento que chama evento
    static constexpr const char* Me = "eu", * Player = "quem_joga";
    Story(const Tales& t, Match& m, StoryWorld& w) : tales(t), match(m), world(w) {}

    GameState state;
    HeroRules heroes;
    const Languages* languages = nullptr;                   // os de agora; sem isto, os de `tales`
    const Tales& book() const { return tales; }
    void restart();                                         // o estado do começo

    // ---- a cena ----
    struct Place { std::string piece, event; };             // a peça "" é a cena, ou o jogo inteiro
    void arrive(const std::string& scene, const std::vector<Place>&);  // as peças com evento. Para os paralelos da cena de antes, menos o que pediu a viagem; o que prende o jogo continua
    void place(const std::vector<Place>&);                  // mudaram, na mesma cena
    std::function<void(const std::string& piece, const EventPage* before, const EventPage* now)> turned;  // a página de uma peça mudou
    std::string piece_of(std::string_view event) const;     // a primeira da cena que tem este evento, ou nada: por ela começa o que um script ou a tela de provas pede
    bool lacks_piece(const std::string& event) const { return piece_of(event).empty() && tales.needs_piece(event); }  // ele fala da peça dele, e ela não está na cena: não comece
    const EventPage* page(std::string_view piece) const;    // a que vale agora; nula se nenhuma serve
    void look();                                            // vê de novo que página vale, se o estado mudou. `step` já chama

    // ---- rodar ----
    bool start(const std::string& piece);                   // começa a página de agora dela, prendendo o jogo; falso se outro já prende, ou se ela não faz nada
    bool call(const std::string& event, const std::string& piece = {}, std::optional<Arguments> own = {});  // um evento comum, prendendo o jogo. `own`: os valores dele, no lugar dos da peça
    bool call(const Tales::Code&, const std::string& piece);  // estes comandos, que vivem até ele acabar
    bool automatic = true;                                  // começa sozinho os gatilhos sozinho e paralelo; falso nos testes
    bool busy() const { return main.has_value(); }          // há um que prende
    size_t holder() const { return main ? main->number : 0; }  // qual; zero, nenhum. O número não se repete
    void step(double seconds);
    void answer(const Value& v);                            // a opção, o número, ou "vitoria", "derrota" e "fuga"
    bool waits() const { return asking.has_value(); }       // alguém espera resposta
    void stop();                                            // acaba com todos, também chamado do meio de um

    // ---- contas, para a loja e para o script ----
    long long count(std::string_view item) const;
    long long give(const std::string& item, long long many); // quantos entraram; negativo tira
    bool buy(const std::string& item, long long many = 1, std::optional<long long> price = {});
    bool sell(const std::string& item, long long many = 1, std::optional<long long> price = {});
    long long sale_price(const std::string& item) const { return std::max(0LL, tales.price(item)) / 2; }
    static constexpr int MostWords = 8, MostPlaces = 200;   // valor de peça dentro de valor de peça, num texto: até que fundo, e quantos ao todo. O que passa fica como está escrito
    std::string words(const std::string& written, const Arguments& own = {}) const;  // a chave do idioma, e o que vai entre chaves; `own`: os valores da peça
    std::string home(const std::string& piece) const { return scene + "#" + piece; }  // de quem são as chaves `eu.NOME`
    static std::vector<std::string> switches(const Value& chave, const std::string& home);  // as do campo `chave`, com o nome inteiro das `eu.NOME`
    bool serves(const Arguments& conditions, const std::string& home, std::string* why = nullptr) const;  // `why`: por que não, em palavras
    std::string at() const;                                 // onde está o que roda agora: arquivo, linha

private:
    std::string words(const std::string& written, const Arguments& own, int deep, int& left) const;
    struct Frame { const Tales::Code* code; size_t at = 0; std::map<size_t, long long> left = {}; };
    struct Run {
        std::string piece, home;
        std::vector<Frame> stack;
        double wait = 0;
        enum { Free, Time, Answer, Walk, Scene, Covered } on = Free;
        std::string what;                                   // a peça que anda, ou a tela
        size_t number = 0;
        Arguments own = {};                                 // os valores da peça, de quando ele começou: ela pode ficar na cena de antes
        bool old = false, dead = false;                     // do paralelo: a página dele já não vale; a peça dele sumiu, ou ele acabou
        bool away = false;                                  // do paralelo: pediu a viagem, e corre fora da cena da peça dele
    };
    struct Seat { std::string piece, event, home; int page = -2; };
    void go(Run&, double seconds, int& all);
    void bury() { std::erase_if(side, [](const auto& r) { return r.second.dead; }); }
    bool one(Run&);                                         // um comando; falso se é hora de esperar
    bool ready(Run&, double seconds);
    bool ask(Run&, StoryAsk);
    Run fresh(const Seat&);
    double amount(const Value*, double otherwise) const;
    const Value* find(const EventLine& l, const char* f) const { const auto i = l.with.find(f); return i == l.with.end() ? nullptr : &i->second; }
    void hurt(const std::string& wrong);                    // avisa, com o lugar
    int choose(const std::string& event, const std::string& home) const;

    const Tales& tales;
    Match& match;
    StoryWorld& world;
    std::string scene;
    std::vector<Seat> seats;
    std::optional<size_t> seen;
    std::optional<Run> main;
    std::map<std::string, Run, std::less<>> side;           // os paralelos, pela peça e pelo evento
    std::optional<size_t> asking;                           // o número de quem espera resposta
    std::optional<Value> answered;
    size_t numbers = 0, turn = 0;
    const Run* now = nullptr;
};

// Roda os casos de um arquivo de teste. `said` recebe uma linha por caso e por defeito. Devolve quantos caíram.
struct EventReport { int ran = 0, fell = 0; };
EventReport run_event_tests(const Tales&, const std::string& file, const std::string& text, const std::string& only, const std::function<void(const std::string&)>& said);
EventReport run_event_tests(const Tales&, const std::string& file, const std::string& text, const std::function<bool(const EventTests::Case&)>& wanted, const std::function<void(const std::string&)>& said);  // só os casos que servem
// Um texto como apareceria no começo do jogo: a chave do idioma e o que vai entre chaves. Para quem escreve a fala.
std::string story_words(const Tales&, const std::string& written, const Arguments& own = {}, const Languages* = nullptr);

// O que o script ganha: chave, variavel, grupo e os outros. `fight`: a batalha acabou.
struct StoryFunction { ScriptFunction call; std::string points = {}; };  // `points`: o que o primeiro argumento nomeia, como em `EventUse::kind`
std::vector<StoryFunction> story_functions(Story&, const Tales&, std::function<std::string(const std::string& how)> fight);

}  // namespace atelie
