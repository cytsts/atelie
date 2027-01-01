// SPDX-License-Identifier: MIT
// As opções e o idioma do jogo: oferece as de sempre, lê e guarda o arquivo da pessoa, aplica na hora, e dá a tela de Opções. O guia é docs/opcoes-e-idiomas.md.
#pragma once
#include <array>

#include "atelie/game_screens.h"

namespace atelie {
std::string person_folder(const std::string& game);         // onde fica o que é de quem joga: $XDG_DATA_HOME/atelie/NOME, ou ~/.local/share/atelie/NOME
// O volume que a pessoa escolheu, de 0 a 1, na ordem de `Bus`: tudo, música, ambiente, vinheta e efeito. O módulo do som o passa a `Sound::person` a cada quadro.
std::array<float, 5> person_volumes(const Settings&);

class GameOptions : public Module {
public:
    static constexpr const char* Screen = "opcoes";         // a tela: a do projeto, em telas/opcoes.tela.toml, ou a pronta
    explicit GameOptions(GameScreens& all);

    void offer(Game&, std::vector<ScriptFunction>&) override;
    void open(Game&) override;
    void input(Game&, GameFrame&) override;
    void close(Game&) override;

private:
    void read(Game&);
    void save(Game&);
    void apply(Game&);                                      // as teclas e o idioma; a imagem e o som quem aplica é o programa e o módulo do som
    GameScreen ready(const Game&) const;                    // a tela pronta
    void show(Game&);                                // põe na tela aberta o que vale agora
    bool act(Game&, const ScreenEvent&);
    void capture(Game&, GameFrame&);                        // espera a tecla nova
    std::string label(const Game&, const std::string& key) const;  // "K_SPACE" vira "Espaço"
    std::string repeated(const Game&) const;

    GameScreens& screens;
    std::string project, file;                              // a pasta do projeto que se leu, e o arquivo da pessoa
    std::string waiting;                                    // a opção que espera uma tecla, como "teclas.pular"
    bool listening = false;                                 // falso no primeiro quadro da espera
    std::vector<InputEnum> held;                            // o que já estava apertado
    size_t applied = 0, bound = 0, saved = 0;               // em que mudança das opções cada coisa ficou em dia
    Level level = Level::High;
    float quiet = 0;                                        // segundos sem mudar nada
    bool ours = false;                                      // a tela aberta é a pronta, e não a do projeto
    bool fresh = false;                                     // há o que aplicar, mesmo sem mudança
};
}  // namespace atelie
