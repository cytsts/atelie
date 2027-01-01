// SPDX-License-Identifier: MIT
// Os movimentos e efeitos em 2D ligados ao jogo: as funções chegam aos scripts, e a chuva, a poeira, o golpe e o escuro, ao desenho. O guia é
// docs/movimentos-e-efeitos.md.
#pragma once
#include "atelie/effects.h"
#include "atelie/game.h"

namespace atelie {
class GameEffects : public Module {
public:
    // Um ligar da tela de Opções: o campo em que a escolha se guarda, o nome, a explicação e o padrão.
    struct Option { std::string field, name, about; bool otherwise = true; };
    static constexpr const char* Calm = "efeitos.reduzido";  // menos movimento; começa desligado
    std::vector<Option> options() const;                    // ele primeiro, e depois um por efeito, como "efeitos.chuva"
    bool set(std::string_view field, bool on);              // vale já, também no meio de um movimento; falso se não há esse campo

    Effects effects;

    void offer(Game&, std::vector<ScriptFunction>&) override;
    void open(Game&) override;
    void before(Game&, float seconds) override;
    void step(Game&, float seconds) override { effects.after(seconds); }
    void aim(Game& game) override;
    void draw(Game& game, int width, int height) override;

private:
    int art = -1;                                           // o lugar de `Effects::picture` em `Game::pictures`
};
}  // namespace atelie
