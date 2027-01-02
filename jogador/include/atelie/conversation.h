// SPDX-License-Identifier: MIT
// As caixas dos eventos: a fala letra a letra, a escolha, o número e a loja. São telas comuns, e o projeto troca a pronta pela dele. O guia é docs/eventos.md.
#pragma once
#include "atelie/game_screens.h"
#include "atelie/story.h"
#include "atelie/talk.h"

namespace atelie {
class Conversation {
public:
    static constexpr const char *Talk = TalkScreen, *Shop = "loja";
    static constexpr const char* Letters = "efeitos.letras"; // o ligar das Opções
    static constexpr int Lines = TalkLines;                 // de uma página da fala
    static constexpr float PerSecond = 45;                  // letras
    explicit Conversation(GameScreens& all) : screens(all) { all.lively.insert(Talk); }

    void ready(Game&);                                      // põe as telas prontas que o projeto não tem. A cada cena
    void begin(Game&, const StoryAsk&, const Story&);
    void update(Game&, GameFrame&);                         // a cada quadro, depois das telas
    bool event(Game&, const ScreenEvent&, Story&);          // se era de uma destas telas
    std::optional<Value> take() { return std::exchange(reply, std::nullopt); }  // a resposta, uma vez só
    bool idle() const { return !asked; }
    bool open() const { return screens.screens.is_open(Talk) || screens.screens.is_open(Shop); }
    void close();                                           // tira as duas da tela

private:
    void put(const char* screen, const char* id, const char* field, const Value& v);
    void page(Game&, GameFrame&, bool go);
    void stock(Game&, const Story&);                        // as listas da loja
    void answer(Value v) { reply = std::move(v), asked.reset(); }
    GameScreens& screens;
    Actions* of = nullptr;
    std::optional<StoryAsk> asked;
    std::optional<Value> reply;
    bool reading = false;                                   // há texto em páginas: uma fala, ou a pergunta de um número, que só aparece depois
    std::string rest;                                       // dele: o que falta, desde o começo desta página
    float shown = 0;                                        // letras
    std::vector<std::string> goods, mine;                   // o que está em cada lista da loja
    int chosen = 0;
    bool buying = true;
};
}  // namespace atelie
