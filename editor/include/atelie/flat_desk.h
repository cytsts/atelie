// SPDX-License-Identifier: MIT
// A vista de uma cena 2D, só as contas: a câmera de quem monta, o que se vê por ela, a peça sob o ponteiro, e levar, girar e enquadrar a escolhida. As
// imagens são postas pelo `Stage`, que é o do jogador; as mudanças passam pelos comandos de `Arrange`, e por isso se desfazem. Sem janela nem placa; todo
// ponto é contado do canto da vista, em pontos da tela. Guia em docs/montar-2d.md.
//     FlatDesk desk(arrange, "meu-jogo", "cenas/vila.cena.toml");
//     desk.resize(800, 600), desk.show();                     // a cada quadro: enche `stage.sprites.list`
//     desk.tap(at), desk.drag(held, from, at);                // escolhe, e leva a escolhida; um arrasto é um passo do desfazer
#pragma once
#include <array>
#include <chrono>
#include <functional>
#include <map>
#include <optional>
#include <string>
#include <vector>

#include "atelie/arrange.h"
#include "atelie/stage.h"

namespace atelie {
class FlatDesk {
public:
    static constexpr std::array<float, 25> Zooms{.03125f, .0625f, .125f, .1875f, .25f, .375f, .5f, .625f, .75f, .875f, 1, 1.25f, 1.5f, 2, 2.5f, 3, 4, 5, 6, 8, 12, 16, 24, 32, 48};

    FlatDesk(Arrange&, std::string folder, const std::string& file);
    FlatDesk(const FlatDesk&) = delete;
    FlatDesk& operator=(const FlatDesk&) = delete;

    Stage stage;                                            // o que a vista mostra; a câmera dele é a de quem monta
    int width = 0, height = 0;
    bool grid = false, named = true;                        // a grade por cima, que também aparece enquanto se leva uma peça; e as marcas de quem não tem imagem
    void resize(int w, int h) { width = w / 2 * 2, height = h / 2 * 2; }  // par, para o meio cair entre dois pontos, como na tela do jogo
    void show(const Scene* playing = nullptr);              // a cada quadro, antes de desenhar; com uma cena, mostra a que se joga

    // ---- a câmera. Até alguém mexer nela, é a do jogo, que aparece inteira ----
    void pan(Vec2 pixels), zoom(int by, Vec2 around);
    void look_at();                                         // enquadra a escolhida; sem nenhuma, a cena toda
    void look_as_game() { free = false; }
    std::array<Vec2, 2> game_frame() const;                 // o que a câmera do jogo mostra ao começar: dois cantos, na tela
    Vec2 on_screen(Vec2 scene) const { return stage.camera.to_screen(scene, {}, width, height); }
    Vec2 in_scene(Vec2 pixel) const { return stage.camera.to_scene(pixel, {}, width, height); }
    Vec3 spot(Vec2 pixel) const;                            // onde uma peça nova nasce: na grade

    // ---- o ponteiro ----
    bool tap(Vec2 at);                                      // escolhe a peça que se vê ali por cima, ou nenhuma; verdadeiro se a escolha mudou
    // A cada quadro. O que começa na escolhida a leva; no botão redondo, a gira; fora dela, ou com `move`, anda com a câmera. Com `loose`, sai da grade.
    bool drag(bool held, Vec2 from, Vec2 at, bool move = false, bool loose = false);  // verdadeiro quando a cena mudou
    void cancel();                                          // larga o arrasto, e a peça volta
    bool carrying() const { return mode == Moving || mode == Turning; }

    // ---- o que vai por cima ----
    using Corners = std::array<Vec2, 4>;
    struct Mark { std::string id, text, kind; Vec2 at; Rect box; };  // quem não tem imagem à vista: onde está, e o retângulo do nome, em que se clica
    const std::vector<Mark>& marks() const { return tags; }
    std::vector<Corners> outlines(const std::string& piece) const;  // os contornos do que se vê de uma peça, e o da área em que ela age
    std::optional<Vec2> knob() const;                       // o botão redondo que gira a escolhida; `pivot` é o lugar dela
    Vec2 pivot() const { return on_screen(place_of(arrange.chosen)); }
    struct Line { float at; bool upright, strong; };
    std::vector<Line> grid_lines() const;
    float unit = 1;                                         // quantos pontos da tela vale um da letra e das alças
    std::function<float(const std::string&)> wide;          // a largura de um nome, nessa unidade; sem ela, conta-se pelas letras

private:
    const Scene& seen() const { return carrying() ? moving : arrange.shown(); }
    Vec2 place_of(const std::string& piece) const { const Vec3 at = seen().place(piece).at; return {at.x, at.y}; }
    bool over_chosen(Vec2 at) const;
    void place_marks(const Scene&), rest_layers();
    bool opaque(const Sprite&, float u, float v);
    bool drop();

    Arrange& arrange;
    bool free = false;                                      // alguém já mexeu na câmera
    Vec2 eye;                                               // onde ela está, e quanto aproxima
    float near = 1;
    Camera2D game;                                          // a do jogo, na janela dele
    Scene moving;                                           // a cena com a peça no lugar em que o arrasto a deixou, enquanto ele não acaba
    enum { Idle, Panning, Moving, Turning, Ignored } mode = Idle;
    std::string carried;                                    // a que o arrasto leva
    bool moved = false;
    Vec2 last;
    std::array<double, 3> at_before{}, turn_before{};
    std::vector<Mark> tags;
    std::vector<std::string> of_project;                    // as queixas do projeto.toml, lido uma vez só
    size_t reviewed = size_t(-2);                           // de que mudança da cena são as outras queixas
    std::chrono::steady_clock::time_point looked = std::chrono::steady_clock::now();  // quando se olharam os arquivos no disco
    std::map<int, Pixels> opened;                           // as imagens em que já se clicou: é preciso saber onde elas são transparentes
};
}  // namespace atelie
