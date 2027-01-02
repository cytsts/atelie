// SPDX-License-Identifier: MIT
// Os eventos sem código dentro do jogo: liga `Story` à cena, às telas e aos outros módulos, e move quem joga e as peças que andam. O guia é docs/eventos.md.
#pragma once
#include "atelie/conversation.h"
#include "atelie/game_maps.h"

namespace atelie {
class GameEvents : public Module, StoryWorld {
public:
    GameEvents(GameScreens&, Match&, SaveMore&, GameMaps&);
    Tales tales;
    Story story;
    Conversation talk;

    void offer(Game&, std::vector<ScriptFunction>&) override;
    void open(Game&) override;
    void input(Game&, GameFrame&) override;
    void step(Game&, float seconds) override;
    void close(Game&) override;
    std::string resume_from(int slot, bool& found) { return load(slot, found); }  // continua a partida deste espaço, com a cena e o lugar: o mesmo que o comando `continuar`
    const std::string& side() const { return facing; }      // para que lado quem joga está virado
    std::vector<Story::Place> seats();                      // as peças com evento, a cena, e os que correm em toda parte
    std::string begin(const std::string& event);            // começa já este evento, pela peça que o tem nesta cena; por que não, se não deu: "ocupado", "sem_peca" ou "sem_pagina"

private:
    struct Actor { std::string piece, event; const EventPage* page = nullptr; Area box, picture; double reach = 1; bool touching = false, person = false; };  // `person`: tem uma folha de quadros, e é mais alta do que o lugar em que pisa
    struct Route { StoryRoute asked; size_t at = 0; bool begun = false; Vec2 from, to; double left = 0, stuck = 0; };
    struct Kept { std::optional<Value> place; std::string side, scene, map; };  // onde a partida guardada estava
    void ask(const StoryAsk&) override;
    void walk(const StoryRoute&) override;
    bool walking(const std::string& piece) override { return routes.contains(piece); }
    std::string go(const StoryTrip& t) override { return maps.go({.scene = t.scene, .map = t.map, .cell = t.cell, .at = t.place, .side = t.side, .who = hero, .seconds = 0, .again = !t.scene.empty()}); }  // a cena dita abre de novo, mesmo que seja a de agora
    bool going() override { return maps.going(); }
    std::string call(const std::string& function, const Arguments&) override;
    bool covered(const std::string& screen) override { return screens.screens.is_open(screen); }
    void tell(const std::string& function, const std::vector<Value>&) override;
    std::string save(int slot) override;
    std::string load(int slot, bool& found) override;
    bool kept() override;
    void trouble(const std::string&) override;
    Arguments own(const std::string& piece) override;

    void look();                                            // vê de novo que peças há
    void dress(const std::string& piece, const EventPage* before, const EventPage* now);  // os campos da página na peça
    void change(const std::string& piece, const std::string& field, const Value& v);
    std::optional<Area> feet(const std::string& piece, bool whole, Area* picture = nullptr);  // onde ela pisa; `whole`: o tamanho todo, de quem está parado
    bool here(const std::string& piece);
    Vec2 place_of(const std::string& piece);
    void landed(const std::string& who, const std::string& side);  // uma peça chegou a um lugar, pelo evento ou pelo script: a rota dela acaba
    void turn(const std::string& piece, const std::string& side, bool moves);  // a animação, se a folha tem uma com este nome
    Area below(const Actor&, const Area& body, bool up);     // o lugar de quem joga diante dela: de baixo de outra pessoa, conta também o corpo, para não a cobrir
    bool blocked(const std::string& piece, Area box, bool also_player, bool up);
    void move_player(float seconds);
    void move_routes(float seconds);
    void meet(bool start);                                  // quem encosta em quem; sem `start`, só anota
    void wander();                                          // quem joga mudou de lugar na grade: se é numa região com encontros, conta, e um dia começa um
    void act();                                             // o botão de agir, e o toque numa peça
    void settle_fight();                                    // se ela acabou, ou se não há mais quem a acabe

    Match& match;
    GameScreens& screens;
    GameMaps& maps;
    Game* game = nullptr;
    size_t project = 0;                                     // de qual dos que o jogo abriu são os eventos
    bool begun = false;
    std::map<std::string, ScriptFunction, std::less<>> known;  // dos outros módulos, as que os comandos usam
    std::map<std::string, std::map<std::string, std::optional<Value>>> worn;  // como era cada campo que uma página mudou
    std::vector<Actor> actors;
    std::vector<Story::Place> placed;                       // as peças com evento, e a cena, como `story` as tem
    std::map<std::string, Route, std::less<>> routes;
    std::optional<size_t> seen;
    std::string hero, facing = "baixo", tapped, lent;  // `lent`: a última tela que um evento abriu
    Vec2 was;                                               // onde quem joga estava no passo anterior
    size_t mover = 0;                                       // o evento que prendia o jogo na última chegada; zero, nenhum
    bool walks = false, wiped = false;                      // `wiped`: o dedo que fechou a conversa ainda pode valer como toque
    std::optional<Kept> resume;
    std::optional<std::array<int, 2>> stood;                // o lugar da grade em que quem joga estava
    int64_t pace = 0;                                       // quantos lugares faltam para o encontro; zero, por sortear
    bool continuing = false;                                // quem recupera é `load`, que só acaba com o que corre quando sabe para que cena vai
    std::string fighter, fought;                            // a peça da batalha, e como ela acabou
};
}  // namespace atelie
