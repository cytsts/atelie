// SPDX-License-Identifier: MIT
// O depurador visto de fora: fala o DAP (Debug Adapter Protocol) com o painel do editor, ou com outro editor, por um soquete desta máquina. Uso em docs/scripts.md.
#pragma once
#include <functional>
#include <map>
#include <memory>
#include <string>
#include <vector>

#include "atelie/json.h"
#include "atelie/script_debug.h"

namespace atelie {
class Game;

// Tudo roda na linha do jogo: entre dois quadros por `look`, e enquanto um script está parado, de dentro de `stop`.
// Entra um programa só, com a senha, e a porta se fecha atrás dele. Se ele some, o jogo segue como se não houvesse depurador.
class Debugger final : public ScriptDebugger {
public:
    static constexpr size_t ShortestPassword = 16;
    static constexpr size_t MostHead = 4 << 10, MostBody = 1 << 20, MostWaiting = 16 << 20;  // bytes: do cabeçalho e do corpo de um pedido, e do que espera o outro lado ler
    static constexpr size_t MostKnocking = 8;               // conexões que ainda não deram a senha; a mais velha dá lugar

    Debugger(Game& game, const std::string& folder);        // a pasta do projeto, que ainda não abriu
    ~Debugger() override;
    // `where`: uma porta de 127.0.0.1, em que 0 é qualquer uma livre, ou o caminho de um soquete do Unix que ainda não existe. Nunca se ouve fora da máquina.
    bool listen(const std::string& where, std::string password, std::string& why);
    std::string address;                                    // onde ficou ouvindo
    void wait();                                            // até o outro lado dizer onde parar e mandar começar. Antes de abrir o jogo: o começo dos scripts também se depura
    void look() { serve(0); }                               // a cada quadro
    void finish(int code);                                  // o jogo acabou
    std::function<bool()> idle;                             // com o script parado, várias vezes por segundo; falso: a pessoa fechou a janela

    bool on() const override { return live; }
    std::optional<ScriptStop> here(std::string_view file, int line, ScriptPause&) override;
    bool fails(bool caught) const override { return !closed && (caught ? held_error : loose_error); }
    ScriptGo stop(ScriptStop, const std::string& what, ScriptPause&) override;

private:
    struct Line;                                            // uma conexão
    struct Refusal { std::string why; };                    // o pedido não deu, e é isto que se responde
    void serve(int milliseconds);                           // recebe, atende e manda o que houver; espera até isso se não há nada
    void shut();                                            // não entra mais ninguém
    void leave(const char* why);                            // o outro lado saiu
    bool read(Line&);                                       // atende os pedidos inteiros que chegaram; falso acaba com a conexão
    void answer(Line&, const Json& request);
    Json obey(Line&, const std::string& command, const Json& with);
    Json look_inside(const std::string& command, const Json& with);  // os pedidos que só valem com o script parado
    Json set_points(const Json& with);
    void send(Line&, Json::Object message);
    void event(const char* name, Json::Object body = {});
    void output(const char* category, const char* kind, const std::string& text, const ScriptPlace&);
    Json source(const std::string& file) const;
    std::optional<std::string> ours(const std::string& path) const;  // o caminho a partir da pasta do projeto
    std::vector<ScriptVariable> piece_fields() const;

    Game& game;
    const std::string folder;
    std::string password, socket_file;
    int door = -1;
    std::vector<std::unique_ptr<Line>> knocking;            // os que ainda não deram a senha
    std::unique_ptr<Line> line;                             // o que entrou
    std::function<void()> then;                             // o que fazer logo depois de responder
    bool live = false, ready = false;                       // entrou; e já mandou começar
    bool pausing = false, loose_error = true, held_error = false, ends_game = false;
    bool closed = false;                                    // fecharam a janela com o jogo parado: não para mais
    int first_line = 1;                                     // como o outro lado conta as linhas
    std::map<int, std::map<std::string, std::string, std::less<>>> points;  // linha, arquivo e condição
    ScriptPause* paused = nullptr;
    std::string error;                                      // o que fez parar, se foi um erro
    std::optional<ScriptGo> go;
    double sent = 0;
};
}  // namespace atelie
