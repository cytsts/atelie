// SPDX-License-Identifier: MIT
// O mapa da cena no script: as perguntas de `map_questions` ao mapa de agora, e a viagem de um mapa a outro, com a tela escura. O guia é docs/mapa-para-o-jogo.md.
#pragma once
#include "atelie/game_effects.h"

namespace atelie {

struct Trip {                                               // para onde se vai. O que falta fica como está
    std::string scene, map;                                 // a cena e o mapa, a partir da pasta do projeto. Só com o mapa, abre-se a cena de mesmo nome, se há: `scene_of_map`
    std::optional<std::array<int, 2>> cell;                 // onde se chega, na grade do mapa
    std::optional<Value> at;                                // ou, sem grade: o número de uma peça da cena, ou [x, y] em pontos
    std::string side, who;                                  // para que lado se chega olhando, e quem viaja; sem isto, quem a câmera segue
    double seconds = .3;                                    // quanto a tela leva para escurecer, e outro tanto para clarear. Zero: já, sem escurecer
    bool again = false;                                     // abre a cena outra vez, mesmo que já seja a de agora
};

class GameMaps : public Module {
public:
    static constexpr double Alone = 1;                      // quantos segundos a tela espera, coberta, por quem a clareie na chegada. Depois, clareia sozinha
    explicit GameMaps(GameEffects& e) : effects(e) {}
    void offer(Game&, std::vector<ScriptFunction>&) override;
    void open(Game&) override;
    void before(Game&, float seconds) override;
    void step(Game&, float seconds) override;
    void close(Game&) override { looked = false, held.reset(), inside = nullptr; }

    std::string go(Trip);                                   // começa a viagem; por que não dá, ou nada. Serve ao script, e a quem mais troca de cena e de lugar
    bool going() const { return trip.has_value(); }         // do pedido até a chegada. Até lá, `acao` e `apertou` dizem ao script que nada está apertado
    bool stops(const std::string& who) const { return trip && (trip->seconds > 0 || traveller(trip->who) == who); }  // se ele espera: a tela escurece, ou é ele que viaja
    const TileMap* here() { const Game::Ground* g = ground(); return g ? g->map : nullptr; }                                  // o mapa que responde: o de `camera.limite` ou, sem ele, o primeiro da cena. Nulo se não há
    std::string file();                                     // o arquivo dele; vazio se não há
    std::array<int, 2> cell_of(const std::string& piece);   // o lugar da grade em que a peça pisa
    bool lets(const Area& from, const Area& to);            // se quem pisa na área pode ir para a outra, mudando só um lado: nenhuma beira fechada no caminho. Sem mapa, sim
    bool over_counter(const std::string& who, const std::string& other, int side);  // se, olhando para este lado, a outra peça está logo depois de um balcão
    std::function<void(const std::string& who, const std::string& side)> landed;  // quem chegou, e olhando para onde: já no lugar, no mesmo passo. Os eventos o usam
    std::function<bool()> busy;                             // quem pediu a viagem ainda está no meio do que faz, e pode clarear depois: a tela espera por ele

private:
    // Os scripts perguntam muitas vezes num passo: procura-se uma vez, e o passo seguinte olha de novo.
    const Game::Ground* ground();
    std::string traveller(const std::string& asked) const;
    std::array<double, 4> body(const std::string& piece) const;  // do lugar da peça ao pé dela, no meio, em pontos; e a largura e a altura
    std::array<int, 2> cell_at(double x, double y);
    Value spot(std::array<int, 2> cell, const std::string& piece);  // o lugar.em de quem pisa ali; sem peça, o meio do azulejo
    void arrive(Game&);                                     // já na cena certa: troca o mapa e põe quem viaja no lugar
    void veil(double much, double seconds, int after = 0, const Value::Numbers* color = nullptr);
    void wait();                                            // chegou sem clarear: se a tela está coberta e ninguém mexe nisso, um dia clareia
    void clear_alone(double seconds);

    GameEffects& effects;
    int veiled = 0;
    std::optional<Value::Numbers> dark;                     // de que cor a tela estava toda coberta, ao deixar a cena
    double alone = 0;                                       // quanto falta para clarear sozinha; zero, não espera
    size_t heard = 0;                                       // quantas vezes se tinha chamado `escurecer` quando ela começou a esperar

    Game* game = nullptr;
    size_t of = 0;                                          // de qual dos projetos que o jogo já abriu
    std::optional<Trip> trip;
    double left = 0;                                        // quanto falta para a tela estar escura
    bool leaving = false;                                   // pediu a outra cena, que ainda não abriu
    std::optional<std::vector<Value>> news;                 // a chegada que os scripts ainda não ouviram
    const Passage* inside = nullptr;                        // a passagem em que se chegou: só vale de novo depois que se sai dela
    std::string walker;                                     // quem chegou nela
    std::optional<Game::Ground> held;
    bool looked = false;
    std::map<std::string, std::function<ScriptReply(const Arguments&)>> known;  // dos outros módulos: escurecer e sortear
};
}  // namespace atelie
