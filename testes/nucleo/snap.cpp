// SPDX-License-Identifier: MIT
// Alinhar: a grade, o giro exato de 90 em 90 graus, os pontos de encaixe lidos da cena e, o principal, dois módulos encostados não deixam fresta.
#include <algorithm>
#include <array>
#include <cstdio>
#include <cstring>
#include <random>

#include "atelie/commands.h"
#include "atelie/snap.h"

using namespace atelie;
static int errors = 0, done = 0;
static void check(bool ok, const std::string& what) { done++; if (!ok) errors++, printf("ERRO: %s\n", what.c_str()); }
static bool same(Vec3 a, Vec3 b) { return !memcmp(&a, &b, sizeof a); }  // bit a bit: nem o zero negativo passa
static bool near(Vec3 a, Vec3 b, float slack = 1e-5f) { return length(a - b) <= slack; }

static void grid() {
    Scene s;
    Grid g = grid_of(s);
    check(g.step == .5 && g.turn == 15, "sem a cena dizer, a grade é de 0,5 m e o giro de 15 em 15 graus");
    check(g.place(.74) == .5 && g.place(.76) == 1 && g.place(-1.3) == -1.5 && g.place(1000.2) == 1000, "o lugar vai para o múltiplo do passo mais perto");
    check(g.angle(22) == 15 && g.angle(23) == 30 && g.angle(-100) == -105 && g.angle(90) == 90, "e o giro para o múltiplo de 15 mais perto");
    s.self.fields.insert_or_assign("grade.passo", .25), s.self.fields.insert_or_assign("grade.giro", 5);
    g = grid_of(s);
    check(g.step == .25 && g.turn == 5 && g.place(.3) == .25 && g.angle(23) == 25, "o projeto diz o passo em [cena], com grade.passo e grade.giro");
    s.self.fields.insert_or_assign("grade.passo", 0), s.self.fields.insert_or_assign("grade.giro", -3);
    g = grid_of(s);
    check(g.step == 0 && g.place(.3) == .3 && g.turn == 15, "passo zero deixa livre, e um negativo não vale");
    s.self.fields.clear(), s.flat = true;
    check(grid_of(s).step == 0 && grid_of(s).turn == 15, "a cena 2D não tem passo de saída");
}

// Giro de 90 em 90 graus: os eixos são -1, 0 ou 1, sem sobra. Fora disso, a conta é a de antes.
static void quarter_turns() {
    constexpr float Degree = 3.14159265358979f / 180;
    bool whole = true, close = true, clean = true;
    for (const float x : {0.f, 90.f, 180.f, 270.f, -90.f, 450.f}) for (const float y : {0.f, 90.f, 180.f, -90.f}) for (const float z : {0.f, 90.f, 180.f, 270.f, -180.f, -36000.f}) {
        Piece p;
        p.fields.insert_or_assign("lugar.giro", Vec3{x, y, z}), p.fields.insert_or_assign("lugar.em", Vec3{1, 2, 3});
        const Affine a = own_place(p, false);
        const Quat q = axis_angle({0, 0, 1}, z * Degree) * axis_angle({0, 1, 0}, y * Degree) * axis_angle({1, 0, 0}, x * Degree);
        for (const auto& [axis, unit] : {std::pair{a.x, Vec3{1, 0, 0}}, {a.y, Vec3{0, 1, 0}}, {a.z, Vec3{0, 0, 1}}}) {
            int ones = 0;
            for (int k = 0; k < 3; k++) whole &= axis[k] == 0 || axis[k] == 1 || axis[k] == -1, clean &= !std::signbit(axis[k]) || axis[k] != 0, ones += axis[k] != 0;
            whole &= ones == 1, close &= near(axis, q.rotate(unit), std::fabs(z) > 1000 ? 5e-3f : 1e-5f);  // a conta de antes perdia a mão nos giros grandes
        }
        whole &= same(a.at, {1, 2, 3}) && dot(cross(a.x, a.y), a.z) == 1;
    }
    check(whole, "com giros de 90 em 90 graus, cada eixo da peça é um eixo da cena, exato"), check(clean, "e sem zero negativo"), check(close, "e é o mesmo giro de antes, só que sem sobra");
    Piece p;
    p.fields.insert_or_assign("lugar.giro", Vec3{0, 0, 90}), p.fields.insert_or_assign("lugar.escala", Vec3{2, 3, 4});
    const Affine scaled = own_place(p, false);
    check(same(scaled.x, {0, 2, 0}) && same(scaled.y, {-3, 0, 0}) && same(scaled.z, {0, 0, 4}), "a escala entra no eixo girado");
    p.fields.clear(), p.fields.insert_or_assign("lugar.giro", 90.);
    check(same(own_place(p, true).x, {0, 1, 0}) && same(own_place(p, true).y, {-1, 0, 0}), "na cena 2D também");
    p.fields.insert_or_assign("lugar.giro", Vec3{10, 20, 45});
    const Quat q = axis_angle({0, 0, 1}, 45 * Degree) * axis_angle({0, 1, 0}, 20 * Degree) * axis_angle({1, 0, 0}, 10 * Degree);
    check(same(own_place(p, false).x, q.rotate({1, 0, 0})) && same(own_place(p, false).z, q.rotate({0, 0, 1})), "um giro qualquer continua com a conta de antes, igual");
    p.fields.insert_or_assign("lugar.giro", Vec3{0, 0, 90.00001f});
    check(own_place(p, false).x.x != 0, "e 90,00001 não é 90");
}

// ---- os módulos de parede, feitos aqui: 4 m de comprido, 0,2 de grosso e 3 de alto, com um ponto de encaixe no meio de cada ponta ----
constexpr float Long = 4, Thick = .2f, Tall = 3;
static std::string vec(Vec3 v) { return Value(v).write(); }
static void wall(Editor& e, const std::string& id, Vec3 at, float turn, const std::string& parent = "") {
    const std::vector<std::string> lines = {
        "criar nome=\"Parede\" numero=\"" + id + "\" em=" + vec(at) + (parent.empty() ? "" : " pai=\"" + parent + "\""), "girar peca=\"" + id + "\" giro=" + vec({0, 0, turn}),
        "mudar peca=\"" + id + "\" campo=\"colisao.medida\" valor=" + vec({Long, Thick, Tall}),
        "mudar peca=\"" + id + "\" campo=\"encaixe.leste\" valor=[2, 0, 0, 1, 0, 0]", "mudar peca=\"" + id + "\" campo=\"encaixe.oeste\" valor=[-2, 0, 0, -1, 0, 0]"};
    if (const Answer a = e.run(lines); !a.ok) check(false, "a parede não foi criada: " + a.said);
}
// Os quatro cantos da face de uma ponta, na cena, em ordem: para comparar duas faces sem depender de por onde se começa.
static std::array<Vec3, 4> face(const Scene& s, const std::string& id, bool east, const Vec3 middle = {}) {
    const Affine place = s.place(id);
    std::array<Vec3, 4> corners;
    int n = 0;
    for (const float y : {-Thick / 2, Thick / 2}) for (const float z : {-Tall / 2, Tall / 2}) corners[size_t(n++)] = place.apply(middle + Vec3{east ? Long / 2 : -Long / 2, y, z});
    std::sort(corners.begin(), corners.end(), [](Vec3 a, Vec3 b) { return std::tie(a.x, a.y, a.z) < std::tie(b.x, b.y, b.z); });
    return corners;
}
static bool flush(const Scene& s, const std::string& a, bool a_east, const std::string& b, bool b_east, const Vec3 middle = {}) {
    const auto one = face(s, a, a_east, middle), other = face(s, b, b_east, middle);
    return !memcmp(one.data(), other.data(), sizeof one);
}
static const Socket* find(const std::vector<Socket>& all, const std::string& name) { for (const Socket& s : all) if (s.name == name) return &s; return nullptr; }
// Gruda pela porta de todos: os comandos. Diz o que o encaixe respondeu.
static std::optional<Join> stick(Editor& e, const std::string& id, float reach = .5f) {
    const auto j = join(e.scene(), id, reach);
    if (!j) return j;
    std::vector<std::string> lines{"mover peca=\"" + id + "\" em=" + j->at.write()};
    if (j->turn) lines.push_back("girar peca=\"" + id + "\" giro=" + j->turn->write());
    if (const Answer a = e.run(lines); !a.ok) check(false, "o encaixe deu um lugar que os comandos recusam: " + a.said);
    return j;
}

static void no_gap() {
    const Vec3 places[] = {{0, 0, 1.5f}, {4, -8, 1.5f}, {-12.5f, 3.5f, 0}, {1000.5f, -2000, 1.5f}, {.125f, .375f, 1.5f}, {-.0625f, 7.25f, 33.75f}, {8191.5f, -8191.5f, 0}};
    const float turns[] = {0, 90, 180, -90, 270};
    int tried = 0, bad_found = 0, bad_exact = 0, bad_flush = 0, bad_way = 0, bad_point = 0, bad_undo = 0, bad_turn = 0;
    for (const Vec3 place : places) for (const float b_turn : turns) for (const float a_turn : turns) for (const bool b_east : {true, false}) for (const bool a_east : {true, false}) {
        Editor e;
        wall(e, "b", place, b_turn);
        const Socket target = *find(sockets(e.scene(), "b"), b_east ? "leste" : "oeste");
        Piece turned;
        turned.fields.insert_or_assign("lugar.giro", Vec3{0, 0, a_turn});
        const Vec3 end = own_place(turned, false).turn({a_east ? Long / 2 : -Long / 2, 0, 0});
        wall(e, "a", target.at + Vec3{.25f, -.125f, .125f} - end, a_turn);  // a ponta escolhida de A chega perto da ponta de B, e não em cima
        const Scene before = e.scene();
        const auto j = stick(e, "a");
        tried++;
        float nearest = INFINITY;                           // deitada em cima da outra, as duas pontas ficam à mesma distância, e qualquer uma serve
        for (const Socket& mine : sockets(before, "a")) for (const Socket& other : sockets(before, "b")) nearest = std::min(nearest, length(mine.at - other.at));
        if (!j || j->other.piece != "b" || j->mine.piece != "a" || length(j->mine.at - j->other.at) != nearest || nearest > .31f) { bad_found++; continue; }
        const bool a_end = j->mine.name == "leste", b_end = j->other.name == "leste";
        bad_exact += !j->exact;
        const auto mine = sockets(e.scene(), "a");
        const Socket& now = *find(mine, j->mine.name);
        bad_point += !same(now.at, j->other.at), bad_way += !(now.way.x == -j->other.way.x && now.way.y == -j->other.way.y && now.way.z == -j->other.way.z);
        bad_flush += !flush(e.scene(), "a", a_end, "b", b_end);
        const float turn = float((*e.scene().pieces.at("a").find("lugar.giro")->as<Value::Numbers>())[2]);
        bad_turn += turn != std::round(turn / 90) * 90 || turn <= -180 || turn > 270;
        e.undo();
        bad_undo += !(e.scene() == before);
    }
    printf("%d encaixes de duas paredes de 4 m, em %zu lugares e todos os giros de 90 graus\n", tried, std::size(places));
    check(tried == 700 && !bad_found, "perto da ponta de outra parede, a parede acha o par de pontos certo: falhou em " + std::to_string(bad_found));
    check(!bad_exact && !bad_point, "os dois pontos ficam no mesmo lugar, bit a bit: falhou em " + std::to_string(bad_exact + bad_point));
    check(!bad_way, "e as direções ficam opostas, exatas: falhou em " + std::to_string(bad_way));
    check(!bad_flush, "dois módulos encostados não deixam fresta: os quatro cantos das duas faces são os mesmos, bit a bit. Falhou em " + std::to_string(bad_flush));
    check(!bad_turn, "o giro que sobra é um número redondo: falhou em " + std::to_string(bad_turn));
    check(!bad_undo, "e um desfazer devolve a cena de antes: falhou em " + std::to_string(bad_undo));
}

// Uma fileira: cada parede gruda na anterior. Ao fim de cem, a última ponta está a 400 m, sem um bit de sobra.
static void row() {
    Editor e;
    wall(e, "p0", {-200, 3.5f, 1.5f}, 0);
    bool tight = true;
    for (int i = 1; i < 100; i++) {
        const std::string id = "p" + std::to_string(i), last = "p" + std::to_string(i - 1);
        wall(e, id, Vec3{-200 + 4.f * float(i) + .3f, 3.7f, 1.4f}, i % 2 ? 180.f : 0.f);  // uma sim, uma não, vem virada
        const auto j = stick(e, id);
        tight &= j && j->exact && !j->turn && flush(e.scene(), id, i % 2, last, i % 2);
    }
    check(tight, "numa fileira de cem paredes, nenhuma junta tem fresta");
    check(same(face(e.scene(), "p99", false)[0], {198, 3.5f - Thick / 2, 0}) && same(e.scene().place("p99").at, {196, 3.5f, 1.5f}), "e a última acaba onde a conta à mão diz");
}

// Fora dos números que o computador guarda inteiros, nem sempre existe um lugar que feche a conta. O encaixe diz a verdade, e a sobra é de um passo do número.
static void honest() {
    std::mt19937 dice(42);
    std::uniform_real_distribution<float> far(-300, 300), close(-3, 3);  // perto da origem, a ponta da parede pesa mais que o lugar, e a conta fecha menos
    int exact = 0, lied = 0, wide = 0;
    for (int i = 0; i < 400; i++) {
        Editor e;
        const Vec3 place = !i ? Vec3{.1f, .3f, 1.5f} : i % 2 ? Vec3{far(dice), far(dice), far(dice)} : Vec3{close(dice), close(dice), close(dice)};
        wall(e, "b", place, 90.f * float(i % 4));
        const Socket target = *find(sockets(e.scene(), "b"), "leste");
        wall(e, "a", target.at + target.way * 2.1f + Vec3{0, 0, .2f}, 90.f * float(i % 4));
        const auto j = stick(e, "a");
        if (!j) { lied++; continue; }
        const Socket now = *find(sockets(e.scene(), "a"), "oeste");
        exact += j->exact, lied += j->exact != same(now.at, target.at);
        for (int k = 0; k < 3; k++) {                       // o maior número da conta: o lugar do ponto, o da peça ou a meia parede
            const float most = std::max({std::fabs(target.at[k]), std::fabs(e.scene().place("a").at[k]), Long / 2});
            wide += std::fabs(now.at[k] - target.at[k]) > std::nextafter(most, INFINITY) - most;
        }
        if (j->exact) lied += !flush(e.scene(), "a", false, "b", true);
    }
    printf("em 400 lugares quaisquer, %d encaixes exatos\n", exact);
    check(!lied, "o encaixe diz certo quando os pontos ficaram iguais, e então as faces também ficam: errou em " + std::to_string(lied));
    check(!wide, "quando não há número que feche, a sobra não passa de um passo do maior número da conta: passou em " + std::to_string(wide));
    check(exact > 100 && exact < 380, "o teste tem de ver os dois casos: " + std::to_string(exact));
}

static void sockets_and_flaws() {
    Editor e;
    wall(e, "casa", {10, 0, 0}, 90), wall(e, "muro", {2, 0, 0}, 90, "casa");
    Flaws flaws;
    auto all = sockets(e.scene(), "casa", &flaws);
    check(all.size() == 4 && flaws.empty(), "os pontos da peça e os do que está nela");
    const auto own = sockets(e.scene(), "muro");
    check(own.size() == 2 && own[0].piece == "muro" && own[0].name == "leste" && own[1].name == "oeste", "de uma peça só, os dela, em ordem de nome");
    check(same(own[0].at, {8, 2, 0}) && same(own[0].way, {-1, 0, 0}) && same(own[1].at, {12, 2, 0}) && same(own[1].way, {1, 0, 0}), "no lugar e na direção da cena, contando o pai");
    check(sockets(e.scene(), "nenhuma").empty(), "peça que não existe não tem ponto");
    wall(e, "longe", {-30, 0, 0}, 0);
    check(sockets(e.scene(), "").size() == 6 && sockets(e.scene(), "casa").size() == 4, "sem dizer a peça, vêm os de todas");

    const std::pair<const char*, const char*> bad[] = {{"[1, 0, 0, 1, 0]", "seis números"}, {"[1, 0, 0, 0, 0, 0]", "para onde aponta"}, {"\"leste\"", "seis números"}, {"3", "seis números"}, {"[1, 0, 0, 1, 0, 0, 0]", "seis números"}};
    for (const auto& [value, said] : bad) {
        Editor wrong;
        wall(wrong, "p", {}, 0);
        check(wrong.run("mudar peca=\"p\" campo=\"encaixe.torto\" valor=" + std::string(value)).ok, "a cena guarda o campo, como qualquer outro");
        const auto rest = sockets(wrong.scene(), "p", &flaws);
        check(rest.size() == 2 && flaws.size() == 1 && flaws[0].piece == "p" && flaws[0].field == "encaixe.torto" && flaws[0].what.find(said) != std::string::npos, std::string("ponto de encaixe que não serve é dito, e o resto entra: ") + value);
        flaws.clear();
    }

    // Ida e volta: o que se grava se lê igual, e os pontos são os mesmos.
    const std::string text = e.scene().write();
    Flaws read;
    const auto back = Scene::read(text, read);
    check(back && read.empty() && back->write() == text && text.find("encaixe.leste = [2, 0, 0, 1, 0, 0]\n") != std::string::npos, "a cena com pontos de encaixe se grava e se lê igual");
    const auto again = back ? sockets(*back, "casa") : std::vector<Socket>{};
    check(again.size() == all.size() && std::equal(all.begin(), all.end(), again.begin(), [](const Socket& a, const Socket& b) { return a.piece == b.piece && a.name == b.name && same(a.at, b.at) && same(a.way, b.way); }), "e os pontos lidos de volta são os mesmos");
}

static void choices() {
    Editor e;
    wall(e, "b", {0, 0, 1.5f}, 0), wall(e, "a", {4.75f, 0, 1.5f}, 0);
    check(!join(e.scene(), "a", .5f) && join(e.scene(), "a", 1), "longe demais não gruda: o alcance é de quem chama");
    check(!join(e.scene(), "nenhuma") && !join(Scene{}, "a"), "sem a peça, ou sem pontos, não há encaixe");
    wall(e, "c", {0, 4, 1.5f}, 0);
    e.run("mover peca=\"a\" em=[4.25, 0.25, 1.5]");
    const auto near_b = join(e.scene(), "a", 10);
    check(near_b && near_b->other.piece == "b" && near_b->mine.name == "oeste" && !near_b->turn, "de dois pontos ao alcance, vale o mais perto, e quem já está virada certo não vira");
    check(!join(e.scene(), "b", .1f) && join(e.scene(), "b", 10)->other.piece == "a", "os pontos da própria peça não contam");

    // Empilhar: o ponto de baixo de uma em cima do ponto de cima da outra. Não pede giro, e por isso gruda; deitar a peça, não.
    e.run("mudar peca=\"b\" campo=\"encaixe.topo\" valor=[0, 0, 1.5, 0, 0, 1]"), e.run("mudar peca=\"a\" campo=\"encaixe.base\" valor=[0, 0, -1.5, 0, 0, -1]");
    e.run("mover peca=\"a\" em=[0.125, 0.25, 4.75]"), e.run("girar peca=\"a\" giro=[0, 0, 30]");
    const auto stacked = stick(e, "a");
    check(stacked && stacked->mine.name == "base" && stacked->other.name == "topo" && !stacked->turn && stacked->exact && same(e.scene().place("a").at, {0, 0, 4.5f}), "uma peça gruda em cima da outra sem virar");
    e.run("mudar peca=\"a\" campo=\"encaixe.base\" valor=[0, 0, -1.5, 0, 0, 1]"), e.run("mover peca=\"a\" em=[0.125, 0.25, 4.75]");
    check(!join(e.scene(), "a", .6f), "par que só fecha deitando a peça não serve");
    Editor tilted;
    wall(tilted, "b", {0, 0, 1.5f}, 0), wall(tilted, "a", {4.25f, 0, 1.5f}, 0);
    check(join(tilted.scene(), "a") && tilted.run("mudar peca=\"a\" campo=\"encaixe.oeste\" valor=[-2, 0, 0, -1, 0, 1]").ok && !join(tilted.scene(), "a"), "nem o ponto que aponta meio para cima, contra um que aponta de lado");

    // Dentro de um pai virado de qualquer jeito a conta do ângulo deixa sobra, e o giro que sai é o número limpo: 90, e não 89,99999.
    int clean = 0, tried = 0;
    for (float lean = 1; lean < 360; lean += 6.5f, tried++) {
        Editor leaning;
        leaning.run("criar nome=\"Grupo\" numero=\"grupo\" em=[3, 1, 0]"), leaning.run("girar peca=\"grupo\" giro=" + vec({0, 0, lean}));
        wall(leaning, "b", {0, 0, 1.5f}, 90, "grupo"), wall(leaning, "a", {.25f, -4.25f, 1.5f}, 0, "grupo");
        const auto j = stick(leaning, "a", 10);
        clean += j && j->mine.name == "oeste" && j->other.name == "oeste" && j->turn && *j->turn == Value(Vec3{0, 0, -90}) && length(leaning.scene().place("a").apply({-2, 0, 0}) - leaning.scene().place("b").apply({-2, 0, 0})) < 1e-5f;
    }
    check(clean == tried && tried == 56, "num pai virado de qualquer jeito, a peça vira 90 graus certos: " + std::to_string(clean) + " de " + std::to_string(tried));

    // Com pai: a peça gruda contando o lugar e o giro dele.
    Editor nested;
    wall(nested, "b", {6, -2, 1.5f}, 90), nested.run("criar nome=\"Grupo\" numero=\"grupo\" em=[10, 20, 0]"), nested.run("girar peca=\"grupo\" giro=[0, 0, -90]");
    wall(nested, "a", {21.75f, -3.75f, 1.25f}, 0, "grupo");
    const auto inside = stick(nested, "a");
    check(inside && inside->exact && inside->turn && flush(nested.scene(), "a", inside->mine.name == "leste", "b", inside->other.name == "leste"), "dentro de um pai virado, o encaixe também fecha sem fresta");

    // Peça pronta: os pontos estão na original, e cada cópia os tem.
    Library library("");
    Editor module;
    module.run("criar nome=\"Corpo\" numero=\"corpo\" em=[0, 0, 1.5]"), module.run("mudar peca=\"corpo\" campo=\"encaixe.leste\" valor=[2, 0, 0, 1, 0, 0]"), module.run("mudar peca=\"corpo\" campo=\"encaixe.oeste\" valor=[-2, 0, 0, -1, 0, 0]");
    library.put("pecas/parede.cena.toml", module.scene());
    Editor street({}, &library, "rua.cena.toml");
    check(street.run("usar arquivo=\"pecas/parede.cena.toml\" numero=\"um\" em=[-3.5, 2, 0]").ok && street.run("usar arquivo=\"pecas/parede.cena.toml\" numero=\"dois\" em=[0.75, 2.25, 0.25]").ok && street.run("girar peca=\"dois\" giro=[0, 0, 180]").ok, "duas cópias da parede pronta");
    Flaws flaws;
    Scene all = library.whole(street.scene(), "rua.cena.toml", flaws);
    const auto ready = join(all, "dois");
    check(flaws.empty() && ready && ready->mine.piece == "dois/corpo" && ready->mine.name == "leste" && ready->other.piece == "um/corpo" && ready->exact && !ready->turn, "a peça pronta gruda pelos pontos que a original declara");
    if (ready) street.run("mover peca=\"dois\" em=" + ready->at.write());
    all = library.whole(street.scene(), "rua.cena.toml", flaws);
    check(flush(all, "dois/corpo", true, "um/corpo", true) && same(all.place("dois").at, {.5f, 2, 0}), "e fica sem fresta");

    // Na cena 2D, o ponto tem quatro números, e o lugar que volta tem dois.
    Scene flat;
    flat.flat = true;
    Piece tile;
    tile.fields = {{"lugar.em", Vec2{64, 32}}, {"encaixe.direita", Value::Numbers{16, 0, 1, 0}}, {"encaixe.esquerda", Value::Numbers{-16, 0, -1, 0}}};
    flat.pieces["um"] = tile, tile.fields.insert_or_assign("lugar.em", Vec2{99, 35}), tile.fields.insert_or_assign("lugar.giro", 90.), flat.pieces["dois"] = tile;
    const auto tiles = join(flat, "dois", 40);
    check(tiles && tiles->exact && tiles->at == Value(Vec2{96, 32}) && tiles->turn && *tiles->turn == Value(0.), "na cena 2D, o azulejo gruda no vizinho");
}

int main() {
    grid(), quarter_turns(), sockets_and_flaws(), no_gap(), row(), honest(), choices();
    printf("%d conferências, %d erros\n", done, errors);
    return errors ? 1 : 0;
}
