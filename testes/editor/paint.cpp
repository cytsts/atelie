// SPDX-License-Identifier: MIT
// Pintar o mapa de azulejos, sem janela nem placa de vídeo: o traço inteiro é um passo só, o balde, as camadas, a grade, a vista e a coluna de
// escolhas, tudo com desfazer. E quem recebe o teclado quando há mais de um painel com teclas.
#include <algorithm>
#include <cmath>
#include <cstdio>

#include "atelie/focus.h"
#include "atelie/map_desk.h"

using namespace atelie;
static int errors = 0, done = 0;
static void check(bool ok, const std::string& what) { done++; if (!ok) errors++, printf("ERRO: %s\n", what.c_str()); }

// Uma fase pequena: água em 20 × 10 lugares, e por cima uma camada vazia com grama, de borda que se acerta, e pedra, de um azulejo só.
static TileMap pond() {
    MapEditor e;
    const Answer a = e.run({"folha colunas=16", "terreno numero=\"grama\" regra=\"vizinhos\" primeiro=1", "terreno numero=\"pedra\" regra=\"um\" primeiro=60",
                            "camada numero=\"agua\" nome=\"Água\" ordem=0", "camada numero=\"chao\" nome=\"Chão\" ordem=1", "pintar camada=\"agua\" em=[0, 0] ate=[19, 9] azulejo=0"});
    check(a.ok, "o mapa de prova se monta: " + a.said);
    return e.map();
}
static MapDesk desk() { MapDesk d(pond(), 96); d.resize(800, 600); return d; }
static Vec2 over(const MapDesk& d, int x, int y) { return d.camera.to_screen({float(x) * 16 + 8, float(y) * 16 + 8}, Layer{}, d.width, d.height); }
static void carry(MapDesk& d, Vec2 from, Vec2 to, int steps = 1) { for (int i = 0; i <= steps; i++) d.drag(true, from, {from.x + (to.x - from.x) * float(i) / float(steps), from.y + (to.y - from.y) * float(i) / float(steps)}); }
static int at(const MapDesk& d, const char* layer, int x, int y) { return d.shown().layers.at(layer).at(x, y); }
static size_t count(const TileMap& m, const char* layer) { size_t n = 0; for (const auto& [key, c] : m.layers.at(layer).chunks()) n += size_t(c.used); return n; }

static void strokes() {
    MapDesk d = desk();
    const std::string start = d.map().write();
    check(d.layer() == "chao" && d.ink.terrain == "grama" && d.tool == MapDesk::Pencil && d.grid(), "abre pintando na camada da frente, com o primeiro terreno e a grade ligada");
    const auto s = d.spot_at(over(d, 3, 4));
    check(s && *s == MapDesk::Spot{3, 4} && !d.spot_at({-1, 5}) && !d.spot_at({800, 5}), "o ponto da tela vira o lugar do mapa, e fora da tela não há lugar");
    check(d.tap(over(d, 2, 2)) && at(d, "chao", 2, 2) == 1 && d.undoable() == 1, "um clique pinta um lugar, e é um passo");

    // O arrasto rápido, do canto ao outro em dois quadros: sem buraco, ligado pelos lados, com a borda certa, e um passo só.
    carry(d, over(d, 5, 1), over(d, 11, 5));
    check(d.undoable() == 1 && count(d.shown(), "chao") == 12 && count(d.map(), "chao") == 1, "no meio do arrasto o traço já aparece, e ainda não é do mapa nem é passo");
    TileMap same = d.map();
    bool joined = true;
    for (int x = 5, y = 1; x != 11 || y != 5;) {            // anda pelo que foi pintado: sempre há um vizinho de lado, à direita ou embaixo
        same.paint_terrain("chao", {x, y, x, y}, "grama");
        if (at(d, "chao", x + 1, y) != NoTile) x++; else if (at(d, "chao", x, y + 1) != NoTile) y++; else { joined = false; break; }
    }
    same.paint_terrain("chao", {11, 5, 11, 5}, "grama");
    check(joined && d.shown() == same, "o traço não tem buraco, e a borda é a de quem pinta lugar por lugar");
    const TileMap seen = d.shown();
    check(d.drag(false, {}, {}) && d.undoable() == 2 && d.map() == seen, "solto, o traço inteiro é um passo só, e fica como se via");
    check(d.undo() && count(d.map(), "chao") == 1 && d.undo() && d.map().write() == start && !d.undo(), "desfeitos os dois, o arquivo volta igual ao do começo");
    check(d.redo() && d.redo() && d.map() == seen && !d.redo(), "refeitos, igual ao do fim");

    check(!d.tap(over(d, 2, 2)) && d.undoable() == 2, "pintar o que já está pintado não é passo");
    d.tool = MapDesk::Eraser;
    carry(d, over(d, 5, 1), over(d, 11, 5)), d.drag(false, {}, {});
    check(count(d.map(), "chao") == 1 && d.undoable() == 3 && at(d, "agua", 5, 1) == 0, "a borracha tira o mesmo traço, só da camada escolhida, num passo");

    // Largar no meio: nada fica, e o resto do arrasto não conta.
    const std::string before = d.map().write();
    d.tool = MapDesk::Pencil, d.ink = {"", 83};
    carry(d, over(d, 1, 8), over(d, 6, 8));
    check(at(d, "chao", 6, 8) == 83, "azulejo solto se pinta pelo número");
    d.cancel(), carry(d, over(d, 1, 8), over(d, 9, 8));
    check(!d.drag(false, {}, {}) && d.map().write() == before && d.undoable() == 3, "largado com Esc, o traço some inteiro, e continuar o arrasto não pinta");
    carry(d, over(d, 1, 8), over(d, 6, 8)), d.undo();
    check(!d.drag(false, {}, {}) && d.undoable() == 2 && count(d.map(), "chao") == 12, "desfazer no meio do traço o larga e desfaz o passo de antes");
    d.redo();

    // Sair da tela e voltar por outro lugar não risca o caminho entre os dois.
    carry(d, over(d, 1, 8), {-50, 300}, 1);
    d.drag(true, over(d, 1, 8), over(d, 12, 8)), d.drag(false, {}, {});
    check(at(d, "chao", 1, 8) == 83 && at(d, "chao", 12, 8) == 83 && at(d, "chao", 6, 8) == NoTile, "quem sai da tela volta a pintar de onde entra");
}
static void bucket() {
    MapDesk d = desk();
    d.tool = MapDesk::Bucket, d.ink = {"pedra", 0};
    check(d.tap(over(d, 4, 4)) && count(d.map(), "chao") == 200 && d.undoable() == 1, "o balde enche a camada vazia até a beira do mapa, num passo");
    d.choose_layer("agua"), d.ink = {"", 7};
    carry(d, over(d, 4, 4), over(d, 8, 4)), d.drag(false, {}, {});
    check(at(d, "agua", 0, 0) == 7 && at(d, "agua", 19, 9) == 7 && d.undoable() == 3, "arrastado, o balde enche uma vez só, de onde começou");
    check(!d.tap(over(d, 40, 4)) && d.undoable() == 3, "fora do mapa ele não enche nada");
    check(d.undo() && d.undo() && d.undo() && d.map() == pond(), "e tudo se desfaz");
}
static void layers_and_grid() {
    MapDesk d = desk();
    check(d.choose_layer("agua") && d.layer() == "agua" && d.undoable() == 1 && !d.choose_layer("agua") && !d.choose_layer("nenhuma") && d.undoable() == 1, "trocar de camada é um passo; escolher a mesma, ou uma que não há, não");
    check(d.set_grid(false) && !d.grid() && !d.set_grid(false) && d.undoable() == 2, "desligar a grade também é um passo");
    d.ink = {"", 9}, d.tap(over(d, 0, 0));
    check(at(d, "agua", 0, 0) == 9 && count(d.map(), "chao") == 0, "pinta-se na camada escolhida");
    check(d.add_layer() && d.layer() == "camada-1" && d.map().layers.at("camada-1").order == 2 && d.map().layers.at("camada-1").name == "Camada 1" && d.undoable() == 4, "a camada nova nasce por cima e já escolhida, num passo");
    check(d.add_layer() && d.layer() == "camada-2", "e a seguinte tem outro número");
    check(d.step_layer(-1) && d.layer() == "camada-1" && d.step_layer(1) && !d.step_layer(1) && d.layer() == "camada-2", "sobe e desce de camada, e para na última");
    const size_t had = d.undoable();
    check(d.show_layer("camada-2", false) && !d.map().layers.at("camada-2").visible && d.undoable() == had + 1, "esconder é um passo, e vai para o mapa");
    check(!d.tap(over(d, 1, 1)) && d.undoable() == had + 1 && d.notice.find("escondida") != std::string::npos, "em camada escondida não se pinta, e o aviso diz por quê");
    while (d.undo()) check(d.map().layers.contains(d.layer()), "ao desfazer, a camada escolhida sempre existe");
    check(d.map() == pond() && d.layer() == "chao" && d.grid(), "desfeito tudo: o mapa, a camada escolhida e a grade voltam ao começo");
    while (d.redo()) {}
    check(d.layer() == "camada-2" && !d.grid() && at(d, "agua", 0, 0) == 9 && !d.map().layers.at("camada-2").visible, "e, refeito, tudo volta ao fim");

    MapDesk none{TileMap{}};
    none.resize(400, 300);
    check(!none.tap({10, 10}) && !none.notice.empty() && none.add_layer() && none.tap({10, 10}), "mapa sem camada diz que falta uma, e depois de criada se pinta");
}
static void view() {
    MapDesk d = desk();
    check(d.camera.zoom == 2 && d.camera.at.x == 160 && d.camera.at.y == 80, "ao abrir, o mapa todo cabe na tela, no zoom inteiro maior que dá");
    const Vec2 p = over(d, 3, 4);
    for (const int by : {1, 1, -1, -1, -1, 1}) {
        d.zoom(by, p);
        const Vec2 q = over(d, 3, 4);
        check(std::fabs(q.x - p.x) <= 1.5f && std::fabs(q.y - p.y) <= 1.5f, "aproximar deixa no lugar o que está sob o ponteiro");
    }
    d.zoom(-100, p), check(d.camera.zoom == MapDesk::Zooms.front(), "o zoom para no menor"), d.zoom(100, p), check(d.camera.zoom == MapDesk::Zooms.back(), "e no maior");
    d.look_at_all();
    const Vec2 was = over(d, 0, 0);
    d.drag(true, {100, 100}, {130, 90}, true), d.drag(true, {100, 100}, {160, 80}, true);
    const Vec2 now = over(d, 0, 0);
    check(now.x == was.x + 60 && now.y == was.y - 20 && !d.drag(false, {}, {}) && !d.undoable(), "arrastar a vista leva o mapa junto do ponteiro, e não pinta nem é passo");

    d.look_at_all();
    int upright = 0, lying = 0, strong = 0;
    bool on_edge = true;
    for (const MapDesk::Line& l : d.grid_lines()) {
        (l.upright ? upright : lying)++, strong += l.strong;
        const auto a = d.spot_at({l.upright ? l.at - 1 : 1, l.upright ? 1 : l.at - 1}), b = d.spot_at({l.upright ? l.at : 1, l.upright ? 1 : l.at});
        if (a && b) on_edge &= (*a)[l.upright ? 0 : 1] + 1 == (*b)[l.upright ? 0 : 1];
    }
    check(on_edge && upright == 25 && lying == 19 && strong == 3, "cada linha da grade cai entre dois azulejos, uma por lugar, mais forte de 16 em 16");
    d.camera.zoom = .25f;
    check(!d.grid_lines().empty() && d.grid_lines()[0].strong && d.grid_lines()[1].at - d.grid_lines()[0].at == 64, "de longe, ficam só as de 16 em 16");
}
static void column() {
    MapDesk d = desk();
    const Rect panel{100, 40, 1000, 800};
    const auto middle = [](Rect r) { return Vec2{r.x + r.w / 2, r.y + r.h / 2}; };
    const auto click = [&](Rect r) { const Vec2 p = middle(r); return d.tap_tray(d.tray(panel), p.x, p.y); };
    MapDesk::Tray t = d.tray(panel);
    check(t.canvas.x == t.all.x + t.all.w && t.canvas.x + t.canvas.w == 1100 && t.layers.size() == 2 && t.layers[0].id == "chao" && t.lands.size() == 2 && t.tiles.size() == 96, "a coluna mostra as camadas, a da frente em cima, os terrenos e a folha toda, e o resto é do mapa");
    check(click(t.tools[1]) && d.tool == MapDesk::Eraser && click(t.tiles[83].box) && d.ink == MapDesk::Ink{"", 83} && d.tool == MapDesk::Pencil, "clicar num azulejo o escolhe, e larga a borracha");
    check(click(t.tools[2]) && click(t.lands[1].box) && d.ink.terrain == "pedra" && d.tool == MapDesk::Bucket, "clicar num terreno o escolhe, e o balde continua na mão");
    check(click(t.tools[3]) && !d.grid() && click({t.layers[1].box.x, t.layers[1].box.y, 20, 20}) && d.layer() == "agua" && click(t.layers[0].eye) && !d.map().layers.at("chao").visible && d.layer() == "agua" && click(t.add) && d.undoable() == 4, "a grade, a camada, o olho e a camada nova são quatro passos");
    check(!d.tap_tray(t, t.all.x + 1, t.all.y + 1), "no vão da coluna não há o que clicar");
    t = d.tray(panel), d.undo();
    bool held = t.layers[0].id == "camada-1" && !d.map().layers.contains("camada-1");
    try { const Vec2 eye = middle(t.layers[0].eye), name = middle(t.layers[0].box); held &= !d.tap_tray(t, eye.x, eye.y) && !d.tap_tray(t, name.x, name.y); } catch (...) { held = false; }
    check(held && d.undoable() == 3, "o clique na camada que o desfazer acabou de tirar não faz nada");

    // Uma folha maior que a coluna, com a roda.
    MapDesk big(pond(), 2000);
    t = big.tray(panel);
    const Vec2 on = middle(t.tiles[0].box);
    big.roll(t, on.x, on.y, 1);
    check(t.tiles.size() < 2000 && big.tray(panel).tiles[0].tile == 8, "a roda passa uma fileira de azulejos");
    big.roll(big.tray(panel), panel.x - 20, on.y, 1), big.roll(big.tray(panel), t.canvas.x + 20, on.y, 1);
    check(big.tray(panel).tiles[0].tile == 8, "com o ponteiro em outro painel, na mesma altura, a roda não passa a lista");
    for (int i = 0; i < 1000; i++) big.roll(big.tray(panel), on.x, on.y, 1);
    check(big.tray(panel).tiles.back().tile == 1999, "e para quando o último aparece");
    for (const Rect tiny : {Rect{0, 0, 160, 120}, Rect{0, 0, 30, 900}, Rect{0, 0, 900, 10}, Rect{}}) {
        t = big.tray(tiny);
        bool sound = t.canvas.w >= 0 && t.all.w + t.canvas.w == tiny.w;
        for (const auto& c : t.tiles) sound &= c.box.y + c.box.h <= tiny.h && c.box.x + c.box.w <= t.all.w;
        for (const auto& r : t.layers) sound &= r.box.y + r.box.h <= tiny.h;
        check(sound, "em painel pequeno, o que não cabe não aparece");
    }
}
// O que o jogo entende, pintado: cada gesto é um passo, e tudo se desfaz.
static void meaning() {
    MapDesk d = desk();
    const std::string start = d.map().write();
    const Rect panel{100, 40, 1000, 800};
    const auto press = [&](const std::string& id) {
        const MapDesk::Tray t = d.tray(panel);
        for (const auto* rows : {&t.buttons, &t.fields, &t.zones, &t.doors, &t.files, &t.lands}) for (const auto& r : *rows) if (r.id == id) return d.tap_tray(t, r.box.x + 5, r.box.y + 5);
        return false;
    };
    const auto add = [&] { const MapDesk::Tray t = d.tray(panel); d.tap_tray(t, t.add.x + 5, t.add.y + 5); };
    const auto turn_to = [&](MapDesk::Page p) { const Rect r = d.tray(panel).pages[size_t(p)]; return d.tap_tray(d.tray(panel), r.x + 5, r.y + 5) && d.page() == p; };
    const auto write = [&](const char* id, const char* text) { const bool opened = press(id); d.letters(std::string(d.written.size(), char(8)) + text); return opened && d.enter() && d.writing.empty(); };

    // As regras: o clique põe, outro clique tira. Num lugar do mapa, vale para o terreno que está nele; na folha, para o azulejo.
    d.tap(over(d, 2, 2));
    check(turn_to(MapDesk::Rules) && press("machuca") && write("dano", "25") && d.tap(over(d, 2, 2)) && d.map().terrains.at("grama").rules.harm == 25 && d.map().here(2, 2).harm == 25 && d.undoable() == 2, "um clique no mapa põe o dano no terreno que está ali, num passo");
    check(press("fecha-direita") && d.tap(over(d, 5, 5)) && d.map().rules.at(0).shut == 2 && !d.map().can_go(5, 5, 6, 5) && press("fecha-cima") && d.tap(over(d, 5, 5)) && d.map().rules.at(0).shut == 3, "no azulejo solto, fecha um lado e depois outro");
    check(d.tap(over(d, 5, 5)) && d.map().rules.at(0).shut == 2, "e o mesmo clique de novo abre");
    const MapDesk::Tray t = d.tray(panel);
    check(press("escada") && d.tap_tray(t, t.tiles[83].box.x + 5, t.tiles[83].box.y + 5) && d.map().rules.at(83).ladder && press("pedra") && d.map().terrains.at("pedra").rules.ladder, "clicar na folha ou no terreno também põe");
    check(press("marca") && !d.tap(over(d, 5, 5)) && !d.notice.empty() && write("palavra", "gêl\x08o") && d.mark == "gêo" && d.tap(over(d, 5, 5)) && d.map().here(5, 5).mark == "gêo", "a marca se escreve, com acento, e sem ela o aviso diz o que falta");
    check(press("machuca") && (press("dano"), d.letters("x"), !d.enter()) && d.writing == "dano" && d.harm == 25, "o que não é número não entra, e o campo fica aberto");
    size_t seen = 0;
    for (const auto& s : d.signs()) seen += s.kind == MapDesk::Sign::Rule;
    check(seen == 200, "o que cada lugar faz aparece por cima do mapa: " + std::to_string(seen));
    d.tool = MapDesk::Eraser;
    check(d.tap(over(d, 5, 5)) && !d.map().rules.contains(0), "a borracha tira tudo o que ele faz"), d.tool = MapDesk::Pencil;

    // As regiões: o pincel arrasta, o balde enche, e os nomes se escrevem.
    check(turn_to(MapDesk::Zones) && !d.tap(over(d, 1, 1)) && !d.notice.empty(), "sem região, o aviso diz para criar uma");
    add();
    check(d.zone == 1 && write("nome", "Mata \"velha\"") && write("encontros", "lobo,  lobo, morcego ,") && d.map().zones.at(1).encounters == Value::Texts{"lobo", "lobo", "morcego"} && d.map().zones.at(1).name == "Mata \"velha\"", "a região nova ganha nome e quem aparece nela");
    const size_t had = d.undoable();
    carry(d, over(d, 3, 0), over(d, 3, 9)), d.drag(false, {}, {});
    check(d.undoable() == had + 1 && d.map().zone_at(3, 5) == 1 && at(d, "agua", 3, 5) == 0, "o traço da região é um passo, e não mexe nos azulejos");
    add(), d.tool = MapDesk::Bucket;
    check(d.zone == 2 && d.tap(over(d, 10, 5)) && d.map().zone_at(19, 9) == 2 && d.map().zone_at(0, 0) == 0 && d.undoable() == had + 3, "o balde enche até a outra região");
    d.tool = MapDesk::Eraser;
    check(d.tap(over(d, 3, 5)) && d.map().zone_at(3, 5) == 0 && d.signs().size() == 10 * 2 - 1, "e a borracha tira"), d.tool = MapDesk::Pencil;

    // As passagens, o tamanho, a volta e a árvore.
    MapTree tree;
    tree.maps["casa.mapa.toml"].parent = "fase.mapa.toml", tree.maps["mundo.mapa.toml"] = {};
    d.belongs("fase.mapa.toml", tree);
    check(turn_to(MapDesk::Maps), "a página dos mapas");
    carry(d, over(d, 4, 0), over(d, 6, 0)), check(d.signs().size() == 1 && d.drag(false, {}, {}) && d.passage == "passagem-1" && d.map().passages.at("passagem-1").from == Cells{4, 0, 6, 0}, "arrastar cria uma passagem do tamanho do retângulo, já escolhida");
    check(press("chegada") && d.arriving && d.arrive("casa.mapa.toml", {5, 9}) && !d.arriving && press("olha") && d.map().passages.at("passagem-1") == Passage{{4, 0, 6, 0}, "casa.mapa.toml", 5, 9, 0}, "ela diz o mapa, o lugar e o lado");
    check(d.tap(over(d, 1, 9)) && d.passage == "passagem-2" && !d.tap(over(d, 5, 0)) && d.passage == "passagem-1", "um clique cria outra, e um clique na que já há a escolhe");
    d.tool = MapDesk::Eraser;
    check(d.tap(over(d, 1, 9)) && d.map().passages.size() == 1, "a borracha a tira"), d.tool = MapDesk::Pencil;
    check(press("casa.mapa.toml") && d.wanted == "casa.mapa.toml", "um clique na árvore pede para abrir o mapa");
    check(press("dentro") && press("casa.mapa.toml") && d.map().parent.empty() && !d.notice.empty(), "um mapa não fica dentro do que está dentro dele");
    check(press("dentro") && press("mundo.mapa.toml") && d.map().parent == "mundo.mapa.toml" && d.tray(panel).files[2].id == "casa.mapa.toml" && d.tray(panel).files[2].depth == 2, "e a árvore se acerta na hora");
    check(press("volta-x") && d.map().loops_x && !d.map().loops_y && d.map().area == Cells{0, 0, 19, 9}, "a volta, sem tamanho dito, vale para o que foi pintado");
    check(press("tamanho") && d.framing, "pede o tamanho");
    carry(d, over(d, 0, 0), over(d, 15, 9)), d.drag(false, {}, {});
    check(!d.framing && d.map().area == Cells{0, 0, 15, 9} && d.map().passages.size() == 1, "e o retângulo seguinte é o tamanho do mapa, e não uma passagem");

    // Com a volta, pinta-se em qualquer das vezes em que o mapa aparece. E a camada de fundo se pinta onde ela aparece.
    turn_to(MapDesk::Tiles), d.ink = {"", 50};
    check(d.tap(over(d, 17, 3)) && at(d, "chao", 1, 3) == 50 && at(d, "chao", 17, 3) == NoTile, "pintar na segunda volta pinta o lugar de verdade");
    check(press("fundo") && press("fundo") && d.map().layers.at("chao").parallax == std::array{.5, .5} && press("volta-x") == false, "a camada escolhida passa a andar a metade");
    d.camera.at = {100, 60};
    const Vec2 there = d.camera.to_screen({8 * 16 + 8, 2 * 16 + 8}, d.sight(), d.width, d.height);
    Sprites drawn;
    check(d.tap(there) && at(d, "chao", 8, 2) == 50 && show(d.map(), drawn, d.camera, d.width, d.height, 0) > 0, "no fundo, pinta-se o lugar que aparece sob o ponteiro");
    const int back = drawn.find_layer("chao");
    bool under = false;
    for (const Sprite& s : drawn.list) if (s.layer == back && s.at.x == 128 && s.at.y == 32) { const Vec2 p = d.camera.to_screen({136, 40}, drawn.layers[size_t(back)], d.width, d.height); under = std::fabs(p.x - there.x) < 1 && std::fabs(p.y - there.y) < 1; }
    check(under, "e é ali que o azulejo se desenha");

    const std::string end = d.map().write();
    while (d.undo()) {}
    check(d.map().write() == start && d.zone == 0 && d.passage.empty(), "desfeito tudo, o arquivo volta igual ao do começo, letra por letra");
    while (d.redo()) {}
    check(d.map().write() == end, "e, refeito, igual ao do fim");
}
// A coluna do começo do quadro, clicada depois de desfazer: o que ela ainda mostra, e não há mais, não se escolhe.
static void stale() {
    const Rect panel{100, 40, 1000, 800};
    const auto press = [](MapDesk& d, const MapDesk::Tray& t, const Rect& r) { return r.w > 0 && d.tap_tray(t, r.x + 5, r.y + 5); };
    MapDesk d = desk();
    d.turn_to(MapDesk::Zones);
    MapDesk::Tray t = d.tray(panel);
    press(d, t, t.add), t = d.tray(panel);
    check(d.zone == 1 && t.zones.size() == 1 && d.undo() && !press(d, t, t.zones[0].box) && d.zone == 0, "a região desfeita não se escolhe");
    d.turn_to(MapDesk::Maps), carry(d, over(d, 4, 0), over(d, 6, 0)), d.drag(false, {}, {}), t = d.tray(panel);
    const auto named = [&](const char* id) { return std::find_if(t.buttons.begin(), t.buttons.end(), [&](const auto& r) { return r.id == id; }); };
    const auto side = named("olha"), goal = named("chegada");
    check(t.doors.size() == 1 && side != t.buttons.end() && d.undo() && !press(d, t, t.doors[0].box) && d.passage.empty(), "nem a passagem");
    check(side != t.buttons.end() && !press(d, t, side->box) && d.undoable() == 0, "e o botão do lado dela não faz nada");
    check(goal != t.buttons.end() && !press(d, t, goal->box) && !d.arriving, "nem o da chegada");
}
// A árvore com defeito: dois mapas, um dentro do outro, em círculo, e este de fora dele. Nada do que anda por ela pode ficar preso.
static const Rect Panel{100, 40, 1000, 800};
static bool press_on(MapDesk& d, const std::string& id) {
    const MapDesk::Tray t = d.tray(Panel);
    for (const auto* rows : {&t.buttons, &t.files}) for (const auto& r : *rows) if (r.id == id) return d.tap_tray(t, r.box.x + 5, r.box.y + 5);
    return false;
}
static void circle() {
    MapDesk d = desk();
    MapTree tree;
    tree.maps["a.mapa.toml"].parent = "b.mapa.toml", tree.maps["b.mapa.toml"].parent = "a.mapa.toml";
    d.belongs("fase.mapa.toml", tree), d.turn_to(MapDesk::Maps);
    check(d.trouble() == "Na árvore: a.mapa.toml: ele fica dentro de si mesmo na árvore, por b.mapa.toml. E mais 1.", "o que está errado na árvore se diz, numa linha: " + d.trouble());
    check(press_on(d, "dentro") && press_on(d, "a.mapa.toml") && d.map().parent == "a.mapa.toml", "pôr o mapa dentro de um que está num círculo de outros não trava");
}
// Uma passagem arrastada por cima da emenda do mapa que dá a volta, nos dois sentidos.
static void seam() {
    for (const bool across : {true, false}) {
        MapEditor e(pond());
        check(e.run(std::string("limites area=[0, 0, 15, 9] volta=[\"") + (across ? "x\"]" : "y\"]")).ok, "o mapa de prova dá a volta");
        MapDesk d(e.map(), 96);
        d.resize(800, 600), d.turn_to(MapDesk::Maps);
        const std::string where = across ? " (x)" : " (y)";
        const Cells want = across ? Cells{14, 2, 17, 2} : Cells{2, 8, 2, 11};
        const auto cell = [&](int along) { return across ? std::array{along, 2} : std::array{2, along}; };
        const int size = across ? 16 : 10, from = size - 2;
        const auto place = [&](int along) { const auto c = cell(along); return over(d, c[0], c[1]); };
        carry(d, place(from), place(from + 3));
        check(d.drag(false, {}, {}) && d.map().passages.at("passagem-1").from == want, "arrastar por cima da emenda cria a passagem inteira" + where);
        bool whole = true;
        for (const int i : {from, from + 1, from + 2, from + 3, 0, 1}) whole &= d.map().passage_at(cell(i)[0], cell(i)[1]) != nullptr;
        check(whole && !d.map().passage_at(cell(2)[0], cell(2)[1]), "ela dispara em todo lugar em que foi arrastada" + where);
        bool there = false, here = false;
        for (const auto& s : d.signs()) if (s.kind == MapDesk::Sign::Door) there |= s.cells.has(cell(from)[0], cell(from)[1]), here |= s.cells.has(cell(1)[0], cell(1)[1]);
        check(there && here, "e aparece dos dois lados da emenda" + where);
        const float was = std::exchange(d.camera.zoom, .125f);  // o azulejo com dois pontos
        size_t doors = 0;
        there = here = false;
        for (const auto& s : d.signs()) if (s.kind == MapDesk::Sign::Door) doors++, there |= s.cells.has(cell(from)[0], cell(from)[1]), here |= s.cells.has(cell(1)[0], cell(1)[1]);
        check(there && here && doors == 2, "de longe também, e só ali: " + std::to_string(doors) + where), d.camera.zoom = was;
        d.passage.clear();
        check(!d.tap(place(1)) && d.passage == "passagem-1" && d.map().passages.size() == 1, "um clique do outro lado a escolhe, e não cria outra por cima" + where);
        d.tool = MapDesk::Eraser;
        check(d.tap(place(0)) && d.map().passages.empty(), "e a borracha a tira dali" + where);
    }
    MapEditor e(pond());                                    // de longe, um mapa de um lugar só se repete sem parar
    check(e.run(std::vector<std::string>{"limites area=[0, 0, 0, 0] volta=[\"x\", \"y\"]", "passagem numero=\"p\" em=[0, 0] ate=[5, 5] chega=[0, 0]"}).ok, "um mapa de um lugar só");
    MapDesk d(e.map(), 96);
    d.resize(4000, 4000), d.turn_to(MapDesk::Maps), d.camera.zoom = .25f;
    check(d.signs().size() > 1000 && d.signs().size() < 5000, "a passagem que se repete tem teto: " + std::to_string(d.signs().size()));
}
// Esperando o clique de chegada, a mão que treme faz um arrasto: ele vale como clique, e não cria passagem nem pinta.
static void shaky() {
    MapDesk d = desk();
    d.turn_to(MapDesk::Maps), d.expecting = true;
    const Vec2 from = over(d, 8, 5);
    carry(d, from, over(d, 9, 5));
    check(!d.pointed && !d.drag(false, {}, {}) && d.map().passages.empty() && d.pointed && d.pointed->x == from.x && d.pointed->y == from.y, "o clique tremido não cria passagem, e diz onde apertou");
    d.pointed.reset(), d.drag(false, {}, {});
    check(!d.pointed, "uma vez só");
    carry(d, from, over(d, 9, 5)), d.cancel(), d.drag(false, {}, {});
    check(!d.pointed && d.map().passages.empty(), "Esc no meio desiste dele");
    const float x = d.camera.at.x;
    for (const float by : {0.f, 32.f}) d.drag(true, from, {from.x + by, from.y}, true);
    d.drag(false, {}, {}), check(d.camera.at.x != x && !d.pointed, "com Shift, a vista continua andando");
    d.expecting = false, carry(d, from, over(d, 9, 5));
    check(d.drag(false, {}, {}) && d.map().passages.size() == 1, "e, sem esperar nada, o arrasto volta a criar");
}
// O que falta gravar: conta o que vai para o arquivo, e desfazer até o que foi gravado deixa de contar.
static void unsaved() {
    MapDesk d = desk();
    d.ink = {"", 50};
    check(!d.changed() && d.set_grid(false) && !d.changed(), "aberto, e com a grade desligada, não há o que gravar");
    check(d.tap(over(d, 2, 2)) && d.changed() && d.undo() && !d.changed() && d.redo() && d.changed(), "pintado há; desfeito, não");
    d.kept(), check(!d.changed() && d.set_grid(true) && !d.changed() && d.undo() && d.undo() && d.changed() && d.redo() && !d.changed(), "gravado, desfazer passa a mudar, e refazer volta ao gravado");
    check(d.undo() && d.tap(over(d, 4, 4)) && d.changed(), "por cima do que foi gravado e desfeito");
    while (d.undo()) {}
    check(d.changed(), "o gravado já não se alcança, e nem o começo é igual a ele"), d.kept();
    check(!d.changed() && d.tap(over(d, 5, 5)) && d.changed(), "até gravar de novo");
}
// Quem recebe o teclado: a mesa do último painel tocado, enquanto ele estiver à frente.
static void keyboard() {
    Dock dock({{"pecas", "P"}, {"vista", "V"}, {"mapa", "M"}, {"conversa", "C"}}, "atelie-paineis 1\nlado 0.2\nabas 0 pecas conversa\nabas 0 vista mapa\n");
    dock.place({0, 0, 1000, 600});
    Focus focus({{"vista", {"pecas"}}, {"mapa", {}}});
    const auto press_tab = [&](const char* panel) { const Dock::Pane& p = *dock.pane(panel); const Rect r = p.tab(int(std::find(p.tabs.begin(), p.tabs.end(), panel) - p.tabs.begin())); dock.tap(r.x + 5, r.y + 5), focus.touch(dock, r.x + 5, r.y + 5); };
    const auto press_body = [&](const char* panel) { const Rect r = dock.pane(panel)->body; focus.touch(dock, r.x + r.w / 2, r.y + r.h / 2); };
    check(focus.owner(dock) == "vista", "sem nada tocado, as teclas são da mesa que está à frente");
    press_tab("mapa");
    check(focus.owner(dock) == "mapa", "a aba do mapa na frente leva as teclas");
    press_body("pecas");
    check(focus.owner(dock) == "vista", "tocar nas peças as devolve à cena, mesmo com a vista atrás");
    press_tab("conversa");
    check(focus.owner(dock) == "mapa", "com as peças atrás de outra aba, as teclas são de quem está à frente");
    dock.dock("mapa", "vista", Side::Right), press_body("mapa");
    check(focus.owner(dock) == "mapa" && (press_body("conversa"), focus.owner(dock) == "mapa"), "lado a lado, valem as do último tocado, e painel sem teclas não tira a vez");
    press_body("vista");
    check(focus.owner(dock) == "vista", "e um toque na vista as leva");
    check(Focus({{"outra", {}}}).owner(dock).empty(), "sem nenhuma mesa à frente, as teclas não são de ninguém");
}

int main() {
    strokes(), bucket(), layers_and_grid(), view(), column(), meaning(), stale(), circle(), seam(), shaky(), unsaved(), keyboard();
    printf("%d conferências, %d erros\n", done, errors);
    return errors ? 1 : 0;
}
