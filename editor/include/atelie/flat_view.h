// SPDX-License-Identifier: MIT
// A cena 2D no painel Vista: liga as contas de `FlatDesk` ao mouse, às teclas e à placa de vídeo, e pinta por cima a câmera do jogo, a grade, as marcas e a
// escolhida. Todo ponto que entra vem em pontos da janela. Guia em docs/montar-2d.md.
#pragma once
#include <memory>
#include <optional>
#include <string>

#include "atelie/brush.h"
#include "atelie/flat_desk.h"
#include "atelie/keyboard.h"
#include "atelie/sprite_renderer.h"

namespace atelie {
class FlatView {
public:
    std::unique_ptr<FlatDesk> desk;                         // nulo: a cena aberta é 3D
    void open(Renderer* r, Queue* q) { on_gpu.open(r, q); }
    void close() { on_gpu.close(); }
    void add_shaders() { on_gpu.add_shaders(); }
    void remove_shaders() { on_gpu.remove_shaders(); }
    void add_pipelines() { on_gpu.add_pipelines(); }
    void remove_pipelines() { on_gpu.remove_pipelines(); }
    void start(Arrange& arrange, const std::string& folder, const std::string& file) { desk = std::make_unique<FlatDesk>(arrange, folder, file); }

    void show(Rect body, Brush&, const Scene* playing);     // a cada quadro, fora do desenho: monta a vista no miolo do painel, e leva à placa as imagens que faltam
    std::optional<Vec2> on_canvas(Vec2 window_point) const { return canvas.has(window_point.x, window_point.y) ? std::optional(Vec2{window_point.x - canvas.x, window_point.y - canvas.y}) : std::nullopt; }
    Rect canvas_pixels() const { return canvas; }
    bool tap(Vec2 at) { const auto p = on_canvas(at); return p && desk->tap(*p); }
    bool drag(bool held, Vec2 from, Vec2 at, bool move, bool loose) { return desk->drag(held, {from.x - canvas.x, from.y - canvas.y}, {at.x - canvas.x, at.y - canvas.y}, move, loose); }
    void pull(bool held, std::optional<Vec2> pointer);      // o botão do meio, que anda com a câmera sem tirar o teclado de quem o tem
    std::string create(Arrange&, size_t offer, Vec2 at) const;
    void keys(const Keyboard&, float seconds, std::optional<Vec2> pointer);  // a roda e as teclas que andam com a câmera
    void draw(Cmd*, int frame, int width, int height);      // com a tela da janela já presa, antes do pincel
    void paint(Brush&, const Arrange&, bool playing, bool placing) const;

private:
    SpriteRenderer on_gpu;
    Rect canvas;                                            // em pontos da janela
    float scale = 1;
    std::optional<Vec2> pulled;                             // onde o ponteiro estava, com o botão do meio apertado
};
}  // namespace atelie
