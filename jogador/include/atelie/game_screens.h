// SPDX-License-Identifier: MIT
// As telas do projeto dentro do jogo: lê a pasta telas/, atende antes dele, avisa os scripts e pinta por cima. O guia é docs/telas.md.
#pragma once
#include <set>

#include "atelie/game.h"
#include "atelie/screen_keys.h"

namespace atelie {
void fit_screens(Screens&, Brush&, const GameView&);        // põe as telas na área segura da janela

class GameScreens : public Module {
public:
    Screens screens;
    std::function<bool(Game&, const ScreenEvent&)> first;   // vê antes dos scripts o que foi acionado; com verdadeiro, eles não ficam sabendo
    std::set<std::string, std::less<>> lively;              // as que ficam com a entrada, mas deixam o jogo andar por baixo, como a da conversa
    bool touched = false;                                   // um dedo encostou neste quadro, também quando a entrada era de outro módulo

    void offer(Game&, std::vector<ScriptFunction>&) override;
    void open(Game&) override;
    void input(Game&, GameFrame&) override;
    void paint(Game&, Brush&, const GameView&) override;
    void close(Game&) override { screens.clear(); }
    bool holds() const override { return screens.grabs() && !lively.contains(screens.holder()); }

private:
    std::optional<ScreenPicture> picture(Game&, const std::string& file);
    std::optional<ScreenKeys> keys;
    Actions* of = nullptr;                                  // de quem `keys` é
    Brush* brush = nullptr;
    std::map<std::string, int, std::less<>> numbers;        // de cada figura já aberta, no pincel; −1 é a que não abre
    bool finger = false;
    size_t project = 0;                                     // de qual dos que o jogo abriu são as figuras
};
}  // namespace atelie
