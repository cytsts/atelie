// SPDX-License-Identifier: MIT
// Jogar no lugar: uma cópia da cena roda com os scripts e a física, e é jogada fora ao parar. A cena de quem chamou nunca é tocada.
// Não conhece janela nem placa de vídeo. Guia em docs/jogar.md.
//     std::string why;
//     auto play = Play::start(arrange.scene(), "meu-jogo", "fases/rua.cena.toml", {.at = Vec3{2, 0, 0}}, why);
//     if (play && !play->update(seconds)) say(play->error());  // a cada quadro; falso: um script errou, e o jogo parou
//     play.reset();                                           // parar
#pragma once
#include <deque>
#include <functional>
#include <memory>
#include <optional>
#include <string>

#include "atelie/commands.h"
#include "atelie/mesh.h"
#include "atelie/script.h"

namespace atelie {
// De onde o jogo começa.
struct PlayFrom {
    std::string scene;                                      // outra cena do projeto, pelo caminho a partir da pasta dele; vazio, a que veio
    std::optional<Vec3> at;                                 // onde: vai para `jogo.em` da cena, e a peça de `jogo.heroi` é posta ali
    Piece state;                                            // a partida: cada campo vai para a cena; `lugar.em` e `lugar.giro`, para o herói
};
// Junta ao estado um arquivo de partida guardada, ou um valor escrito como `heroi.vida=2.5`. Devolve por que não deu, ou nada.
std::string add_state(Piece& state, const std::string& what);
// Lê um lugar escrito como `4,-6,0.875`, em metros. Devolve por que não deu, ou nada; só muda `at` se deu.
std::string read_place(std::optional<Vec3>& at, const std::string& what);

class Play {
public:
    using Read = std::function<std::optional<Mesh>(const std::string& file, std::string& why)>;
    static constexpr double Tick = 1 / 60.;                 // segundos de um passo, dos scripts e da física
    static constexpr int MostTicks = 5;                     // por quadro: se a máquina não dá conta, o jogo anda mais devagar, e não trava
    static constexpr size_t MostScripts = 1000;

    // Joga uma cópia do que `editor` tem: a cena, as fichas, a biblioteca, os comandos e os campos do jogo, e a guarda, com os tetos e as recusas dela.
    // `folder` é a pasta do projeto, e `file` o caminho da cena nela. Nulo se não dá para começar, com o motivo: também se um script errou já no `comeco`.
    static std::unique_ptr<Play> start(const Editor& editor, const std::string& folder, const std::string& file, const PlayFrom& from, std::string& why, Read read = {});
    // O mesmo só com uma cena: sem fichas, sem guarda e com os comandos que já vêm.
    static std::unique_ptr<Play> start(const Scene& scene, const std::string& folder, const std::string& file, const PlayFrom& from, std::string& why, Read read = {});
    ~Play();

    bool update(float seconds);                             // anda o tempo que passou, em passos iguais; falso se o jogo parou por erro
    bool send(const std::string& event, const std::vector<Value>& with = {});  // avisa todos os scripts
    const std::string& error() const;                       // o que parou o jogo: arquivo, linha e motivo; vazio enquanto ele anda

    const Scene& scene() const;                             // a cópia, com o que os scripts mudaram
    const Cards& cards() const;                             // e a das fichas
    const Scene& shown() const;                             // a mesma, com as peças prontas abertas: é a que se desenha
    Flaws flaws() const;                                    // o que não entrou na física, e não impede de jogar
    std::string hero() const;                               // a peça de `jogo.heroi`, ou nada
    const std::deque<std::string>& said() const;            // os últimos recados de `dizer`
    long ticks() const;                                     // quantos passos já andou

private:
    Play();
    struct Inner;                                           // a física e o Lua não aparecem aqui
    std::unique_ptr<Inner> inner;
};
}  // namespace atelie
