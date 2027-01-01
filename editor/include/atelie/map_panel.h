// SPDX-License-Identifier: MIT
// O painel Mapa da janela do editor: abre um .mapa.toml com a folha dele, desenha os azulejos na placa de vídeo, dentro do painel, e por cima a
// grade e a coluna de escolhas. As contas de pintar estão em `map_desk.h`; aqui só se liga o que ela diz ao desenho, ao mouse e às teclas.
// Guia em docs/montar-2d.md.
#pragma once
#include <filesystem>
#include <memory>
#include <optional>
#include <string>

#include "atelie/brush.h"
#include "atelie/keyboard.h"
#include "atelie/map_desk.h"
#include "atelie/sprite_renderer.h"

namespace atelie {
class MapPanel {
public:
    std::filesystem::path path;                             // o mapa que se abre e se grava; vazio, o painel só diz como abrir um
    std::unique_ptr<MapDesk> desk;                          // nulo sem mapa
    bool open(Renderer*, Queue*, std::string& why);         // falso, com o motivo, se o mapa ou a folha não abrem
    void close();
    void add_shaders(), remove_shaders(), add_pipelines(), remove_pipelines();

    void place(Rect body, float scale);                     // a cada quadro, antes do resto: o miolo do painel, na unidade do pincel, e quantos pontos ela vale
    const MapDesk::Tray& tray() const { return side; }
    Rect canvas_pixels() const { return canvas; }           // onde o mapa aparece, em pontos da janela
    std::optional<Vec2> on_canvas(Vec2 window_point) const;  // o mesmo ponto, contado do canto do mapa; vazio fora dele

    void tap(Vec2 window_point);
    void drag(bool held, Vec2 from, Vec2 at, bool move);    // só o arrasto que começou no mapa
    void keys(const Keyboard&, float seconds, std::optional<Vec2> pointer);  // as teclas do painel e a roda; sem ponteiro, aproxima pelo meio
    void undo(), redo(), save(), cancel();

    void draw(Cmd*, int frame, int width, int height);      // os azulejos, com a tela da janela já presa; antes do pincel
    void paint(Brush&, std::optional<Vec2> pointer) const;  // a grade, o lugar sob o ponteiro, as letras e os botões

private:
    std::string on_disk;                                    // o arquivo como foi lido, ou gravado por último: é por ele que se sabe se outro o mudou
    void paint_tray(Brush&) const;
    SpriteRenderer map_on_gpu, tray_on_gpu;                 // cada um desenha uma vez por quadro
    Sprites tiles, choices;
    MapDesk::Tray side;
    Rect body, canvas, column;                              // o painel na unidade do pincel; o mapa e a coluna, em pontos da janela
    float scale = 1;
};
}  // namespace atelie
