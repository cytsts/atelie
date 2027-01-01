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
    strokes(), bucket(), layers_and_grid(), view(), column(), keyboard();
    printf("%d conferências, %d erros\n", done, errors);
    return errors ? 1 : 0;
}
