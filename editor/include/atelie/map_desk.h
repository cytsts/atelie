// SPDX-License-Identifier: MIT
// Pintar um mapa de azulejos com o ponteiro: o pincel, a borracha e o balde, a camada em que se pinta, a grade, a câmera e a coluna de escolhas ao
// lado. Tudo o que muda o mapa passa pelos comandos do núcleo, e por isso se desfaz; trocar de camada e ligar a grade não vão para o arquivo, e
// também são passos. Aqui não há janela nem placa de vídeo: entra onde o ponteiro está, sai o mapa. Guia em docs/montar-2d.md.
//     MapDesk desk(map, 96);                              // o mapa, e quantos azulejos a folha tem
//     desk.resize(800, 600);                              // a tela, em pontos; todo lugar dela se conta do canto de cima
//     desk.tap({40, 40});                                 // um clique pinta, apaga ou preenche
//     desk.drag(held, from, at);                          // a cada quadro; o arrasto inteiro é um passo só
//     desk.choose_layer("cima"), desk.set_grid(false), desk.undo(), desk.redo();
#pragma once
#include <array>
#include <optional>
#include <string>
#include <unordered_set>
#include <vector>

#include "atelie/dock.h"
#include "atelie/tilemap_commands.h"

namespace atelie {
class MapDesk {
public:
    enum Tool { Pencil, Eraser, Bucket };
    struct Ink { std::string terrain; int tile = 0; bool operator==(const Ink&) const = default; };  // com terreno, o número não conta
    using Spot = std::array<int, 2>;                        // um lugar do mapa: x e y
    struct Line { bool upright; float at; bool strong; };   // uma linha da grade, em pontos da tela; a forte é de 16 em 16 lugares
    static constexpr std::array<float, 12> Zooms{.125f, .25f, .5f, 1, 2, 3, 4, 6, 8, 12, 16, 24};

    explicit MapDesk(TileMap map = {}, int tiles_on_sheet = 0);
    const TileMap& map() const { return editor.map(); }     // o que se grava
    const TileMap& shown() const { return stroke ? stroke->map : editor.map(); }  // com o traço que ainda não foi solto
    const std::string& layer() const { return choice.layer; }  // onde se pinta; vazio se o mapa não tem camada
    bool grid() const { return choice.grid; }
    std::string label(const std::string& layer) const;      // o nome dela; sem nome, o número fixo
    Tool tool = Pencil;
    Ink ink;
    std::string notice;                                     // o último aviso a quem usa

    // ---- cada um é um passo do desfazer, se mudou alguma coisa; falso se não mudou ----
    bool choose_layer(const std::string& id);
    bool step_layer(int up);                                // a de cima ou a de baixo, na ordem em que aparecem
    bool show_layer(const std::string& id, bool visible);
    bool add_layer();                                       // por cima de todas, já escolhida, com nome e número que nenhuma outra tem
    bool set_grid(bool on);
    bool undo(), redo();                                    // com um traço pela metade, ele é largado antes
    size_t undoable() const { return now; }
    size_t redoable() const { return steps.size() - now; }

    // ---- o ponteiro, em pontos da tela ----
    bool tap(Vec2 at);                                      // verdadeiro se o mapa mudou
    // A cada quadro, com o arrasto como vem de `Actions::drag`. Com `move`, no começo, anda com a vista em vez de pintar. Verdadeiro quando o traço
    // foi solto e mudou o mapa.
    bool drag(bool held, Vec2 from, Vec2 at, bool move = false);
    void cancel();                                          // larga o traço: nada dele fica, e o resto do arrasto não conta
    std::optional<Spot> spot_at(Vec2 at) const;             // vazio fora da tela, ou fora do alcance do mapa

    // ---- a vista ----
    Camera2D camera;
    int width = 0, height = 0;
    void resize(int width, int height);                     // na primeira vez, enquadra o mapa
    void zoom(int steps, Vec2 around);                      // positivo aproxima; o ponto `around` fica onde está
    void pan(Vec2 points);                                  // em pontos da tela
    void look_at_all();
    std::vector<Line> grid_lines() const;                   // as que aparecem; de longe, só as de 16 em 16, e nenhuma se nem essas couberem

    // ---- a coluna de escolhas, na unidade do pincel: as ferramentas, as camadas, os terrenos e os azulejos da folha ----
    struct Tray {
        struct Row { Rect box, eye; std::string id; };      // `eye`, só nas camadas: esconde e mostra
        struct Tile { Rect box; int tile; };
        Rect all, canvas;                                   // a coluna, e o que sobra do painel para o mapa
        std::array<Rect, 4> tools;                          // pincel, borracha, balde e grade
        std::vector<Row> layers, lands;                     // a camada da frente vem primeiro; o que não cabe não se mostra nem se clica
        std::vector<Tile> tiles;
        Rect add;                                           // a camada nova
        float layers_title = 0, lands_title = 0, tiles_title = 0;  // onde fica cada título; zero se não há
    };
    Tray tray(Rect panel) const;
    bool tap_tray(const Tray&, float x, float y);           // verdadeiro se ali havia o que clicar
    void roll(const Tray&, float x, float y, int down);     // a roda do mouse em cima de uma das listas; fora da coluna, nada

private:
    struct Choice { std::string layer; bool grid = true; bool operator==(const Choice&) const = default; };
    struct Step { Choice before, after; bool on_map; };     // `on_map`: há um passo do núcleo junto
    struct Stroke { TileMap map; std::vector<Spot> spots; std::unordered_set<uint64_t> seen; std::optional<Spot> last; };
    bool act(const std::vector<std::string>& lines, Choice after);
    bool ready();                                           // há uma camada à vista onde pintar; se não, diz por quê
    bool fill(Vec2 at), finish();
    void begin(), reach(Vec2 at), put(Spot);
    std::string line(const char* command, Spot) const;
    std::vector<std::string> by_order() const;              // as camadas, a da frente primeiro

    MapEditor editor;
    Choice choice;
    std::vector<Step> steps;
    size_t now = 0;
    std::optional<Stroke> stroke;
    bool ignoring = false, moving = false;
    Vec2 was;
    int on_sheet = 0;
    size_t first_layer = 0, first_land = 0, first_tile = 0;  // o que a roda já passou em cada lista; nos azulejos, em fileiras
};
}  // namespace atelie
