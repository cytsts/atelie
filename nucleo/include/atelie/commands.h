// SPDX-License-Identifier: MIT
// O único caminho para mudar a cena: comandos com nome, limites e desfazer. Botão, script e agente usam os mesmos.
#pragma once
#include <functional>
#include <map>
#include <optional>
#include <string>
#include <utility>
#include <vector>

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

// A cena na mão de um comando. Guarda cada peça como estava antes de mexer nela: por isso todo comando se desfaz, sem escrever como.
class Change {
public:
    explicit Change(Scene& s, Library* l = nullptr) : live(s), library(l) {}
    const Scene& scene() const { return live; }
    // Cria se não há; "cena" é a cena inteira. A de dentro de uma peça pronta vem inteira, e só o que mudar fica guardado.
    // Não use a referência depois de tirar a peça com remove().
    Piece& edit(const std::string& id);
    void remove(const std::string& id);                     // com tudo o que está nela
    void same_changes(const std::string& from, const std::string& to);  // a peça pronta `to` fica com as mesmas diferenças de `from`
    std::string made;                                       // o número da peça que o comando criou, para quem o chamou
    size_t lost() const { return gone.size(); }             // quantas peças que já havia foram tiradas, com as que estavam nelas; a pronta conta como uma

private:
    friend class Editor;
    void keep(const std::string& id);
    std::string trim();                                     // das que vieram inteiras, deixa só a diferença
    Scene& live;
    Library* library;
    std::map<std::string, std::optional<Piece>> before;
    std::set<std::string> opened, gone;
};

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
    std::function<std::string(const Command&)> before;      // antes de um comando rodar
    std::function<std::string(const Change&)> after;        // depois do pedido inteiro, e antes de ele valer
};

class Editor {
public:
    // A biblioteca vive mais que o editor. `file` é o caminho desta cena no projeto, para ela não entrar em si mesma.
    explicit Editor(Scene scene = {}, Library* library = nullptr, std::string file = {});
    const Scene& scene() const { return live; }
    const std::vector<Command>& commands() const { return known; }
    void teach(Command c);                                  // um comando do jogo; com o nome de outro, fica no lugar dele
    void teach(Rule field) { fields.insert_or_assign(field.name, std::move(field)); }  // um campo de peça do jogo, com limites
    const Rule* field(std::string_view name) const { const auto i = fields.find(name); return i == fields.end() ? nullptr : &i->second; }  // nulo se o campo não tem regra

    Guard watch(Guard g) { return std::exchange(guard, std::move(g)); }  // devolve a de antes

    // Se um comando não dá certo, ou deixaria a cena com defeito, nada muda.
    Answer run(std::string_view name, const Arguments& with);
    Answer run(std::string_view line);                      // mover peca="mesa" em=[1, 2, 0]
    Answer run(const std::vector<std::string>& lines);      // todos ou nenhum, e um desfazer tira todos

    // Para quem oferece mais do que comandos, como as perguntas de um script: os mesmos limites, e a peça como ela está.
    std::string check(const std::vector<Rule>& rules, const Arguments& with) const;  // por que `with` não serve, ou nada
    std::optional<Piece> piece(const std::string& id) const;  // "cena" é a cena inteira; a de dentro de uma peça pronta vem inteira

    std::string undo();                                     // o que foi desfeito, ou nada se não havia o que desfazer
    std::string redo();

private:
    struct Step { std::string what; std::map<std::string, std::pair<std::optional<Piece>, std::optional<Piece>>> pieces; };
    std::string apply(Change& change, std::string_view name, const Arguments& with) const;
    std::string apply(Change& change, std::string_view line) const;
    Answer finish(Change& change, std::string wrong, std::string what);
    std::string check(const Rule& rule, const Value& v) const;
    void put(const std::string& id, const std::optional<Piece>& p);

    Scene live;
    Library* library;
    std::string file;
    std::vector<Command> known;
    Guard guard;
    std::map<std::string, Rule, std::less<>> fields;
    std::vector<Step> steps;
    size_t now = 0;                                         // quantos passos valem; os de depois são os desfeitos
};

}  // namespace atelie
