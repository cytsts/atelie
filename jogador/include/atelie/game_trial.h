// SPDX-License-Identifier: MIT
// A tela de provas, só para quem faz o jogo: com ele parado, acha chave, variável e evento pelo nome, muda o que for preciso e começa um evento. Não é um módulo: o
// jogo nem sabe que ela existe, e por isso nada dela entra na partida, no percurso gravado ou nos scripts. Quem diz se ela pode abrir é o programa. O guia é docs/eventos.md.
#pragma once
#include "atelie/game_events.h"

namespace atelie {
class GameTrial {
public:
    static constexpr size_t MostRows = 200;                 // as que a lista mostra de uma vez; o resto se acha escrevendo
    static constexpr const char* Name = "provas", * Permit = "provas.txt";  // `Permit`: o arquivo que a compilação deixa ao lado do jogador, e que o pacote não leva
    GameTrial(Game& g, GameEvents& e) : game(g), events(e) {}

    void watch(Actions&);                                   // a cada quadro do jogo, depois dele: o F9 a abre no seguinte
    bool open() const { return stage != Closed; }           // o jogo não recebe este quadro, nem a gravação. Vale até soltar a tecla que a fechou
    void update(Actions&, const GameView&, float seconds);  // no lugar do quadro do jogo, enquanto está aberta
    void paint(Brush&, const GameView&);
    Screens screens;                                        // só dela: as do jogo ficam como estavam

private:
    enum Part { Switches, Variables, Events };
    struct Entry { std::string name, label, about, looked; };  // `looked`: o que se procura, sem acento nem maiúscula
    void begin();
    void leave();
    void gather();                                          // o que há para mudar, na cena de agora
    void build();
    void find();                                            // o que serve ao que se escreveu, desde a primeira linha
    void to_first_row();
    void fill();                                            // as linhas que aparecem
    void turn_to(Part);
    void write(InputEnum key);
    void change(double value);
    void chosen(const ScreenEvent&);
    void put(const char* id, const char* field, const Value&);
    void say(const std::string& text) { put("aviso", "texto", text); }
    std::string tell(const char* key, const std::vector<std::string>& with = {}) const { return game.languages.text(std::string("provas.") + key, with); }

    Game& game;
    GameEvents& events;
    std::optional<ScreenKeys> keys;                         // só enquanto está aberta
    enum { Closed, Open, Leaving } stage = Closed;
    Part part = Switches;
    std::vector<Entry> all[3];
    std::vector<size_t> found;
    std::string typed() const;                              // o número que se escreve, com a vírgula do idioma
    std::string wanted, editing, number;                    // o que se procura; a variável escolhida, e o número que se escreve para ela
    std::vector<InputEnum> before;                          // o que estava apertado no quadro anterior
    bool changed = false;                                   // a escolhida já mudou, e não há outro número no meio: Esc fecha
    bool kept = false;                                      // o Enter ou o Esc foi de quem escrevia, até soltar
};
}  // namespace atelie
