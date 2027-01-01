// SPDX-License-Identifier: MIT
// O único caminho para mudar a cena e as fichas do jogo: comandos com nome, limites e desfazer. Botão, script e agente usam os mesmos.
#pragma once
#include <deque>
#include <functional>
#include <map>
#include <optional>
#include <string>
#include <utility>
#include <vector>

#include "atelie/cards.h"
#include "atelie/library.h"

namespace atelie {

// O que vale num parâmetro de comando, ou num campo de peça: o tipo, os limites e para que serve.
struct Rule {
    enum Kind { Any, Yes, Number, Whole, Text, OwnPiece, OnePiece, PieceOrScene };  // OwnPiece não aceita as de dentro de uma peça pronta
    std::string name, about;
    Kind kind = Any;
    double least = -1e6, most = 1e6;                        // do número, e de cada um da lista; no texto, `most` é quantas letras cabem
    bool needed = true;                                     // só nos comandos
    std::string field;                                      // só nos comandos: vale a regra deste campo, como "lugar.em"
};
using Arguments = std::map<std::string, Value, std::less<>>;
// Separa `mover peca="mesa" em=[1, 2, 0]` em comando e parâmetros. Devolve por que não deu, ou nada.
std::string read_command(std::string_view line, std::string& name, Arguments& with);
// O tipo e os limites de um valor. Não olha a cena: se a peça existe, quem confere é o `Editor`.
std::string fits(const Rule& rule, const Value& v);

// A cena e as fichas na mão de um comando. Guarda cada peça e cada ficha como estava antes de mexer nela: por isso todo comando se desfaz, sem escrever como.
class Change {
public:
    explicit Change(Scene& s, Library* l = nullptr, Cards* c = nullptr, size_t* last = nullptr) : live(s), library(l), counted(last), set(c ? *c : spare) {}
    const Scene& scene() const { return live; }
    const Cards& cards() const { return set; }
    // Cria se não há; "cena" é a cena inteira. A de dentro de uma peça pronta vem inteira, e só o que mudar fica guardado.
    // Não use a referência depois de tirar a peça com remove().
    Piece& edit(const std::string& id);
    void remove(const std::string& id);                     // com tudo o que está nela
    std::string new_id(std::string_view name) const { return counted ? live.new_id(name, *counted) : live.new_id(name); }  // para a peça que se vai criar
    void same_changes(const std::string& from, const std::string& to);  // a peça pronta `to` fica com as mesmas diferenças de `from`
    Card& card(const std::string& type, const std::string& name);  // a ficha, para mudar; cria se não há. Depois do comando, ela é conferida
    void remove_card(const std::string& type, const std::string& name);
    void rename_card(const std::string& type, const std::string& from, const std::string& to);  // a mesma ficha, com outro nome: não é perda
    bool together = false;                                  // veio com outros, que valem todos ou nenhum: o que não se desfaz, como gravar, recusa
    std::string made;                                       // o que o comando responde a quem o chamou: o número da peça que criou, ou o texto pedido
    // O que o comando fez fora da cena, como pôr um arquivo na pasta: se o pedido não valer, `take_back` o tira. Desfazer não o chama.
    void made_outside(std::function<void()> take_back) { outside.push_back(std::move(take_back)); }
    bool went_outside() const { return !outside.empty(); }  // se algum comando do pedido fez isso
    size_t lost() const { return gone.size(); }             // quantas peças que já havia foram tiradas, com as que estavam nelas; a pronta conta como uma
    size_t lost_cards() const { return gone_cards.size(); } // e quantas fichas
    Forbids forbids = [](const std::string&) { return std::string(); };  // o comando que lê ou grava arquivo pergunta antes, por cada um

private:
    friend class Editor;
    void keep(const std::string& id);
    std::string trim();                                     // das que vieram inteiras, deixa só a diferença
    using CardId = std::pair<std::string, std::string>;
    Scene& live;
    Library* library;
    size_t* counted;
    std::map<std::string, std::optional<Piece>> before;
    std::set<std::string> opened, gone;
    std::vector<std::function<void()>> outside;
    Cards spare;                                            // só para quem não tem fichas
    Cards& set;
    std::map<CardId, std::optional<Card>> cards_before;     // pelo tipo e pelo nome
    std::map<CardId, std::string> first_names;              // das que trocaram de nome neste pedido, o que tinham antes dele
    std::set<CardId> gone_cards;
};
constexpr size_t MostShown = 32 << 10;                      // em bytes; o que não cabe numa resposta de `ver_fichas` fica para a seguinte, que começa por `desde`
// O que `criar` faz com nome, numero, pai e em, para o comando que também cria uma peça. Devolve por que não deu, ou nada; o número fica em `made`.
std::string create_piece(Change& change, const Arguments& with);

struct Command {
    std::string name, about;
    std::vector<Rule> rules;                                // conferidas antes de rodar
    std::function<std::string(Change&, const Arguments&)> run;  // devolve por que não deu, ou nada
    bool code = false;                                      // roda código livre, que alcança mais do que a cena e não se desfaz: um agente só o usa com o sim de uma pessoa
};

struct Answer {
    bool ok = false;
    std::string said;                                       // o número da peça criada, ou por que não deu
};

// Quem confere o que vem de um agente. Cada uma devolve por que não pode, ou nada; o que não pode não muda a cena. Desfazer e refazer não passam por aqui.
struct Guard {
    std::function<std::string(const Command&)> before = {}; // antes de um comando rodar
    std::function<std::string(const Change&)> after = {};   // depois do pedido inteiro, e antes de ele valer
    Forbids forbids = {};                                   // antes de um comando ler ou gravar um arquivo
};

class Editor {
public:
    // A biblioteca vive mais que o editor. `file` é o caminho desta cena no projeto, para ela não entrar em si mesma.
    // `cards` são as fichas do jogo, que mudam pelos mesmos comandos e se desfazem junto.
    explicit Editor(Scene scene = {}, Library* library = nullptr, std::string file = {}, Cards cards = {});
    const Scene& scene() const { return live; }
    const Cards& cards() const { return held; }
    const Library* shelf() const { return library; }        // a biblioteca dele, ou nulo
    // Outro editor, que sabe os mesmos comandos e campos, tem uma cópia das fichas e é conferido pela mesma guarda, com esta cena e sem passo nenhum.
    Editor twin(Scene scene, Library* library, std::string file) const;
    const std::vector<Command>& commands() const { return known; }
    void teach(Command c);                                  // um comando do jogo; com o nome de outro, fica no lugar dele
    void teach(Rule field) { fields.insert_or_assign(field.name, std::move(field)); }  // um campo de peça do jogo, com limites
    const Rule* field(std::string_view name) const { const auto i = fields.find(name); return i == fields.end() ? nullptr : &i->second; }  // nulo se o campo não tem regra

    Guard watch(Guard g) { return std::exchange(guard, std::move(g)); }  // devolve a de antes

    // Se um comando não dá certo, ou deixaria a cena com defeito, nada muda. Se ele lança exceção, também não, e ela chega a quem chamou.
    Answer run(std::string_view name, const Arguments& with);
    Answer run(std::string_view line);                      // mover peca="mesa" em=[1, 2, 0]
    Answer run(const std::vector<std::string>& lines);      // todos ou nenhum, e um desfazer tira todos

    // Para quem oferece mais do que comandos, como as perguntas de um script: os mesmos limites, e a peça como ela está.
    std::string check(const std::vector<Rule>& rules, const Arguments& with) const;  // por que `with` não serve, ou nada
    std::optional<Piece> piece(const std::string& id) const;  // "cena" é a cena inteira; a de dentro de uma peça pronta vem inteira

    // Um passo que não é da cena nem das fichas, como uma mudança nos eventos do projeto, na mesma fila. Ele já está feito: `turn(true)` o desfaz, e
    // `turn(false)` o refaz. Com `with_last`, sai e volta junto do passo de antes. Quem o dá vive mais que os passos.
    void add_step(std::string what, std::function<void(bool back)> turn, bool with_last = false);
    std::string add_type(CardType t);                       // um tipo de ficha novo, que não é passo; por que não deu, ou nada

    std::string undo();                                     // o que foi desfeito, ou nada se não havia o que desfazer
    std::string redo();
    size_t undoable() const { return now; }                 // quantos passos há para desfazer
    size_t redoable() const { return steps.size() - now; }  // e para refazer
    std::optional<size_t> counted;                          // com valor, a peça nova sem número ganha o próximo da conta, e não um sorteado: o mesmo começo dá os mesmos
    size_t changes() const { return changed; }              // só cresce, a cada mudança da cena ou das fichas: quem guarda uma conta feita dela sabe quando refazer
    size_t keep = 10000;                                    // o teto de passos guardados: além dele, o mais antigo sai, e não se desfaz mais

private:
    using CardId = std::pair<std::string, std::string>;
    struct Step {
        std::string what;
        std::map<std::string, std::pair<std::optional<Piece>, std::optional<Piece>>> pieces;  // de cada uma, o antes e o depois
        std::map<CardId, std::pair<std::optional<Card>, std::optional<Card>>> cards;
        std::vector<std::function<void(bool)>> others = {}; // os de fora, na ordem em que foram feitos
    };
    void push(Step);
    std::string apply(Change& change, std::string_view name, const Arguments& with) const;
    std::string apply(Change& change, std::string_view line) const;
    Answer attempt(Change& change, const std::string& what, const std::function<std::string()>& work);  // vale tudo, ou nada muda
    void take_back(const Change& change);                   // a cena, as fichas e a pasta como estavam antes dele
    std::string check(const Rule& rule, const Value& v) const;
    void put(const std::string& id, const std::optional<Piece>& p);
    void put(const CardId& id, const std::optional<Card>& c);

    Scene live;
    Library* library;
    std::string file;
    Cards held;
    std::vector<Command> known;
    Guard guard;
    std::map<std::string, Rule, std::less<>> fields;
    std::deque<Step> steps;
    size_t changed = 0;
    size_t now = 0;                                         // quantos passos valem; os de depois são os desfeitos
};

}  // namespace atelie
