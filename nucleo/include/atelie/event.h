// SPDX-License-Identifier: MIT
// O evento sem código: um arquivo com páginas, e em cada página os comandos, um por linha. Aqui está o arquivo, a lista dos comandos, de onde saem a
// conferência, o guia e a janela, e o editor, com desfazer. Quem roda o evento é `Story`. O guia é docs/eventos.md.
#pragma once
#include <functional>
#include <map>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

#include "atelie/commands.h"

namespace atelie {

// Um campo de um comando, ou uma condição: o que cabe nele, e para o que ele aponta.
struct EventField : Rule {
    // Nothing: só o valor. Amount: um número, ou o nome de uma variável. Words: um texto, direto ou pela chave do idioma. Spot: uma peça, ou [x, y] em pontos. Cell: [x, y], um lugar na grade do mapa.
    enum Points { Nothing, Amount, Switch, Variable, Item, Hero, Battle, Event, SceneFile, MapFile, Cell, OfPiece, Spot, ScreenName, Sound, Picture, Words };
    Points points = Nothing;
    bool main = false;                                      // vem sem o nome, logo depois do comando, na ordem em que estão aqui
    std::vector<std::string> options = {};                  // se só vale um destes
};
struct EventCommand {
    // O que ele faz, para quem roda. Part: a linha de dentro de um bloco, como senao. Test: só nos casos de teste. Um novo entra aqui e na lista, e o compilador cobra o resto.
    enum Order { None, Fala, Escolha, Part, Numero, Se, Repetir, Sair, Parar, Esperar, Chamar, Fim, Ligar, Desligar, Variavel, Recomecar, Dar, Tirar, Comprar, Vender, Dinheiro, Loja, Entra, Sai, Cura, Mover, Ir, Tela, Efeito, Batalha, Guardar, Continuar, Avisar, Som, Musica, Fechar, Test };
    Order order;
    bool changes;                                           // pode mudar o estado do jogo, ou a cena: só uma página com um destes deixa de valer
    std::string name, about, group;                         // o grupo é o do menu: fala, caminho, estado, bolsa, cena, som, teste
    std::vector<EventField> rules;
    std::vector<std::string> parts = {};                    // as linhas que só existem dentro dele, como senao e opcao
    bool opens = false;                                     // abre um bloco, que acaba em `fim`
    bool conditions = false;                                // aceita também as condições
    bool test = false;                                      // só nos casos de teste
};
const std::vector<EventCommand>& event_commands();          // todos, na ordem do guia. As partes, como senao, também estão aqui
const EventCommand* event_command(std::string_view name);
const std::vector<EventField>& event_head();                // os campos de [evento]
const std::vector<EventField>& event_page_head();           // os de uma página, fora as condições e os da peça
const std::vector<EventField>& event_conditions();          // o que serve numa página, em `se` e em `espera`
inline constexpr const char* Triggers[] = {"agir", "encostar", "encostado", "sozinho", "paralelo"};

// Uma linha de comandos. Sem nome, ela é só o comentário, ou uma linha vazia.
struct EventLine {
    std::string name;
    Arguments with;                                         // os principais também vão pelo nome
    std::string comment;                                    // sem o #
    int line = 0;                                           // no arquivo; zero se não veio de um
    bool operator==(const EventLine& o) const { return name == o.name && with == o.with && comment == o.comment; }
    std::string write() const;                              // sem o recuo
    static std::optional<EventLine> read(std::string_view text, std::string& why);
};
using EventLines = std::vector<EventLine>;
// O valor que a peça dá ao evento dela: na cena, `valor.item = "limao"`; no evento, "eu.item" no lugar de qualquer valor de um comando, e em `quem` e `rosto` de [evento].
// Não serve em chave, em que eu. é a chave própria, num campo de opções fechadas, dentro de uma lista, na página nem nos casos de teste: ali `event_misfit` o recusa.
inline constexpr std::string_view OwnPart = "valor.";
std::string own_value(const EventField&, const Value&);     // o nome dele, ou nada se o valor é um comum
std::string event_misfit(const EventField&, const Value&);  // por que o valor não serve no campo, ou nada
bool asks_own(const EventLine&);
std::string fill_own(EventLine&, const Arguments& own);     // põe os valores da peça no lugar; por que não deu, ou nada
// Por que estes comandos não servem: nome, campo ou valor errado, e bloco que não fecha. Se o que eles apontam existe, quem sabe é `Tales`.
Flaws event_flaws(const EventLines&, bool test);
// Onde cada linha leva quando não segue para a de baixo: o `se` que não serve, o fim do bloco. Um por linha; −1 nas outras.
std::vector<int> event_jumps(const EventLines&);
std::vector<int> event_depths(const EventLines&);           // o recuo de cada linha, em blocos
size_t event_end(const EventLines&, size_t at);             // a linha depois do bloco, ou da parte, que começa aqui; de um comando comum, a seguinte

struct EventPage {
    std::string name;
    Arguments fields;                                       // tudo menos `faz`: o gatilho, as condições e os campos da peça
    EventLines lines;
    int line = 0;                                           // a da tabela, no arquivo
    std::map<std::string, int, std::less<>> places = {};    // a de cada campo
    std::string trigger() const;
    bool operator==(const EventPage& o) const { return name == o.name && fields == o.fields && lines == o.lines; }
};

class EventFile {
public:
    static constexpr int Format = 1;                        // a versão do arquivo: docs/formatos.md
    static constexpr std::string_view Ending = ".evento.toml";
    std::string heading;                                    // os comentários do topo
    Arguments fields;                                       // de [evento], menos `formato`: nome, quem e rosto
    std::map<std::string, int, std::less<>> places = {};    // a linha de cada um, no arquivo
    std::vector<EventPage> pages;                           // vale a última que serve
    const EventPage* find(std::string_view page) const;
    bool operator==(const EventFile& o) const { return heading == o.heading && fields == o.fields && pages == o.pages; }

    std::string write() const;
    Flaws flaws() const;                                    // vazio quando pode ser gravado
    static std::optional<EventFile> read(std::string_view text, Flaws&);
    static std::optional<EventFile> load(const std::string& path, Flaws&);
    bool save(const std::string& path, Flaws&) const;
};

// Os casos de teste: os mesmos comandos, e mais agir, responde e espera.
struct EventTests {
    static constexpr int Format = 1;
    static constexpr std::string_view Ending = ".eventos.toml";
    struct Case { std::string name; EventLines lines; int line = 0; };
    std::vector<Case> cases;
    static std::optional<EventTests> read(std::string_view text, Flaws&);
};

// Com o que o jogo começa, e a lista das chaves e das variáveis: eventos/estado.toml.
struct StateFile {
    static constexpr int Format = 1;
    static constexpr const char* Name = "estado.toml";
    std::string heading;
    Arguments fields;                                       // de [estado], menos `formato`
    std::map<std::string, std::string, std::less<>> switches, variables;  // o nome, e o que ela é
    std::map<std::string, int, std::less<>> places = {};    // em que linha está cada uma: "chave x", "variavel x" ou o campo
    bool operator==(const StateFile& o) const { return heading == o.heading && fields == o.fields && switches == o.switches && variables == o.variables; }
    static const std::vector<EventField>& rules();          // os campos de [estado]
    std::string text(std::string_view field, std::string_view otherwise = "") const;
    double number(std::string_view field, double otherwise) const;
    std::vector<std::string> texts(std::string_view field) const;
    std::string write() const;
    Flaws flaws() const;
    static std::optional<StateFile> load(const std::string& path, Flaws& out);
    static std::optional<StateFile> read(std::string_view text, Flaws&);
};

// O arquivo na mão da janela, do terminal ou de um agente: comandos com nome, e desfazer. Se um não dá certo, nada muda.
template <class File>
class FileEditor {
public:
    explicit FileEditor(File f = {}) : live(std::move(f)) {}
    const File& file() const { return live; }
    static const std::vector<Command>& commands();          // com os campos de cada um; `run` deles é vazio, pois não mudam a cena
    Answer run(std::string_view line) { return run(std::vector<std::string>{std::string(line)}); }
    Answer run(const std::vector<std::string>& lines);      // todos ou nenhum, e um desfazer tira todos
    std::string undo();                                     // o que foi desfeito, ou nada
    std::string redo();

private:
    struct Step { std::string what; File before, after; };
    std::string apply(File&, std::string_view line) const;
    File live;
    std::vector<Step> steps;
    size_t now = 0;
};
using EventEditor = FileEditor<EventFile>;
using StateEditor = FileEditor<StateFile>;

}  // namespace atelie
