// SPDX-License-Identifier: MIT
// Pintar um mapa de azulejos com o ponteiro: o pincel, a borracha e o balde, a camada em que se pinta, a grade, a câmera e a coluna de escolhas ao
// lado. Tudo o que muda o mapa passa pelos comandos do núcleo, e por isso se desfaz; trocar de camada e ligar a grade não vão para o arquivo, e
// também são passos. Em outras três páginas da coluna se pinta o que o jogo entende: o que cada azulejo faz, as regiões, e as passagens, o tamanho
// e a árvore dos mapas. Aqui não há janela nem placa de vídeo: entra onde o ponteiro está, sai o mapa. Guia em docs/montar-2d.md.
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
#include "atelie/map_tree.h"
#include "atelie/tilemap_commands.h"

namespace atelie {
class MapDesk {
public:
    enum Tool { Pencil, Eraser, Bucket };
    enum Page { Tiles, Rules, Zones, Maps };                // o que se pinta: os azulejos, o que eles fazem, as regiões, ou as passagens e a árvore
    enum Trait { Wall, Up, Right, Down, Left, Harm, Counter, Ladder, Mark };  // o que se põe num azulejo, na página Rules; de Up a Left, um lado que se fecha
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
    bool set_rule(const Ink& on);                           // põe `trait` no azulejo ou no terreno, ou tira, se já estava; com a borracha, tira tudo dele
    bool add_zone();                                        // já escolhida
    bool deepen();                                          // a camada escolhida passa à profundidade seguinte: 1, 0.75, 0.5, 0.25, 0
    bool loop(bool across);                                 // liga e desliga a volta, para os lados ou para cima e para baixo; sem tamanho, vale o do que foi pintado
    bool arrive(const std::string& file, Spot at);          // a passagem escolhida leva a este lugar; sem arquivo, é neste mapa
    bool hang(const std::string& file);                     // este mapa fica dentro de outro na árvore; dentro dele mesmo, fica solto
    bool undo(), redo();                                    // com um traço pela metade, ele é largado antes
    bool changed() const;                                   // se há o que gravar; a camada escolhida e a grade não contam, e desfazer até o que foi gravado também não
    void kept();                                            // acabou de ser gravado
    const std::string& trouble() const { return wrong; }    // o que está errado na árvore dos mapas, numa linha só; vazio se nada
    size_t undoable() const { return now; }
    size_t redoable() const { return steps.size() - now; }

    // ---- o que está escolhido nas outras páginas; nada disto é passo ----
    Page page() const { return open; }
    void turn_to(Page);
    Trait trait = Wall;
    int harm = 10;                                          // o dano que `Harm` põe, e a palavra de `Mark`
    std::string mark;
    int zone = 0;                                           // 0 se não há nenhuma
    std::string passage;                                    // vazio se nenhuma está escolhida
    bool framing = false;                                   // o próximo retângulo diz o tamanho do mapa
    bool hanging = false;                                   // o próximo clique na árvore diz dentro de quem este mapa fica
    bool arriving = false;                                  // o próximo clique num mapa, este ou outro, diz onde a passagem chega: quem o atende é o painel
    void belongs(const std::string& file, MapTree tree);    // que arquivo este mapa é, a partir da pasta do projeto, e os outros que há nela
    std::string wanted;                                     // o mapa da árvore em que se clicou, para o painel abrir
    void drop();                                            // desiste do traço, do campo aberto e do que esperava um clique

    // ---- os campos de escrever: o dano, a marca, e o nome e os encontros da região ----
    std::string writing, written;                           // qual está aberto, e o que já se escreveu nele; vazio se nenhum
    std::string field_text(const std::string& id) const;
    void open_field(const std::string& id);
    void letters(const std::string& utf8);                  // o 8 apaga a última letra
    bool enter();                                           // falso se não serve: o campo fica aberto, e o aviso diz por quê

    // ---- o ponteiro, em pontos da tela ----
    bool tap(Vec2 at);                                      // verdadeiro se o mapa mudou
    // A cada quadro, com o arrasto como vem de `Actions::drag`. Com `move`, no começo, anda com a vista em vez de pintar. Verdadeiro quando o traço
    // foi solto e mudou o mapa.
    bool drag(bool held, Vec2 from, Vec2 at, bool move = false);
    bool expecting = false;                                 // o próximo clique é a chegada de uma passagem, deste mapa ou de outro: o arrasto, que é o clique de mouse tremido, não cria nada
    std::optional<Vec2> pointed;                            // onde esse arrasto apertou, depois de solto: o painel o atende como clique
    void cancel();                                          // larga o traço: nada dele fica, e o resto do arrasto não conta
    std::optional<Spot> spot_at(Vec2 at) const;             // vazio fora da tela, ou fora do alcance do mapa

    // ---- a vista ----
    Camera2D camera;
    int width = 0, height = 0;
    void resize(int width, int height);                     // na primeira vez, enquadra o mapa
    void zoom(int steps, Vec2 around);                      // positivo aproxima; o ponto `around` fica onde está
    void pan(Vec2 points);                                  // em pontos da tela
    void look_at_all();
    Layer sight() const;                                    // com que paralaxe se vê aquilo em que se pinta: a da camada escolhida, ou a do mundo
    struct Sign {                                           // o que se desenha por cima do mapa, nas páginas que não são a dos azulejos
        enum Kind : uint8_t { Rule, Zone, Door, Size, Box } kind;  // `Box` é o retângulo que se está arrastando
        Cells cells;
        TileRules rules;
        int zone = 0;
        std::string text;
        bool chosen = false;
    };
    std::vector<Sign> signs() const;                        // só os que aparecem
    Rect on_screen(const Cells&) const;                     // em pontos da tela, cortado na beira dela
    std::vector<Line> grid_lines() const;                   // as que aparecem; de longe, só as de 16 em 16, e nenhuma se nem essas couberem

    // ---- a coluna de escolhas, na unidade do pincel: as ferramentas, as camadas, os terrenos e os azulejos da folha ----
    struct Tray {
        struct Row { Rect box, eye; std::string id; int depth = 0; };  // `eye`, só nas camadas: esconde e mostra; `depth`, só nos mapas
        struct Title { float y; std::string text; int list; };  // `list`: qual das listas está embaixo dele, para a roda
        struct Tile { Rect box; int tile; };
        Rect all, canvas;                                   // a coluna, e o que sobra do painel para o mapa
        std::array<Rect, 4> pages;                          // na ordem de `Page`
        std::array<Rect, 4> tools;                          // pincel, borracha, balde e grade
        std::vector<Row> layers, lands, zones, doors, files;  // a camada da frente vem primeiro; o que não cabe não se mostra nem se clica
        std::vector<Row> buttons, fields;                   // os outros botões, com `caption` e `lit`, e os campos, com `field_text`
        std::vector<Tile> tiles;
        Rect add;                                           // a camada nova, ou a região nova
        std::vector<Title> titles;
    };
    std::string caption(const std::string& button) const;
    bool lit(const std::string& button) const;
    Tray tray(Rect panel) const;
    bool tap_tray(const Tray&, float x, float y);           // verdadeiro se ali havia o que clicar
    void roll(const Tray&, float x, float y, int down);     // a roda do mouse em cima de uma das listas; fora da coluna, nada

private:
    struct Choice { std::string layer; bool grid = true; bool operator==(const Choice&) const = default; };
    struct Step { Choice before, after; bool on_map; };     // `on_map`: há um passo do núcleo junto
    struct Stroke { TileMap map; std::vector<Spot> spots; std::unordered_set<uint64_t> seen; std::optional<Spot> last; };
    bool act(const std::vector<std::string>& lines, Choice after);
    bool press(const std::string& button), choose_file(const std::string& file);
    void settle();                                          // depois de mudar o mapa: o que estava escolhido e não há mais é largado, e a árvore se acerta
    std::optional<Ink> under(Vec2 at) const;                // o azulejo da frente, ou o terreno dele
    bool once(Vec2 at);                                     // o que se faz com um clique só: o balde e as regras
    bool boxed();                                           // soltou o retângulo: o tamanho, uma passagem nova, ou a que estava ali
    Cells visible(const Layer&) const;
    void add_doors(std::vector<Sign>&, const Cells& see, float side) const;
    bool ready();                                           // há uma camada à vista onde pintar; se não, diz por quê
    bool fill(Vec2 at), finish();
    void begin(), reach(Vec2 at), put(Spot);
    std::string line(const char* command, Spot) const;
    std::vector<std::string> by_order() const;              // as camadas, a da frente primeiro

    MapEditor editor;
    std::string file, wrong;
    MapTree tree;                                           // o que muda neste mapa aparece nela na hora
    Choice choice;
    std::vector<Step> steps;
    size_t now = 0, saved = 0;                              // `saved`: em que passo foi gravado; Lost, num que já não há
    static constexpr size_t Lost = size_t(-1);
    std::optional<Stroke> stroke;
    Page open = Tiles;
    std::optional<Cells> box;
    Spot box_from{};
    bool ignoring = false, moving = false;
    Vec2 was;
    std::optional<Vec2> shaky;                              // onde apertou o arrasto que vale como clique, enquanto não é solto
    int on_sheet = 0;
    enum List { OfLayers, OfLands, OfTiles, OfZones, OfDoors, OfFiles, Lists };
    std::array<size_t, Lists> first{};                      // o que a roda já passou em cada lista; nos azulejos, em fileiras
};
}  // namespace atelie
