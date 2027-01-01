// SPDX-License-Identifier: MIT
// Os movimentos e efeitos em 2D ligados ao jogo: as funções chegam aos scripts, e a chuva, a poeira, o golpe e o escuro, ao desenho. O guia é
// docs/movimentos-e-efeitos.md.
#pragma once
#include "atelie/effects.h"
#include "atelie/game.h"

namespace atelie {
class GameEffects : public Module {
public:
    static constexpr const char* Calm = "efeitos.reduzido";  // menos movimento; começa desligado
    std::vector<Settings::Switch> options() const;          // para a tela de Opções: ele primeiro, e depois um por efeito, como "efeitos.chuva". Os nomes são chaves de texto
    bool set(std::string_view field, bool on);              // vale já, também no meio de um movimento; falso se não há esse campo

    Effects effects;
    size_t veils = 0;                                       // quantas vezes alguém já chamou `escurecer`

    void offer(Game&, std::vector<ScriptFunction>&) override;
    void open(Game&) override;
    void input(Game&, GameFrame&) override;
    void before(Game&, float seconds) override;
    void step(Game&, float seconds) override { effects.after(seconds); }
    void aim(Game& game) override;
    void draw(Game& game, int width, int height) override;

private:
    void follow(const Settings&);                           // o que a pessoa escolheu passa a valer
    size_t project = 0;                                     // de que jogo é o que está na tela
    size_t followed = 0;                                    // em que mudança das opções eles ficaram em dia
    int art = -1;                                           // o lugar de `Effects::picture` em `Game::pictures`
};
}  // namespace atelie
