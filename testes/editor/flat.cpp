// SPDX-License-Identifier: MIT
// A vista da cena 2D, só as contas: o que aparece e onde, a peça que se vê por cima, levar, girar, criar e apagar, com grade e desfazer. Uso: atelie_flat_test PASTA
#include "atelie/flat_desk.h"

#include <cmath>
#include <cstdio>
#include <filesystem>
#include <thread>

using namespace atelie;
namespace atelie {
static Vec2 operator+(Vec2 a, Vec2 b) { return {a.x + b.x, a.y + b.y}; }
static Vec2 operator-(Vec2 a, Vec2 b) { return {a.x - b.x, a.y - b.y}; }
static bool operator==(Vec2 a, Vec2 b) { return std::hypot(a.x - b.x, a.y - b.y) < .01f; }
}
static int errors = 0;
static void check(bool right, const std::string& what) { if (!right) errors++, printf("ERRO: %s\n", what.c_str()); }
static std::string root;
static void write(const std::string& name, const std::string& text) {
    std::filesystem::create_directories(std::filesystem::path(root + "/" + name).parent_path());
    check(save_file(root + "/" + name, text.data(), text.size()), "gravar " + name);
}
// Uma imagem de 32 × 32: a metade da esquerda cheia, a da direita transparente.
static void half_image(const std::string& name) {
    std::vector<uint8_t> dots;
    for (int i = 0; i < 32 * 32; i++) dots.insert(dots.end(), {200, 80, 40, uint8_t(i % 32 < 16 ? 255 : 0)});
    const auto png = encode_png(dots.data(), 32, 32, 4);
    check(save_file(root + "/" + name, png.data(), png.size()), "gravar " + name);
}
static const char* const Street = R"([cena]
formato = 1
tipo = "2d"

[alto]
nome = "Alto"
imagem.arquivo = "arte/meia.png"
imagem.camada = "nuvens"
lugar.em = [0, -40]

[baixo]
nome = "Baixo"
imagem.arquivo = "arte/meia.png"
lugar.em = [100, 0]

[camera]
camera.altura = 200
camera.livre = true
lugar.em = [40, 20]

[cima]
nome = "Cima"
imagem.arquivo = "arte/meia.png"
imagem.ordem = 2
lugar.em = [110, 0]

[dentro]
nome = "Dentro"
imagem.arquivo = "arte/meia.png"
lugar.em = [0, 50]
pai = "virado"

[nuvens]
camada.ordem = 3
camada.paralaxe = [0.5, 0]

[porta]
nome = "Porta"
evento.nome = "passagem"
evento.tamanho = [20, 30]
lugar.em = [-60, 40]

[virado]
nome = "Virado"
lugar.em = [-100, -40]
lugar.giro = 90
)";

struct Table {
    Arrange arrange;
    FlatDesk desk;
    explicit Table(const char* text) : arrange([&] { Flaws f; auto s = Scene::read(text, f); check(s.has_value(), f.empty() ? "a cena" : f[0].say()); return *s; }(), root, "rua.cena.toml"), desk(arrange, root, "rua.cena.toml") { desk.resize(800, 400), desk.show(); }
    Vec2 middle(const std::string& id) { const auto all = desk.outlines(id); return all.empty() ? Vec2{} : Vec2{(all[0][0].x + all[0][2].x) / 2, (all[0][0].y + all[0][2].y) / 2}; }
    std::string field(const std::string& id, const char* name) { const Value* v = arrange.scene().pieces.at(id).find(name); return v ? v->write() : ""; }
    void carry(Vec2 from, Vec2 to, bool loose = false) { for (int i = 0; i <= 4; i++) desk.drag(true, from, {from.x + (to.x - from.x) * float(i) / 4, from.y + (to.y - from.y) * float(i) / 4}, false, loose), desk.show(); desk.drag(false, from, to, false, loose), desk.show(); }
};

static void sees() {
    Table t(Street);
    // A janela do projeto é 400 × 200, e a câmera pede 200 de altura: um por um, com a vista maior que ela.
    check(t.desk.stage.camera.zoom == 1 && t.desk.stage.camera.at == Vec2{40, 20}, "ao abrir, a vista é a câmera do jogo");
    const auto frame = t.desk.game_frame();
    check(frame[0] == Vec2{200, 100} && frame[1] == Vec2{600, 300}, "e o retângulo dela aparece inteiro, no meio");
    check(t.middle("baixo") == Vec2{460, 180}, "a imagem cai no lugar dela");
    check(t.middle("alto") == Vec2{400 - 40 * .5f, 160}, "na camada de paralaxe, cai onde o jogo a mostra ao começar");
    const Vec2 before = t.middle("alto"), other = t.middle("baixo");
    t.desk.pan({30, 10}), t.desk.show();
    check(t.middle("alto") == before + Vec2{30, 10} && t.middle("baixo") == other + Vec2{30, 10}, "andando, tudo anda junto");
    const Vec2 under = t.desk.in_scene({500, 90});
    t.desk.zoom(2, {500, 90}), t.desk.show();
    const Vec2 again = t.desk.in_scene({500, 90});
    check(t.desk.stage.camera.zoom == 1.5f && std::hypot(under.x - again.x, under.y - again.y) < .7f, "a roda aproxima no lugar do ponteiro");
    t.desk.look_as_game(), t.desk.show();
    check(t.middle("baixo") == other, "C volta à câmera do jogo");
    bool door = false, layer = false, hidden = false;
    for (const auto& m : t.desk.marks()) door |= m.id == "porta" && m.kind == "gatilho" && m.text == "Porta (gatilho)", layer |= m.id == "nuvens", hidden |= m.id == "baixo";
    check(door && !layer && !hidden, "quem não tem imagem ganha marca com o nome; quem tem e a camada, não");
    t.arrange.choose("baixo"), t.desk.look_at(), t.desk.show();
    check(std::hypot(t.middle("baixo").x - 400, t.middle("baixo").y - 200) < 2 && t.desk.stage.camera.zoom > 2, "F enquadra a escolhida");
    check(t.desk.stage.troubles.empty(), t.desk.stage.troubles.empty() ? "" : t.desk.stage.troubles[0]);
}
static void chooses() {
    Table t(Street);
    const Vec2 low = t.middle("baixo"), top = t.middle("cima");
    check(t.desk.tap({top.x - 2, top.y}) && t.arrange.chosen == "cima", "o clique escolhe a que se vê por cima");
    check(t.desk.tap({low.x - 12, low.y}) && t.arrange.chosen == "baixo", "onde só há a de baixo, ela");
    check(t.desk.tap({top.x + 12, top.y}) && t.arrange.chosen.empty(), "no transparente não há peça");
    for (const auto& m : t.desk.marks()) if (m.id == "porta") check(t.desk.tap({m.box.x + 20, m.box.y + 4}) && t.arrange.chosen == "porta", "a marca também se escolhe");
}
static void moves() {
    Table t(Street);
    const std::string begin = t.arrange.scene().write();
    check(t.arrange.grid.step == 10, "sem passo dito nem mapa, a grade é de um décimo de metro");
    t.carry(t.middle("baixo"), t.middle("baixo") + Vec2{33, 2});
    check(t.field("baixo", "lugar.em") == "[100, 0]" && t.arrange.undoable() == 0, "a que não foi escolhida não se leva: o arrasto anda com a câmera");
    t.desk.look_as_game(), t.desk.show();
    const Vec2 grab = t.middle("baixo") - Vec2{12, 0};
    t.desk.tap(grab);
    t.carry(grab, grab + Vec2{33, 2});
    check(t.field("baixo", "lugar.em") == "[130, 0]" && t.arrange.undoable() == 1, "o arrasto para na grade, não sai do reto, e é um passo só: " + t.field("baixo", "lugar.em"));
    t.carry(t.middle("baixo"), t.middle("baixo") + Vec2{13, -27}, true);
    check(t.field("baixo", "lugar.em") == "[143, -27]", "com Ctrl, sai da grade: " + t.field("baixo", "lugar.em"));
    t.desk.drag(true, t.middle("baixo"), t.middle("baixo")), t.desk.drag(true, t.middle("baixo"), t.middle("baixo") + Vec2{50, 0}), t.desk.cancel(), t.desk.show();
    check(!t.desk.drag(false, {}, {}) && t.field("baixo", "lugar.em") == "[143, -27]", "Esc larga, e ela volta");
    // Dentro de um pai virado de lado, o ponteiro para a direita é o y dela para baixo.
    t.arrange.choose("dentro"), t.desk.show();
    t.carry(t.middle("dentro"), t.middle("dentro") + Vec2{20, 0});
    check(t.field("dentro", "lugar.em") == "[0, 30]", "na peça que está em outra, o lugar se mede de dentro dela: " + t.field("dentro", "lugar.em"));
    // Girar: o botão está em cima; levá-lo para a direita dá um quarto de volta.
    t.arrange.choose("cima"), t.desk.show();
    const Vec2 middle = t.desk.pivot(), knob = *t.desk.knob();
    t.carry(knob, {middle.x + 70, middle.y + 3});
    check(t.field("cima", "lugar.giro") == "90", "o botão redondo gira, de grau em grau da grade: " + t.field("cima", "lugar.giro"));
    check(t.desk.knob() && t.desk.knob()->x > middle.x + 30, "e vai junto");
    check(t.arrange.set("giro", 2, "45").empty() && t.field("cima", "lugar.giro") == "45" && t.arrange.set("em", 0, "12,5").empty() && t.field("cima", "lugar.em") == "[12.5, 0]", "por número também");
    check(t.arrange.duplicate().empty() && t.field(t.arrange.chosen, "lugar.em") == "[22.5, 0]" && t.arrange.label(t.arrange.chosen) == "Cima 2", "a cópia nasce um passo ao lado");
    check(t.arrange.erase().empty() && t.arrange.create(0, t.desk.spot({400, 200})).empty() && t.field(t.arrange.chosen, "lugar.em") == "[40, 20]", "e dá para criar no meio da vista");
    while (t.arrange.undoable()) t.arrange.undo();
    check(t.arrange.scene().write() == begin, "desfeito tudo, a cena volta igual");
}
// Delete e Ctrl+D com o botão do mouse ainda apertado: o arrasto acaba ali, e nada mais se mexe.
static void changes_while_moving() {
    for (const bool erases : {true, false}) {
        Table t(Street);
        t.desk.tap(t.middle("baixo") - Vec2{12, 0});
        const Vec2 from = t.middle("baixo");
        t.desk.drag(true, from, from), t.desk.drag(true, from, from + Vec2{50, 0}), t.desk.show();
        check(t.desk.carrying() && (erases ? t.arrange.erase() : t.arrange.duplicate()).empty(), "no meio do arrasto, apaga e duplica");
        const std::string now = t.arrange.scene().write();
        t.desk.show();
        t.desk.drag(true, from, from + Vec2{80, 0}), t.desk.show();
        check(!t.desk.carrying() && !t.desk.drag(false, from, from + Vec2{80, 0}) && t.arrange.scene().write() == now && t.arrange.undoable() == 1, "e o arrasto acaba sem mexer em nada");
    }
}
static void reads_the_map_again() {
    const auto ground = [](const std::string& wide) { return "[mapa]\nformato = 1\nfolha.arquivo = \"arte/meia.png\"\nfolha.azulejo = [16, 16]\nfolha.colunas = 2\nfolha.beira = 0\nfolha.espaco = 0\n\n[camada.chao]\nordem = 0\ny0.x0 = [" + wide + "]\n"; };
    write("chao.mapa.toml", ground("0"));
    Table t("[cena]\nformato = 1\ntipo = \"2d\"\n\n[camera]\ncamera.altura = 200\n\n[chao]\nmapa.arquivo = \"chao.mapa.toml\"\n");
    check(t.desk.stage.troubles.empty() && t.arrange.grid.step == 8, "com mapa, a grade é de meio azulejo");
    const auto wide = [&] { t.desk.show(); const auto all = t.desk.outlines("chao"); return all.empty() ? 0.f : (all[0][1].x - all[0][0].x) / t.desk.stage.camera.zoom; };
    const float before = wide();
    write("chao.mapa.toml", ground("0, 0, 0")), t.desk.stage.forget_maps();
    check(before == 16 && wide() == 48, "o mapa regravado aparece como ficou");
}
// Uma queixa vale enquanto o defeito existe, e o arquivo que outro programa muda aparece sem reabrir.
static void follows_the_disk() {
    Table t(Street);
    const auto said = [&] { t.desk.show(); std::string o; for (const auto& s : t.desk.stage.troubles) o += s + "\n"; return o; };
    const auto later = [&] { std::this_thread::sleep_for(std::chrono::milliseconds(600)); return said(); };
    const auto has = [](const std::string& s, const char* what) { return s.find(what) != s.npos; };
    const auto image = [&](const char* to) { t.arrange.run({std::string("mudar peca=\"baixo\" campo=\"imagem.arquivo\" valor=\"") + to + "\""}); return said(); };
    check(has(image("arte/nada.png"), "arte/nada.png: não consegui abrir"), "a imagem que não há é dita: " + said());
    t.arrange.run({"mudar peca=\"cima\" campo=\"lugar.em\" valor=[120, 0]"}), check(has(said(), "arte/nada.png"), "e continua dita depois de outra mudança");
    check(image("arte/meia.png").empty(), "consertada, a queixa sai: " + said());
    t.arrange.undo(), check(has(said(), "arte/nada.png"), "desfeito o conserto, ela volta");
    half_image("arte/nada.png"), check(later().empty(), "e sai quando o arquivo passa a existir: " + said());
    t.arrange.run({"mudar peca=\"baixo\" campo=\"camera.segue\" valor=\"ninguem\""}), check(!said().empty(), "a câmera sem peça é dita"), t.arrange.undo(), check(said().empty(), "e sai: " + said());
    const std::vector<uint8_t> dots(64 * 32 * 4, 255);
    const auto png = encode_png(dots.data(), 64, 32, 4);
    const auto width = [&] { const auto all = t.desk.outlines("baixo"); return all.empty() ? 0.f : std::round((all[0][1].x - all[0][0].x) / t.desk.stage.camera.zoom); };
    const size_t pictures = t.desk.stage.pictures.size();
    check(width() == 32, "a imagem de antes"), save_file(root + "/arte/nada.png", png.data(), png.size()), later();
    check(width() == 64 && t.desk.stage.pictures.size() == pictures, "a imagem mudada no disco aparece com o tamanho novo, no lugar da outra: " + std::to_string(width()));
    write("arte/nada.png", "x"), check(has(later(), "arte/nada.png") && width() == 64, "a que ficou pela metade é dita, e a de antes fica"), std::filesystem::remove(root + "/arte/nada.png");
}
int main(int argc, char** argv) {
    if (argc < 2) return 2;
    root = std::string(argv[1]) + "/plana";
    std::filesystem::remove_all(root), std::filesystem::create_directories(root + "/arte");
    write("projeto.toml", "[projeto]\nformato = 1\nnome = \"Prova\"\ncena = \"rua.cena.toml\"\npontos_por_metro = 100\njanela = [400, 200]\n"), half_image("arte/meia.png");
    sees(), chooses(), moves(), changes_while_moving(), reads_the_map_again(), follows_the_disk();
    if (!errors) puts("tudo certo");
    return errors != 0;
}
