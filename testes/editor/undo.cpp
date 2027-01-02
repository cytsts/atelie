// SPDX-License-Identifier: MIT
// Criar, duplicar, apagar e desfazer, sem janela nem placa de vídeo: a peça nova nasce onde o ponteiro aponta no chão, a lista vem em árvore, a escolha
// nunca fica numa peça que sumiu, e cem passos misturados, sorteados com semente fixa, se desfazem e se refazem sem perder um byte do arquivo gravado.
#include <cstdio>
#include <cstring>
#include <filesystem>
#include <fstream>
#include <random>
#include <sstream>
#if defined(__GLIBC__)
#include <malloc.h>
#endif

#include "atelie/arrange.h"

using namespace atelie;
static int errors = 0, done = 0;
static void check(bool ok, const std::string& what) { done++; if (!ok) errors++, printf("ERRO: %s\n", what.c_str()); }
static bool same(Vec3 a, Vec3 b) { return !memcmp(&a, &b, sizeof a); }
constexpr Rect View{100, 50, 800, 600};                    // a vista não começa no canto da janela

// ---- a cena de prova: duas paredes de 4 m, e um grupo com uma peça dentro de outra ----
static Scene yard() {
    Scene s;
    Piece wall;
    wall.name = "Parede", wall.fields = {{"colisao.medida", Vec3{4, .2f, 3}}, {"encaixe.leste", Value::Numbers{2, 0, 0, 1, 0, 0}}, {"encaixe.oeste", Value::Numbers{-2, 0, 0, -1, 0, 0}}, {"lugar.em", Vec3{0, 0, 1.5f}}};
    s.pieces["a"] = wall;
    wall.name = "Parede do fundo", wall.fields.insert_or_assign("lugar.em", Vec3{9, 0, 1.5f});
    s.pieces["b"] = wall;
    s.pieces["grupo"] = {"Grupo", "", "", {{"lugar.em", Vec3{-4, 3, 0}}, {"lugar.giro", Vec3{0, 0, 90}}}};
    s.pieces["mesa"] = {"Mesa", "grupo", "", {{"colisao.medida", Vec3{2, 1, .75f}}, {"lugar.em", Vec3{0, 0, .375f}}}};
    s.pieces["vaso"] = {"Vaso", "mesa", "de barro", {{"colisao.medida", Vec3{.25f, .25f, .5f}}, {"lugar.em", Vec3{.5f, 0, .625f}}}};
    return s;
}
static std::optional<Vec2> shows(const Arrange& a, Vec3 p) { return a.sight.project(p, View); }
static Vec2 over(const Arrange& a, Vec3 p) { return *shows(a, p); }
// Aperta num ponto da cena e leva até outro, em passos, sem soltar. Falso se um dos dois está atrás da câmera.
static bool carry(Arrange& a, Vec3 from, Vec3 to, int steps = 6) {
    const auto start = shows(a, from), end = shows(a, to);
    if (!start || !end) return false;
    for (int i = 0; i <= steps; i++) a.drag(true, *start, {start->x + (end->x - start->x) * float(i) / float(steps), start->y + (end->y - start->y) * float(i) / float(steps)}, View);
    return true;
}
static bool let_go(Arrange& a) { return a.drag(false, {}, {}, View); }
static const Value& field(const Arrange& a, const std::string& id, const char* name) { static const Value none(false); const Value* v = a.scene().pieces.at(id).find(name); return v ? *v : none; }
static std::string read_file(const std::filesystem::path& path) { std::ostringstream all; all << std::ifstream(path, std::ios::binary).rdbuf(); return all.str(); }
// A escolha e as alças nunca ficam numa peça que não existe, e quem aponta para um pai o tem.
static bool sound(const Arrange& a) {
    if (!a.chosen.empty() && !a.shown().pieces.contains(a.chosen)) return false;
    if (a.handles(View) && !a.scene().pieces.contains(a.chosen)) return false;
    for (const auto& [id, p] : a.scene().pieces) {
        if (!p.parent.empty() && !a.scene().pieces.contains(p.parent)) return false;
        if (const size_t cut = id.find('/'); cut != id.npos && !a.scene().pieces.contains(id.substr(0, cut))) return false;  // o que era diferente numa peça pronta que saiu
    }
    return a.scene().flaws().empty();
}

static void creating() {
    const Scene start = yard();
    Arrange a(start);
    std::string list;
    for (const Arrange::Offer& o : a.offers()) list += o.label + " ";
    check(list == "Caixa Parede Vazia ", "sem pasta de projeto, criam-se as formas simples: " + list);

    // O chão sob o ponteiro, já na grade.
    const Vec2 spot = over(a, {3.2f, -1.7f, 0});
    check(a.ground(spot.x, spot.y, View) && same(*a.ground(spot.x, spot.y, View), {3, -1.5f, 0}), "o ponteiro aponta um lugar do chão, de meio em meio metro");
    check(!a.ground(20, 20, View), "fora da vista não há chão");
    Arrange up(start);
    up.sight.target.z = 20, up.sight.pitch = 40;            // do alto, olhando para cima
    check(!up.ground(500, 350, View) && up.create(0, 500, 350, View).find("aponte para o chão") != std::string::npos && up.scene() == start && up.undoable() == 0, "olhando para o céu não há onde pôr, e criar diz por quê");
    up.sight.target.z = 1, up.sight.pitch = -.05f;
    check(!up.ground(500, 350, View), "quase no horizonte, o chão está longe demais");

    check(a.create(0, spot.x, spot.y, View).empty() && a.scene().pieces.size() == start.pieces.size() + 1, "um clique no chão cria a peça");
    const std::string box = a.chosen;
    check(box.starts_with("caixa-") && a.scene().pieces.at(box).name == "Caixa" && a.scene().pieces.at(box).parent.empty(), "ela ganha nome e número sozinha, e fica escolhida: " + box);
    check(field(a, box, "lugar.em") == Value(Vec3{3, -1.5f, .5f}) && field(a, box, "colisao.medida") == Value(Vec3{1, 1, 1}), "a caixa nasce onde o ponteiro aponta, na grade e em pé no chão");
    check(a.handles(View) && same(a.handles(View)->origin, {3, -1.5f, .5f}) && a.undoable() == 1 && a.changes == 1, "já com as alças, e como um passo só");
    const Vec2 next = over(a, {-2.9f, -4.2f, 0});
    check(a.create(0, next.x, next.y, View).empty() && a.scene().pieces.at(a.chosen).name == "Caixa 2" && a.chosen != box, "a segunda não repete o nome");
    const std::string second = a.chosen;
    check(a.create(0, next.x + 90, next.y, View).empty() && a.scene().pieces.at(a.chosen).name == "Caixa 3", "nem a terceira");
    a.chosen = second;
    check(a.erase().empty() && a.create(0, next.x, next.y, View).empty() && a.scene().pieces.at(a.chosen).name == "Caixa 2", "o nome que ficou livre volta a servir");

    const Scene before = a.scene();
    check(a.create(1, spot.x + 60, spot.y + 40, View).empty() && a.scene().pieces.at(a.chosen).name == "Parede 2", "o nome novo não repete nem o de uma peça que já estava na cena");
    const std::string wall = a.chosen;
    check(field(a, wall, "colisao.medida") == Value(Vec3{4, .25f, 3}) && a.numbers("em")[2] == 1.5 && sockets(a.shown(), wall).size() == 2 && field(a, wall, "encaixe.leste") == Value(Value::Numbers{2, 0, 0, 1, 0, 0}), "ela nasce em pé no chão, com um ponto de encaixe em cada ponta");
    check(a.undoable() == 6 && a.undo() && a.scene() == before && a.chosen.empty() && !a.handles(View), "peça, forma e pontos de encaixe saem num desfazer só, e a escolha sai junto");
    check(a.redo() && a.scene().pieces.contains(wall) && sound(a), "refazer traz a mesma peça, com o mesmo número");
    check(a.create(2, spot.x - 120, spot.y + 60, View).empty() && a.scene().pieces.at(a.chosen).name == "Vazia" && !a.scene().pieces.at(a.chosen).find("colisao.medida") && a.numbers("em")[2] == 0, "a vazia não tem forma, e fica no chão");
    const size_t steps = a.undoable();
    check(a.create(99, spot.x, spot.y, View) == "não há isso para criar" && !a.create(0, 20, 20, View).empty() && a.undoable() == steps, "o que não dá para criar é recusado com o motivo, e não vira passo");

    // O projeto diz o passo; sem grade, vale o ponto exato.
    Scene fine = start;
    fine.self.fields.insert_or_assign("grade.passo", .25);
    Arrange b(fine);
    const Vec2 there = over(b, {3.2f, -1.7f, 0});
    check(b.create(0, there.x, there.y, View).empty() && field(b, b.chosen, "lugar.em") == Value(Vec3{3.25f, -1.75f, .5f}), "com grade.passo na cena, a peça nova segue o passo do projeto");
    fine.self.fields.insert_or_assign("grade.passo", 0);
    Arrange c(fine);
    check(c.create(0, there.x, there.y, View).empty() && std::fabs(c.numbers("em")[0] - 3.2) < .01 && std::fabs(c.numbers("em")[1] + 1.7) < .01 && c.numbers("em")[0] != 3, "com a grade solta, ela fica onde o ponteiro aponta");
}

// As peças prontas do projeto: o que a pasta tem e pode entrar nesta cena.
static Scene project(const std::filesystem::path& folder) {
    namespace fs = std::filesystem;
    Flaws why;
    Scene post;
    post.pieces["haste"] = {"Haste", "", "", {{"colisao.medida", Vec3{.25f, .25f, 3}}, {"lugar.em", Vec3{0, 0, 1.5f}}}};
    post.pieces["lampada"] = {"Lâmpada", "haste", "", {{"colisao.medida", Vec3{.5f, .5f, .25f}}, {"lugar.em", Vec3{0, 0, 1.625f}}, {"luz.forca", 10}}};
    Scene flat, loop, deep = post;
    flat.flat = true, flat.pieces["azulejo"].fields = {{"lugar.em", Vec2{10, 10}}};
    loop.pieces["rua"].fields = {{"cena.arquivo", "rua.cena.toml"}};
    for (const char* inside : {"pecas", "a/b/c/d", ".escondida"}) fs::create_directories(folder / inside);
    check(post.save((folder / "pecas/poste.cena.toml").string(), why) && flat.save((folder / "pecas/azulejo.cena.toml").string(), why) && loop.save((folder / "pecas/volta.cena.toml").string(), why), "as cenas do projeto foram gravadas");
    check(deep.save((folder / "a/b/c/perto.cena.toml").string(), why) && deep.save((folder / "a/b/c/d/fundo.cena.toml").string(), why) && deep.save((folder / ".escondida/oculta.cena.toml").string(), why), "e as de pastas mais fundas");
    std::ofstream(folder / "pecas/torta.cena.toml") << "[cena\nisto não é uma cena";
    Scene street = yard();
    street.pieces["poste"] = {"Poste", "", "", {{"cena.arquivo", "pecas/poste.cena.toml"}, {"lugar.em", Vec3{4, -4, 0}}}};
    street.pieces["poste/lampada"].fields = {{"luz.forca", 0}};
    check(street.save((folder / "rua.cena.toml").string(), why), "e a rua também");
    return street;
}
static void prefabs(const std::filesystem::path& folder) {
    const Scene street = project(folder);
    Arrange a(street, folder.string(), "rua.cena.toml");
    std::string list;
    for (const Arrange::Offer& o : a.offers()) list += o.label + (o.file.empty() ? " " : "=" + o.file + " ");
    check(list == "Caixa Parede Vazia perto=a/b/c/perto.cena.toml poste=pecas/poste.cena.toml ", "da pasta do projeto entram as cenas que se leem, do mesmo tipo, até três pastas adentro, e que não trariam esta para dentro dela: " + list);

    const Vec2 spot = over(a, {-1.2f, -5.1f, 0});
    check(a.create(4, spot.x, spot.y, View).empty() && a.scene().pieces.at(a.chosen).name == "poste" && a.chosen.starts_with("poste-"), "uma peça pronta do projeto se cria do mesmo jeito");
    const std::string made = a.chosen;
    check(field(a, made, "cena.arquivo") == Value("pecas/poste.cena.toml") && field(a, made, "lugar.em") == Value(Vec3{-1, -5, 0}) && a.shown().pieces.contains(made + "/lampada") && a.undoable() == 1, "ela aponta para a original, fica no chão, e traz o que está dentro");
    check(a.create(4, spot.x + 80, spot.y, View).empty() && a.scene().pieces.at(a.chosen).name == "poste 2", "e a segunda ganha outro nome");

    // Duplicar e apagar levam o que a cópia tem de diferente, e não sobra ninguém apontando para o que saiu.
    check(a.choose("poste") && a.duplicate().empty() && a.chosen != "poste" && a.scene().pieces.at(a.chosen).name == "Poste 2", "duplicar uma peça pronta dá outra, com outro nome");
    const std::string twin = a.chosen;
    check(a.scene().pieces.contains(twin + "/lampada") && a.scene().pieces.at(twin + "/lampada") == street.pieces.at("poste/lampada") && field(a, twin, "lugar.em") == Value(Vec3{4.5f, -4, 0}), "a cópia leva o que a original tinha de diferente, e fica um passo da grade ao lado");
    const Scene with_twin = a.scene();
    check(a.erase().empty() && !a.scene().pieces.contains(twin) && !a.scene().pieces.contains(twin + "/lampada") && a.chosen.empty() && sound(a), "apagar leva junto o que ela tinha de diferente");
    check(a.undo() && a.scene() == with_twin && sound(a) && a.undo() && !a.scene().pieces.contains(twin) && a.redo() && a.redo() && !a.scene().pieces.contains(twin + "/lampada"), "e os dois se desfazem e se refazem inteiros");
    a.chosen = "poste/lampada";
    const Scene kept = a.scene();
    check(a.erase().find("isto se faz na original") != std::string::npos && a.duplicate().find("isto se faz na original") != std::string::npos && a.scene() == kept && a.undoable() == 4, "o que está dentro de uma peça pronta não se apaga nem se duplica por aqui, e o comando diz por quê");
}

static void copying() {
    const Scene start = yard();
    Arrange a(start);
    check(a.duplicate() == "escolha uma peça primeiro" && a.erase() == "escolha uma peça primeiro" && a.scene() == start && a.undoable() == 0, "sem peça escolhida, não há o que duplicar nem apagar");
    check(a.choose("grupo") && a.duplicate().empty() && a.scene().pieces.size() == start.pieces.size() + 3 && a.undoable() == 1, "duplicar leva o que está na peça, num passo só");
    const std::string twin = a.chosen;
    const auto in = a.scene().children(twin);
    check(twin != "grupo" && a.scene().pieces.at(twin).name == "Grupo 2" && field(a, twin, "lugar.em") == Value(Vec3{-3.5f, 3, 0}) && field(a, twin, "lugar.giro") == Value(Vec3{0, 0, 90}), "a cópia fica escolhida, com outro nome, um passo da grade ao lado");
    check(in.size() == 1 && a.scene().pieces.at(in[0]).name == "Mesa" && a.scene().children(in[0]).size() == 1 && a.scene().pieces.at(a.scene().children(in[0])[0]).note == "de barro" && a.scene().pieces.at("grupo") == start.pieces.at("grupo"), "o que está dentro dela vem igual, e a original fica");
    check(a.duplicate().empty() && a.scene().pieces.at(a.chosen).name == "Grupo 3", "a cópia da cópia segue a conta, e não vira Grupo 2 2");
    check(a.undo() && a.undo() && a.scene() == start && a.chosen.empty() && !a.undo(), "cada duplicar se desfaz inteiro, e a escolha não fica numa peça que saiu");
    Scene plain = start;
    plain.pieces["a"].name.clear();
    Arrange b(plain);
    check(b.choose("a") && b.duplicate().empty() && b.scene().pieces.at(b.chosen).name.empty() && b.chosen.starts_with("peca-"), "peça sem nome dá cópia sem nome: quem a distingue é o número");

    // Apagar leva o que está dentro, e não deixa ninguém apontando para o que sumiu.
    check(a.choose("grupo") && a.erase().empty() && a.scene().pieces.size() == 2 && a.chosen.empty() && !a.handles(View) && sound(a) && a.undoable() == 1, "apagar leva tudo o que está na peça, num passo só");
    check(a.undo() && a.scene() == start && a.scene().pieces.at("vaso").parent == "mesa" && sound(a), "e desfazer devolve cada uma, com o mesmo número e o mesmo pai");
    check(a.redo() && a.scene().pieces.size() == 2 && !a.redo() && a.undo(), "indo e vindo");
    check(a.choose("vaso") && a.run({"apagar peca=\"grupo\""}).ok && a.chosen.empty() && sound(a) && a.undo() && a.chosen.empty(), "se quem sai leva a peça escolhida, a escolha sai junto");

    // Numa cena 2D, a lista ainda escolhe, duplica e apaga.
    Scene flat;
    flat.flat = true, flat.pieces["azulejo"] = {"Azulejo", "", "", {{"lugar.em", Vec2{10, 20}}}};
    Arrange two(flat);
    check(two.choose("azulejo") && two.duplicate().empty() && *two.scene().pieces.at(two.chosen).find("lugar.em") == Value(Vec2{10.5f, 20}) && two.erase().empty() && two.scene() == flat, "na cena 2D, duplicar e apagar valem pela lista");
    check(two.create(0, 500, 350, View).find("2D") != std::string::npos && two.scene() == flat, "e criar pelo chão ainda não");
}

static void listing(const std::filesystem::path& folder) {
    Scene s;
    const auto put = [&](const char* id, const char* name, const char* parent) { s.pieces[id].name = name, s.pieces[id].parent = parent; };
    put("m", "Mesa", ""), put("v10", "Vaso 10", "m"), put("v2", "Vaso 2", "m"), put("flor", "Flor", "v2"), put("b", "Banco", ""), put("p2", "Poste", ""), put("p1", "Poste", ""), put("zz", "", ""), put("c10", "Caixa 10", ""), put("c9", "Caixa 9", "");
    Arrange a(s);
    std::string list;
    for (const Arrange::Row& r : a.rows()) list += std::string(size_t(r.depth), '>') + r.id + " ";
    check(list == "b c9 c10 m >v2 >>flor >v10 p1 p2 zz ", "a lista vem em árvore, por ordem de nome, com o 2 antes do 10; sem nome, vale o número: " + list);
    check(a.label("b") == "Banco" && a.label("zz") == "zz" && a.label("não há") == "não há", "cada linha mostra o nome, ou o número de quem não tem nome");
    check(a.choose("v2") && a.chosen == "v2" && !a.choose("v2") && !a.choose("não há") && a.chosen == "v2" && a.choose("") && a.chosen.empty() && a.changes == 0, "a lista escolhe pelo número, e escolher não muda a cena");

    Flaws why;
    Arrange street(*Scene::read(read_file(folder / "rua.cena.toml"), why), folder.string(), "rua.cena.toml");
    list.clear();
    for (const Arrange::Row& r : street.rows()) list += std::string(size_t(r.depth), '>') + r.id + " ";
    check(list == "grupo >mesa >>vaso a b poste ", "a peça pronta é uma linha só: o que ela tem de diferente não é peça desta cena: " + list);
}

// A escolha e as alças acompanham o desfazer, também com um arrasto no meio.
static void following() {
    const Scene start = yard();
    Arrange a(start);
    const Vec2 spot = over(a, {3.2f, -1.7f, 0});
    a.create(0, spot.x, spot.y, View);
    const std::string box = a.chosen;
    const Scene with_box = a.scene();
    const Handles h = *a.handles(View);
    const Vec3 grab = h.origin + h.move[0] * (h.reach * .6f);
    check(carry(a, grab, grab + Vec3{1.3f, 0, 0}) && a.carrying() && same(a.shown().place(box).at, {4.5f, -1.5f, .5f}), "a peça nova anda pela alça");
    check(a.undo() && a.scene() == start && a.chosen.empty() && !a.carrying() && !a.handles(View) && sound(a), "desfazer no meio do arrasto larga a peça, tira a que foi criada e não deixa escolha nem alça");
    check(!a.drag(true, over(a, grab), over(a, grab + Vec3{2, 0, 0}), View) && !let_go(a) && a.scene() == start && a.undoable() == 0 && a.redoable() == 1, "e o resto desse arrasto não vale, nem quebra");
    check(a.redo() && a.scene() == with_box && a.chosen.empty() && sound(a), "refazer traz a peça de volta no lugar em que nasceu, e não no do arrasto largado");

    a.chosen = box;
    carry(a, grab, grab + Vec3{1.3f, 0, 0});
    check(a.carrying() && a.erase().empty() && !a.carrying() && a.chosen.empty() && a.scene() == start && !a.drag(true, over(a, grab), over(a, grab + Vec3{2, 0, 0}), View) && !let_go(a), "apagar no meio do arrasto tira a peça, e o arrasto não vale mais");
    check(a.undoable() == 2 && a.undo() && a.scene() == with_box, "o arrasto largado não virou passo: desfazer devolve a peça onde ela estava antes dele");

    a.chosen = box;
    carry(a, grab, grab + Vec3{1.3f, 0, 0});
    check(a.duplicate().empty() && !a.carrying() && a.scene().pieces.at(box) == with_box.pieces.at(box) && field(a, a.chosen, "lugar.em") == Value(Vec3{3.5f, -1.5f, .5f}) && !let_go(a), "duplicar no meio do arrasto copia a peça como está na cena, e não como o arrasto a mostrava");
    a.undo(), a.chosen = box;
    carry(a, grab, grab + Vec3{1.3f, 0, 0});
    check(a.choose("a") && !a.carrying() && same(a.shown().place(box).at, {3, -1.5f, .5f}) && !let_go(a) && a.scene() == with_box, "escolher outra pela lista no meio do arrasto põe a peça de volta");

    // O arrasto que gruda e faz a peça virar muda o lugar e o giro, e é um passo só.
    Scene crossed = yard();
    crossed.pieces["b"].fields.insert_or_assign("lugar.em", Vec3{4.25f, 2.25f, 1.5f}), crossed.pieces["b"].fields.insert_or_assign("lugar.giro", Vec3{0, 0, 90});
    Arrange b(crossed);
    b.chosen = "a";
    const Handles wall = *b.handles(View);
    const Vec3 hold = wall.origin + wall.move[0] * (wall.reach * .6f);
    check(carry(b, hold, hold + Vec3{2.1f, 0, 0}) && b.joined() && let_go(b) && field(b, "a", "lugar.giro") == Value(Vec3{0, 0, 90}) && field(b, "a", "lugar.em") == Value(Vec3{4.25f, -1.75f, 1.5f}), "arrastada até o ponto de encaixe da parede virada, a peça gruda e vira");
    check(b.undoable() == 1 && b.changes == 1 && b.undo() && b.scene() == crossed && !b.undo(), "e lugar e giro são um passo só do desfazer");

    // Quem desfaz com outra peça escolhida fica com a escolha.
    check(a.choose(box) && a.set("em", 2, "2").empty() && a.choose("b") && a.undo() && a.chosen == "b" && a.handles(View) && a.undo() && a.chosen == "b" && a.scene() == start, "desfazer não larga a escolha de uma peça que continua na cena");
}

// Cem passos misturados, sorteados com semente fixa; depois a volta por todos, e a ida de novo.
static void hundred(const std::filesystem::path& folder) {
    Flaws why;
    const auto street = Scene::load((folder / "rua.cena.toml").string(), why);
    if (!street) return check(false, "a rua do projeto não abriu");
    Arrange a(*street, folder.string(), "rua.cena.toml");
    check(a.save((folder / "comeco.cena.toml").string(), why), "a cena do começo foi gravada");
    std::mt19937 dice(43);
    const auto roll = [&](size_t n) { return size_t(dice() % n); };
    enum { Create, Copy, Erase, Move, Turn, Number, Kinds };
    static const char* const Names[Kinds] = {"criar", "duplicar", "apagar", "mover", "girar", "número"};
    static const char* const Places[] = {"0", "1,5", "-2.25", "3", "7,75", "-0.5", "12"};
    static const char* const Turns[] = {"0", "90", "45", "-30", "180", "15"};
    int made[Kinds] = {};
    std::vector<std::string> seen{a.scene().write()};      // a cena de cada passo, como iria para o arquivo
    bool one_each = true, nothing_loose = true, always_sound = true;
    for (int tries = 0; a.undoable() < 100 && tries < 5000; tries++) {
        const size_t before = a.undoable(), kind = roll(10);
        const auto list = a.rows();
        int what = Create;
        if (kind < 2 || list.size() < 4) a.look_at(), a.create(roll(a.offers().size()), View.x + 40 + float(roll(720)), View.y + 250 + float(roll(330)), View);
        else {
            a.choose(list[roll(list.size())].id), a.look_at(a.chosen);
            const auto h = a.handles(View);
            const int k = int(roll(3));
            if (kind == 2) what = Copy, a.duplicate();
            else if (kind == 3) { if (list.size() < 8) continue; what = Erase, a.erase(); }
            else if (kind < 6 && h) { what = Move; const Vec3 grab = h->origin + h->move[k] * (h->reach * .6f); if (carry(a, grab, grab + h->move[k] * ((float(roll(9)) - 4) * .7f))) let_go(a); }
            else if (kind < 8 && h) { what = Turn; const auto arc = h->arc(k, a.sight.eye()); if (carry(a, arc[arc.size() / 2], arc[roll(arc.size())])) let_go(a); }
            else if (what = Number; roll(2)) a.set("em", k, Places[roll(7)]);
            else a.set("giro", k, Turns[roll(6)]);
        }
        always_sound &= sound(a);
        const std::string now = a.scene().write();
        if (a.undoable() == before) { nothing_loose &= now == seen.back(); continue; }  // não mudou nada: não é passo
        one_each &= a.undoable() == before + 1 && now != seen.back();
        seen.push_back(now), made[what]++;
    }
    std::string count;
    for (int i = 0; i < Kinds; i++) count += std::string(Names[i]) + " " + std::to_string(made[i]) + (i + 1 < Kinds ? ", " : "");
    printf("cem passos: %s; a cena acabou com %zu peças\n", count.c_str(), a.scene().pieces.size());
    check(a.undoable() == 100 && seen.size() == 101, "cem passos que mudam a cena");
    check(one_each, "cada gesto que muda a cena é um passo só do desfazer: o arrasto que move e gira, a peça que nasce com forma, a que sai com as de dentro");
    check(nothing_loose, "e nada muda a cena sem virar passo");
    check(always_sound, "em nenhum momento a escolha ficou numa peça que não existe, nem sobrou quem aponte para o que saiu");
    for (int i = 0; i < Kinds; i++) check(made[i] >= 5, std::string("os cem passos têm de tudo: ") + Names[i] + " só veio " + std::to_string(made[i]) + " vezes");
    check(a.changes == 100, "a conta de mudanças acompanha");

    const Scene end = a.scene();
    check(a.save((folder / "fim.cena.toml").string(), why) && read_file(folder / "fim.cena.toml") == seen.back(), "a cena do fim foi gravada");
    bool back = true;
    always_sound = true;
    for (size_t i = 100; i-- > 0;) back &= a.undo() && a.scene().write() == seen[i] && a.undoable() == i, always_sound &= sound(a);
    check(back, "desfeitos um a um, cada passo devolve a cena que havia antes dele, letra por letra");
    check(always_sound, "e na volta a escolha também nunca ficou numa peça que não existe");
    check(!a.undo() && a.redoable() == 100 && a.scene() == *street, "depois dos cem, não há mais o que desfazer");
    check(a.save((folder / "volta.cena.toml").string(), why) && read_file(folder / "volta.cena.toml") == read_file(folder / "comeco.cena.toml") && !read_file(folder / "volta.cena.toml").empty(), "o arquivo gravado depois de desfazer tudo é igual ao do começo, byte a byte");
    for (size_t i = 1; i <= 100; i++) back &= a.redo() && a.scene().write() == seen[i], always_sound &= sound(a);
    check(back && always_sound && !a.redo() && a.scene() == end, "refeitos um a um, chegam à cena do fim");
    check(a.save((folder / "ida.cena.toml").string(), why) && read_file(folder / "ida.cena.toml") == read_file(folder / "fim.cena.toml"), "e o arquivo gravado depois de refazer tudo é igual ao do fim, byte a byte");
    check(a.changes == 300, "desfazer e refazer contam como mudança, para quem quer saber se há o que gravar");
}

// Quanto os passos guardados gastam de memória: sete passos por volta, criar, mover, girar, número, duplicar e apagar as duas, e a cena acaba como começou.
static void memory() {
#if defined(__GLIBC__)
    Arrange a(yard());
    const Vec2 spot = over(a, {3.2f, -1.7f, 0});
    const auto lap = [&] {
        a.create(1, spot.x, spot.y, View);
        const std::string wall = a.chosen;
        a.set("em", 0, "5"), a.set("giro", 2, "90"), a.set("em", 1, "-2,5"), a.duplicate(), a.erase(), a.chosen = wall, a.erase();
    };
    lap();
    const size_t first = a.undoable(), start = mallinfo2().uordblks;
    size_t first_hundred = 0;
    for (int i = 0; a.undoable() < 10000 && i < 2000; i++) { lap(); if (!first_hundred && a.undoable() >= first + 100) first_hundred = mallinfo2().uordblks - start; }
    const size_t all = mallinfo2().uordblks - start, steps = a.undoable() - first;
    printf("memória dos passos guardados: cem gastam %.0f KB; %zu gastam %.1f MB (%.0f bytes por passo)\n", double(first_hundred) / 1024, steps, double(all) / (1 << 20), double(all) / double(steps));
    check(a.undoable() == 10000 && steps > 9000 && all / steps < 16384, "dez mil passos cabem no teto, e cada um gasta pouco");
    for (int i = 0; i < 100; i++) lap();
    check(a.undoable() == 10000 && a.redoable() == 0 && a.scene() == yard(), "além do teto, o número de passos guardados não cresce mais");
    size_t undone = 0;
    while (a.undo()) undone++;
    check(undone == 10000 && sound(a), "e os dez mil que ficaram se desfazem");
#endif
}

int main(int argc, char** argv) {
    const std::filesystem::path folder = std::filesystem::path(argc > 1 ? argv[1] : ".") / "desfazer";
    std::filesystem::remove_all(folder);
    creating(), prefabs(folder), copying(), listing(folder), following(), hundred(folder), memory();
    printf("%d conferências, %d erros\n", done, errors);
    return errors ? 1 : 0;
}
