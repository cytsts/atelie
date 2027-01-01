// SPDX-License-Identifier: MIT
// Achar caminho: cenas feitas aqui mesmo, com chão, parede, rampa, degrau, buraco e lugar sem saída, e cada caminho conferido contra a conta feita à mão.
#include <chrono>
#include <cstdio>
#include <cstring>
#include <functional>

#include "atelie/paths.h"

using namespace atelie;
static int errors = 0, done = 0;
static void check(bool ok, const std::string& what) { done++; if (!ok) errors++, printf("ERRO: %s\n", what.c_str()); }
static bool near(float a, float b, float by = 1e-3f) { return std::fabs(a - b) <= by; }
static bool near(Vec3 a, Vec3 b, float by = 1e-3f) { return near(a.x, b.x, by) && near(a.y, b.y, by) && near(a.z, b.z, by); }
static bool between(float low, float v, float high) { return v >= low && v <= high; }
static void refuses(const std::function<void()>& f, const std::string& what) {
    try { f(); } catch (const std::invalid_argument&) { done++; return; } catch (...) {}
    check(false, "recusa " + what);
}
static Body slab(World& w, Vec3 low, Vec3 high) { return w.add(Shape::box(high - low), {{{}, (low + high) * .5f}}); }  // uma caixa parada, dita pelos cantos
static void ground(World& w) { slab(w, {-10, -10, -1}, {10, 10, 0}); }  // 20 m por 20 m, com o topo em z = 0
static const Vec3 Low{-10, -10, -1}, High{10, 10, 5};
// Uma cunha fechada e oca, feita de triângulos: sobe de z = 0, em x = x0, até `height`, em x = x1.
static Body wedge(World& w, float x0, float x1, float y0, float y1, float height) {
    const std::vector<Vec3> p{{x0, y0, 0}, {x1, y0, 0}, {x1, y1, 0}, {x0, y1, 0}, {x1, y0, height}, {x1, y1, height}};
    const std::vector<uint32_t> t{0, 2, 1, 0, 3, 2, 0, 4, 5, 0, 5, 3, 1, 2, 5, 1, 5, 4, 0, 1, 4, 3, 5, 2};
    return w.add(Shape::mesh(p, t), {});
}

// Conferência que não passa pela grade: anda o caminho de 10 em 10 cm, e em cada ponto há chão embaixo e a cápsula de quem anda não encosta em nada.
static bool walks(const World& w, const Path& path, const Walker& who = {}) {
    const float lift = std::max(who.step, who.radius * (1 / std::cos(who.slope * float(M_PI) / 180) - 1)) + .03f, tall = who.height - lift;
    const Shape body = Shape::capsule(who.radius, tall);
    for (size_t i = 1; i < path.points.size(); i++) {
        const Vec3 from = path.points[i - 1], way = path.points[i] - from;
        const int parts = std::max(1, int(length(way) / .1f));
        for (int k = 0; k <= parts; k++) {
            const Vec3 p = from + way * (float(k) / float(parts));
            if (!w.ray(p + Vec3{0, 0, who.step + .05f}, {0, 0, -2 * who.step - .1f})) return false;
            if (!w.touching(body, {{}, {p.x, p.y, p.z + lift + tall / 2}}).empty()) return false;
        }
    }
    return !path.points.empty();
}
static float walked(const Path& path) {                     // o comprimento, somado aqui
    float all = 0;
    for (size_t i = 1; i < path.points.size(); i++) all += length(path.points[i] - path.points[i - 1]);
    return all;
}
static bool same(const std::optional<Path>& a, const std::optional<Path>& b) {  // até a última casa
    return a && b && a->points.size() == b->points.size() && !memcmp(a->points.data(), b->points.data(), a->points.size() * sizeof(Vec3)) && !memcmp(&a->length, &b->length, sizeof(float));
}

static void open_floor() {
    World w;
    ground(w);
    const Paths paths(w, Low, High, {}, .5f);
    check(paths.size() == 40 * 40, "num chão de 20 m, com detalhe de meio metro, são 40 por 40 lugares");
    const auto line = paths.find({-5, 0, 0}, {5, 0, 0});
    check(line && line->points.size() == 2 && near(line->points[0], {-5, 0, 0}) && near(line->points[1], {5, 0, 0}) && near(line->length, 10), "sem nada no meio, o caminho é a reta: dois pontos e 10 m");
    const auto slant = paths.find({-5.1f, .3f, 0}, {4.9f, -2.2f, 0});
    check(slant && slant->points.size() == 2 && near(slant->points[0], {-5.1f, .3f, 0}) && near(slant->points[1], {4.9f, -2.2f, 0}) && near(slant->length, std::sqrt(10 * 10 + 2.5f * 2.5f)), "e começa e acaba no ponto pedido, e não no meio da célula");
    check(line && walks(w, *line) && paths.valid(*line), "dá para andar por ele, e ele vale");
    const auto high = paths.find({-5, 0, .25f}, {5, 0, 3});
    check(high && near(high->points[0], {-5, 0, 0}) && near(high->points[1], {5, 0, 0}), "ponto dado acima do chão desce para ele");
    const auto here = paths.find({3, 3, 0}, {3, 3, 0});
    check(here && here->points.size() == 1 && here->length == 0 && paths.valid(*here), "quem já chegou recebe um ponto só");
    check(near(*paths.floor({3.1f, 2.2f, 1}), {3.1f, 2.2f, 0}) && !paths.floor({50, 0, 0}) && !paths.floor({0, NAN, 0}), "o chão mais perto é o que está embaixo, e longe de tudo não há");
    check(!paths.find({-5, 0, 0}, {50, 0, 0}) && !paths.find({0, 0, NAN}, {5, 0, 0}) && !paths.valid({}), "para fora do que foi olhado, ou sem ponto, não há caminho; e um caminho vazio não vale");
}

static void wall_end() {
    World w;
    ground(w);
    slab(w, {-.1f, -10, 0}, {.1f, 2.1f, 2});                 // uma parede de 20 cm que acaba em y = 2,1
    const Paths paths(w, Low, High, {}, .5f);
    const auto path = paths.find({-5, 0, 0}, {5, 0, 0});
    // Quem tem 30 cm de raio passa por x = 0 de y = 2,4 para cima: o menor caminho que existe é 2 × √(5² + 2,4²) = 11,09 m.
    // Na grade, o primeiro meio de célula livre é em y = 2,75. Vira-se em (-0,25, 2,75) e, no pior caso, uma célula depois de passar, em (0,75, 2,75):
    // √(4,75² + 2,75²) + 1 + √(4,25² + 2,75²) = 11,55 m.
    check(path && between(11.09f, path->length, 11.56f) && near(path->length, walked(*path)), "o caminho dá a volta na ponta da parede, com o comprimento da conta");
    check(path && walks(w, *path) && between(3, float(path->points.size()), 4), "anda-se por ele sem encostar, e com um ou dois cantos");
    bool around = path.has_value();
    for (size_t i = 1; path && i + 1 < path->points.size(); i++) around &= path->points[i].y >= 2.4f && std::fabs(path->points[i].x) < 2;
    check(around && near(path->points.front(), {-5, 0, 0}) && near(path->points.back(), {5, 0, 0}), "os cantos ficam depois da ponta, e as pontas são as pedidas");
    check(!walks(w, {{{-5, 0, 0}, {5, 0, 0}}, 10, 0}), "e a conferência daqui sabe reprovar: a reta atravessa a parede");
}

// O "pronto quando" da tarefa: o caminho desvia de uma parede recém-posta, e o antigo é dado como inválido.
static void new_wall() {
    World w;
    ground(w);
    Paths paths(w, Low, High, {}, .5f);
    const Vec3 from{-5, 0, 0}, to{5, 0, 0}, wall_low{-.1f, -3.1f, 0}, wall_high{.1f, 3.1f, 2}, fence_low{-9.1f, -.1f, 0}, fence_high{-6.9f, .1f, 2};
    const auto before = paths.find(from, to), far = paths.find({-8, -8, 0}, {-8, 8, 0});
    check(before && before->points.size() == 2 && near(before->length, 10) && far && far->points.size() == 2 && near(far->length, 16), "antes da parede, os dois caminhos são retas");

    const Body wall = slab(w, wall_low, wall_high);
    slab(w, fence_low, fence_high);                         // outra, no caminho de longe, de que ninguém avisa por enquanto
    const auto untold = paths.find(from, to);
    check(paths.valid(*before) && untold && untold->length < 11 && !walks(w, *untold), "enquanto ninguém avisa, a grade não sabe da parede, e o caminho ainda passa por ela");
    paths.changed(wall_low, wall_high);
    check(!paths.valid(*before), "avisada a parede, o caminho antigo é dado como inválido");
    const auto through = paths.find({-8, -8, 0}, {-8, 8, 0});
    check(paths.valid(*far) && through && through->length < 16.2f && !walks(w, *through), "o que passa longe dela continua valendo; e só a região avisada foi olhada de novo, porque a outra parede segue sem ser vista");

    const auto after = paths.find(from, to);
    // A parede vai até y = ±3,1: o menor desvio é 2 × √(5² + 3,4²) = 12,09 m. Pelo primeiro meio de célula livre, em y = ±3,75, virando no pior caso uma célula
    // depois de passar: √(4,75² + 3,75²) + 1 + √(4,25² + 3,75²) = 12,72 m.
    check(after && between(12.09f, after->length, 12.73f) && near(after->length, walked(*after)), "pedido de novo, o caminho desvia da parede recém-posta, com o comprimento da conta");
    bool around = after.has_value();
    for (size_t i = 1; after && i + 1 < after->points.size(); i++) around &= std::fabs(after->points[i].y) >= 3.4f;
    check(around && after->points.size() >= 3 && walks(w, *after) && !walks(w, *before) && paths.valid(*after), "passa depois da ponta, anda-se por ele, e pelo antigo já não");

    const Paths whole(w, Low, High, {}, .5f);
    check(whole.size() < paths.size() && same(whole.find(from, to), after), "olhar tudo de novo dá o mesmo desvio; e acha menos chão, porque vê a outra parede");
    paths.changed(fence_low, fence_high);
    const auto detour = paths.find({-8, -8, 0}, {-8, 8, 0});
    check(!paths.valid(*far) && paths.valid(*after) && detour && between(16.2f, detour->length, 16.5f) && walks(w, *detour), "avisada a outra, o de longe é que deixa de valer, e desvia");
    check(whole.size() == paths.size() && same(whole.find({-8, -8, 0}, {-8, 8, 0}), detour) && same(whole.find({-3, -7, 0}, {6, 8, 0}), paths.find({-3, -7, 0}, {6, 8, 0})), "e agora a grade refeita aos pedaços é igual à feita de uma vez");

    w.remove(wall), paths.changed(wall_low, wall_high);
    const auto again = paths.find(from, to);
    check(!paths.valid(*after) && again && again->points.size() == 2 && near(again->length, 10) && walks(w, *again), "tirada a parede, o desvio deixa de valer e a reta volta");

    for (int i = 0; i < 70; i++) paths.changed({8, 8, 0}, {8.1f, 8.1f, 1});
    check(!paths.valid(*again) && paths.valid(*paths.find(from, to)), "depois de mudanças demais para lembrar, o caminho velho é dado como inválido, mesmo longe delas");
}

static void ramp() {
    World w;
    ground(w);
    slab(w, {2, -2, 0}, {8, 2, 1});                         // um patamar de 1 m de altura
    const Body slope = wedge(w, -2, 2, -1, 1, 1);           // e a rampa que leva a ele: sobe 1 m em 4, uns 14 graus
    Paths paths(w, Low, High, {}, .5f);
    const auto height = [](float x) { return std::clamp((x + 2) / 4, 0.f, 1.f); };  // o chão ao longo de y = 0,25
    const auto path = paths.find({-8, .25f, 0}, {6, .25f, 1});
    // 6 m de chão, √(4² + 1²) = 4,12 m de rampa e 4 m de patamar: 14,12 m. O caminho corta os dois vincos por dentro, e por isso dá um pouco menos.
    check(path && between(14.02f, path->length, 14.13f) && walks(w, *path), "sobe a rampa até o patamar, com o comprimento da conta");
    bool on = path.has_value(), rising = on;
    for (size_t i = 0; path && i < path->points.size(); i++) {
        const Vec3 p = path->points[i];
        on &= near(p.y, .25f) && near(p.z, height(p.x), .01f), rising &= i == 0 || p.z >= path->points[i - 1].z;
    }
    check(on && rising && path->points.size() == 4, "cada ponto está na altura do chão dali, em linha reta na planta, com um canto em cada vinco");
    check(near(*paths.floor({0, 0, .6f}), {0, 0, .5f}, .01f) && near(*paths.floor({5, 0, 1.2f}), {5, 0, 1}), "o chão no meio da rampa está a meio metro, e no patamar, a um");

    w.remove(slope), paths.changed({-2, -1, 0}, {2, 1, 1});
    check(!paths.valid(*path) && !paths.find({-8, .25f, 0}, {6, .25f, 1}) && paths.find({3, .25f, 1}, {7, .25f, 1}), "sem a rampa não se chega: 1 m é mais que um degrau. Em cima do patamar ainda se anda");

    World steep;                                            // sobe 3 m em 2: 56 graus
    ground(steep), slab(steep, {2, -2, 0}, {8, 2, 3}), wedge(steep, 0, 2, -1, 1, 3);
    const Walker goat{.slope = 60};
    const Paths person(steep, Low, High, {}, .5f), animal(steep, Low, High, goat, .5f);
    const auto climb = animal.find({-4, .25f, 0}, {6, .25f, 3});
    check(!person.find({-4, .25f, 0}, {6, .25f, 3}) && climb && near(climb->points.back(), {6, .25f, 3}) && walks(steep, *climb, goat), "rampa de 56 graus: quem sobe até 45 não passa, e quem sobe até 60 passa");
}

static void steps() {
    World w;
    ground(w);
    slab(w, {2, -3, 0}, {6, 3, .25f});                      // um degrau de 25 cm
    const Paths paths(w, Low, High, {}, .5f);
    const auto path = paths.find({-4, .25f, 0}, {4, .25f, .25f});
    check(path && between(8, path->length, 8.3f) && near(path->points.back(), {4, .25f, .25f}) && walks(w, *path), "sobe um degrau de 25 cm, e acaba em cima dele");
    const auto down = paths.find({4, .25f, .25f}, {-4, .25f, 0});
    check(down && between(8, down->length, 8.3f) && near(down->points.back(), {-4, .25f, 0}), "e desce");

    World tall;
    ground(tall), slab(tall, {2, -3, 0}, {6, 3, .5f});      // e um de 50 cm
    const Walker giant{.step = .6f};
    const Paths person(tall, Low, High, {}, .5f), big(tall, Low, High, giant, .5f);
    const auto climb = big.find({-4, .25f, 0}, {4, .25f, .5f});
    check(!person.find({-4, .25f, 0}, {4, .25f, .5f}) && climb && near(climb->points.back(), {4, .25f, .5f}) && walks(tall, *climb, giant), "o de 50 cm é alto para quem sobe 30, e serve a quem sobe 60");
    check(person.find({-4, .25f, 0}, {8, .25f, 0}).has_value(), "quem não sobe dá a volta nele");
    const Walker cat{.radius = .1f, .height = 1};           // fino, cabe em pé junto do degrau, e a cápsula passaria por cima da quina: quem o segura é a conta da altura
    const Paths thin(tall, Low, High, cat, .5f);
    check(!thin.find({-4, .25f, 0}, {4, .25f, .5f}) && !thin.find({4, .25f, .5f}, {-4, .25f, 0}) && thin.find({-4, .25f, 0}, {1.75f, .25f, 0}), "o gato chega ao pé do degrau de 50 cm, mas não sobe nem desce");
}

static void hole() {
    World w;                                                // dois chãos separados por um vão de 2 m, com uma ponte de y = 4 a y = 6
    slab(w, {-10, -10, -1}, {-1, 10, 0}), slab(w, {1, -10, -1}, {10, 10, 0}), slab(w, {-1, 4, -1}, {1, 6, 0});
    Paths paths(w, Low, High, {}, .5f);
    check(paths.size() == 2 * 18 * 40 + 4 * 4, "no vão não há lugar de chão: são dois chãos de 18 por 40 e uma ponte de 4 por 4");
    const auto path = paths.find({-5, 0, 0}, {5, 0, 0});
    // Com o fio esticado pelas quinas da ponte, (-1, 4) e (1, 4): 2 × √(4² + 4²) + 2 = 13,31 m. Pelos meios das células da beira, em y = 4,25: 2 × √(3,75² + 4,25²) + 2,5 = 13,84 m.
    check(path && between(13.31f, path->length, 13.85f) && walks(w, *path), "o caminho vai pela ponte, com o comprimento da conta, e tem chão embaixo dele inteiro");
    bool over = path.has_value();
    for (size_t i = 0; path && i < path->points.size(); i++) over &= std::fabs(path->points[i].x) > 1 || between(4, path->points[i].y, 6);
    check(over && !walks(w, {{{-5, 0, 0}, {5, 0, 0}}, 10, 0}), "nenhum canto fica sobre o vão; e a conferência daqui reprova a reta, que cai nele");
    const auto edge = paths.find({-5, 0, 0}, {-.4f, -5, 0});
    check(edge && edge->points.size() == 2 && near(edge->points.back().x, -1.25f), "ponto dentro do vão: vai-se até o chão mais perto dele, na beira");
    slab(w, {-1, -6, -1}, {1, -4, 0}), paths.changed({-1, -6, -1}, {1, -4, 0});
    const auto other = paths.find({-5, -5, 0}, {5, -5, 0});
    check(paths.valid(*path) && other && other->points.size() == 2 && near(other->length, 10), "posta outra ponte, passa-se por ela em linha reta, e o caminho da primeira, que está longe, continua valendo");

    World corner;                                           // dois chãos que só se encostam por uma quina, na origem
    slab(corner, {-10, -10, -1}, {0, 0, 0}), slab(corner, {0, 0, -1}, {10, 10, 0});
    const Paths apart(corner, Low, High, {}, .5f);
    check(apart.size() == 2 * 20 * 20 && !apart.find({-3, -3, 0}, {3, 3, 0}) && apart.find({-3, -3, 0}, {-8, -1, 0}), "pela quina de um buraco não se passa: do outro lado dela não há chão");
}

static void dead_ends() {
    World w;
    ground(w);                                              // um quarto fechado, de x = 3 a 7 e y = -2 a 2
    const Body west = slab(w, {2.9f, -2.1f, 0}, {3.1f, 2.1f, 2});
    slab(w, {6.9f, -2.1f, 0}, {7.1f, 2.1f, 2}), slab(w, {2.9f, -2.1f, 0}, {7.1f, -1.9f, 2}), slab(w, {2.9f, 1.9f, 0}, {7.1f, 2.1f, 2});
    Paths paths(w, Low, High, {}, .5f);
    const auto inside = paths.find({4, .25f, 0}, {6, .25f, 0});
    check(!paths.find({-5, .25f, 0}, {5, .25f, 0}) && !paths.find({5, .25f, 0}, {-5, .25f, 0}), "para dentro de um quarto fechado não há caminho, nem de dentro para fora");
    check(inside && inside->points.size() == 2 && near(inside->length, 2), "lá dentro, anda-se");
    w.remove(west), slab(w, {2.9f, -2.1f, 0}, {3.1f, -.6f, 2}), slab(w, {2.9f, .6f, 0}, {3.1f, 2.1f, 2});  // a mesma parede, com uma porta de 1,2 m
    paths.changed({2.9f, -2.1f, 0}, {3.1f, 2.1f, 2});
    const auto door = paths.find({-5, .25f, 0}, {5, .25f, 0});
    check(door && door->points.size() == 2 && near(door->length, 10) && walks(w, *door), "aberta a porta, entra-se por ela em linha reta");

    World trap;                                             // um U aberto para o lado de x negativo: o fundo em x = 2, e os braços em y = ±3, de x = -2,1 a 2,1
    ground(trap), slab(trap, {1.9f, -3.1f, 0}, {2.1f, 3.1f, 2}), slab(trap, {-2.1f, 2.9f, 0}, {2.1f, 3.1f, 2}), slab(trap, {-2.1f, -3.1f, 0}, {2.1f, -2.9f, 2});
    const Paths around(trap, Low, High, {}, .5f);
    const auto out = around.find({0, .25f, 0}, {5, .25f, 0});
    // Quem não tivesse largura sairia por (-2,1, 2,9), contornaria a ponta do braço e seguiria por fora dele: 3,38 + 0,2 + 4,2 + 4,07 = 11,85 m.
    // Pelos meios de célula livres: (0, 0,25) → (-2,75, 2,25) → (-2,75, 3,75) → (2,75, 3,75) → (5, 0,25) = 3,40 + 1,5 + 5,5 + 4,16 = 14,56 m.
    check(out && between(11.85f, out->length, 14.57f) && walks(trap, *out), "do fundo de um beco sai-se pela boca e dá-se a volta, com o comprimento da conta");
    float least = 0;
    for (size_t i = 0; out && i < out->points.size(); i++) least = std::min(least, out->points[i].x);
    check(least <= -2.4f, "passando além da ponta do braço");
}

static void storeys() {
    World w;
    ground(w);
    slab(w, {-2, -10, 2.8f}, {2, 10, 3});                   // um passadiço a 3 m, com 2,8 m livres embaixo
    const std::vector<Vec3> rug{{5, 5, .02f}, {7, 5, .02f}, {7, 7, .02f}, {5, 7, .02f}};  // e um tapete sem espessura, 2 cm acima do chão
    w.add(Shape::mesh(rug, std::vector<uint32_t>{0, 1, 2, 0, 2, 3}), {});
    const Paths paths(w, Low, High, {}, .5f);
    check(paths.size() == 40 * 40 + 8 * 40, "o passadiço é mais um andar: 8 por 40 lugares além do chão. O chão embaixo do tapete não conta outra vez");
    check(near(*paths.floor({6, 6.2f, .02f}), {6, 6.2f, .02f}) && paths.find({-5, 6, 0}, {6, 6, .02f}).has_value(), "no tapete, pisa-se nele");
    const auto under = paths.find({-5, 0, 0}, {5, 0, 0}), over = paths.find({-1, -5, 3}, {1, 5, 3});
    check(under && under->points.size() == 2 && near(under->length, 10) && walks(w, *under), "por baixo dele passa-se em linha reta");
    check(over && over->points.size() == 2 && near(over->points[0], {-1, -5, 3}) && near(over->length, std::sqrt(104.f)), "e em cima dele anda-se também");
    check(near(*paths.floor({0, .2f, 3.2f}), {0, .2f, 3}) && near(*paths.floor({0, .2f, .1f}), {0, .2f, 0}), "o chão mais perto é o do andar em que se está");
    check(!paths.find({-5, 0, 0}, {0, 0, 3}) && !paths.find({0, 0, 3}, {-5, 0, 0}), "e de um andar ao outro, sem rampa, não se vai");

    World low;
    ground(low), slab(low, {-2, -3.1f, 1.2f}, {2, 3.1f, 1.4f});  // uma laje baixa, com 1,2 m livres embaixo: quem tem 1,8 m não cabe
    const Walker child{.radius = .2f, .height = 1};
    const Paths person(low, Low, High, {}, .5f), small(low, Low, High, child, .5f);
    const auto path = person.find({-5, 0, 0}, {5, 0, 0}), crawl = small.find({-5, 0, 0}, {5, 0, 0});
    // Em volta da laje, de quina a quina: 2 × √(3² + 3,1²) + 4 = 12,63 m. Pelos meios de célula livres fora da beira dela, em (±2,75, 3,75): 2 × √(2,25² + 3,75²) + 5,5 = 14,25 m.
    check(path && between(12.63f, path->length, 14.26f) && walks(low, *path), "quem não cabe embaixo da laje dá a volta nela, com o comprimento da conta");
    check(crawl && crawl->points.size() == 2 && near(crawl->length, 10) && walks(low, *crawl, child), "e quem tem 1 m passa por baixo, em linha reta");
    check(!person.floor({0, 0, 0}) && near(*person.floor({0, 0, 1.4f}), {0, 0, 1.4f}) && near(*small.floor({0, 0, 0}), {0, 0, 0}), "para quem está embaixo, o chão de cima da laje não serve: fica mais alto que um degrau");
}

static void doors() {
    World w;
    ground(w);                                              // uma parede de lado a lado, com uma porta de 90 cm no meio
    slab(w, {-.1f, -10, 0}, {.1f, -.45f, 2}), slab(w, {-.1f, .45f, 0}, {.1f, 10, 2});
    Paths fine(w, Low, High), coarse(w, Low, High, {}, .5f);
    const auto path = fine.find({-5, .125f, 0}, {5, .125f, 0});
    // Junto da parede ninguém cabe: no detalhe de meio metro são duas colunas de 40 lugares; no de 25 cm, quatro de 80, menos os oito do vão da porta.
    check(coarse.size() == 40 * 40 - 2 * 40 && fine.size() == 80 * 80 - 4 * 80 + 8, "o lugar junto da parede não conta como chão, a não ser no vão da porta");
    check(path && path->points.size() == 2 && near(path->length, 10) && walks(w, *path), "com o detalhe de sempre, de 25 cm, passa-se por uma porta de 90 cm");
    check(!coarse.find({-5, .125f, 0}, {5, .125f, 0}), "com detalhe de meio metro ela não é vista: a largura tem de passar de dois raios mais o detalhe");
    slab(w, {-.1f, -.45f, 0}, {.1f, 0, 2}), fine.changed({-.1f, -.45f, 0}, {.1f, 0, 2});
    check(!fine.valid(*path) && !fine.find({-5, .125f, 0}, {5, .125f, 0}), "fechada pela metade, ficam 45 cm, e quem tem 60 de largura não passa");
}

// Quem é mais fino que a célula cabe em pé dos dois lados de uma parede fina: o que o segura é a pergunta de andar de um meio ao outro.
static void thin() {
    World w;
    ground(w);
    slab(w, {-.01f, -3.1f, 0}, {.01f, 3.1f, 2});            // uma chapa de 2 cm, entre dois meios de célula
    const Walker cat{.radius = .1f, .height = 1};
    const Paths paths(w, Low, High, cat, .5f);
    const auto path = paths.find({-2, .25f, 0}, {2, .25f, 0});
    // A volta mais curta, rente à ponta, que está 2,95 m acima da reta: 2 × √(2² + 2,95²) = 7,13 m. Pelos meios de célula logo depois dela, em y = 3,25:
    // 2 × √(1,75² + 3²) + 0,5 = 7,45 m, ou √(1,75² + 3²) + 1 + √(1,25² + 3²) = 7,72 m virando uma célula depois.
    check(paths.size() == 40 * 40 && path && between(7.13f, path->length, 7.73f) && walks(w, *path, cat), "há chão dos dois lados da chapa fina, mas não se passa por ela: o caminho dá a volta");

    World post;
    ground(post), slab(post, {.1f, .1f, 0}, {.15f, .15f, 2});  // um poste de 5 cm, longe do meio da célula e das retas entre os meios
    const Walker mouse{.radius = .08f, .height = 1};
    const Paths field(post, Low, High, mouse, .5f);
    const auto dodge = field.find({-5.125f, -2.5f, 0}, {5.125f, 2.625f, 0});  // a reta entre os dois passa bem em cima do poste
    check(field.size() == 40 * 40 && dodge && dodge->points.size() > 2 && dodge->length < length(Vec3{10.25f, 5.125f, 0}) + .3f && walks(post, *dodge, mouse), "o poste não tira chão nenhum da grade, e mesmo assim o caminho alisado não esbarra nele");
}

static void hill() {
    World w;                                                // um terreno de 20 m que sobe 20 cm por metro, para x
    std::vector<float> h(21 * 21);
    for (int r = 0; r < 21; r++) for (int c = 0; c < 21; c++) h[size_t(r * 21 + c)] = .2f * float(c);
    w.add(Shape::terrain(h, 21, 1), {});
    const Paths paths(w, {0, 0, -1}, {20, 20, 6}, {}, .5f);
    const auto path = paths.find({2.25f, 10.25f, .45f}, {17.25f, 4.25f, 3.45f});
    // Num plano inclinado a reta continua reta: 15 m para x, 6 para y e 3 para cima.
    check(path && path->points.size() == 2 && near(path->points[1], {17.25f, 4.25f, 3.45f}, .01f) && near(path->length, std::sqrt(15 * 15 + 6 * 6 + 3 * 3.f), .01f) && walks(w, *path), "num terreno inclinado o caminho é a reta, na altura do chão");
}

static void refusals() {
    World w;
    ground(w);
    const auto make = [&](Vec3 low, Vec3 high, const Walker& who, float detail) { return [&w, low, high, who, detail] { Paths(w, low, high, who, detail); }; };
    refuses(make(High, Low, {}, .5f), "caixa de trás para a frente"), refuses(make(Low, {10, 10, NAN}, {}, .5f), "caixa que não é número"), refuses(make(Low, High, {}, 0), "detalhe zero");
    refuses(make(Low, High, {.radius = 0}, .5f), "quem não tem largura"), refuses(make(Low, High, {.height = .8f}, .5f), "quem é mais baixo que o degrau e dois raios"), refuses(make(Low, High, {.slope = 90}, .5f), "rampa em pé");
    refuses(make({-1e4f, -1e4f, 0}, {1e4f, 1e4f, 5}, {}, .25f), "área grande demais para o detalhe"), refuses(make(Low, High, {.step = -1}, .5f), "degrau negativo");
    // 1250 km por 10 cm: pela área seriam dois milhões de colunas, mas o lado estreito arredonda para uma inteira, e são cinco milhões.
    refuses(make({0, 0, 0}, {1.25e6f, .1f, 5}, {}, .25f), "faixa comprida e mais estreita que o detalhe");
    try { make({0, 0, 0}, {1.25e6f, .1f, 5}, {}, .25f)(); } catch (const std::invalid_argument& e) { check(strstr(e.what(), "quatro milhões de colunas") != nullptr, "e o teto é dito em colunas, a palavra do guia"); }
    Paths paths(w, Low, High, {}, .5f);
    const auto path = paths.find({-5, 0, 0}, {5, 0, 0});
    refuses([&] { paths.changed({0, 0, NAN}, {1, 1, 1}); }, "aviso de mudança com caixa que não é número"), refuses([&] { paths.changed({0, 0, 0}, {1, INFINITY, 1}); }, "nem com infinito");
    check(path && paths.valid(*path), "e o aviso recusado não invalida caminho nenhum");
}

// A mesma cena, feita duas vezes, dá os mesmos caminhos até a última casa. O número que sai junta todos os pontos.
static uint64_t maze() {
    World w;
    ground(w);
    for (int i = 0; i < 9; i++) slab(w, {float(i) * 2 - 8.1f, i % 2 ? -10.f : -7.1f, 0}, {float(i) * 2 - 7.9f, i % 2 ? 7.1f : 10.f, 2});  // paredes alternadas: um ziguezague
    wedge(w, -9.5f, -8.5f, -9.5f, -8.5f, .5f);
    const Paths paths(w, Low, High);
    uint64_t sum = 14695981039346656037u;
    for (int i = 0; i < 12; i++) {
        const auto path = paths.find({-9.25f, float(i) - 6, 0}, {9.25f, 5.5f - float(i), 0});  // contas exatas: o ponto pedido não depende de quem compila
        check(path && walks(w, *path), "atravessa o ziguezague");
        for (size_t k = 0; path && k < path->points.size(); k++) {
            uint32_t bits[3];
            memcpy(bits, &path->points[k], 12);
            for (const uint32_t v : bits) sum = (sum ^ v) * 1099511628211u;
        }
    }
    return sum;
}

// Um chão de 100 m: quanto demora fazer a grade e achar um caminho. O tempo é dito, e não conferido: depende da máquina.
static void large(float detail, bool walled) {
    using Clock = std::chrono::steady_clock;
    const auto since = [](Clock::time_point t) { return std::chrono::duration<float, std::milli>(Clock::now() - t).count(); };
    World w;
    slab(w, {-50, -50, -1}, {50, 50, 0});
    if (walled) for (int i = 0; i < 9; i++) slab(w, {float(i) * 10 - 40.1f, i % 2 ? -50.f : -40.f, 0}, {float(i) * 10 - 39.9f, i % 2 ? 40.f : 50.f, 3});
    auto clock = Clock::now();
    Paths paths(w, {-50, -50, -1}, {50, 50, 4}, {}, detail);
    const float making = since(clock);
    const Vec3 from{-48, -48.125f, 0}, to{48, 48.125f, 0};
    clock = Clock::now();
    const auto path = paths.find(from, to);
    const float finding = since(clock);
    const int side = int(100 / detail);
    check(walled || (paths.size() == size_t(side) * size_t(side) && path && path->points.size() == 2 && near(path->length, length(to - from), .01f)), "num chão de 100 m, a diagonal é uma reta só");
    check(path && walks(w, *path), "e anda-se por ela");
    clock = Clock::now();
    slab(w, {1.9f, 27, 0}, {2.1f, 33, 2}), paths.changed({1.9f, 27, 0}, {2.1f, 33, 2});  // uma parede de 6 m, longe do caminho
    const float changing = since(clock);
    check(path && paths.valid(*path) && same(paths.find(from, to), path), "uma parede nova longe do caminho não o invalida, nem o muda");
    printf("chão de 100 m, detalhe de %.2f m, %s: %zu lugares; grade em %.0f ms, caminho de %.0f m em %.2f ms, parede nova em %.2f ms\n", double(detail), walled ? "com nove paredes" : "vazio", paths.size(),
           double(making), double(path ? path->length : 0), double(finding), double(changing));
}

int main(int argc, char** argv) {
    open_floor(), wall_end(), new_wall(), ramp(), steps(), hole(), dead_ends(), storeys(), doors(), thin(), hill(), refusals();
    const uint64_t one = maze();
    check(one == maze(), "a mesma cena dá os mesmos caminhos, até a última casa");
    check(one == 0xe9691d087ff3200fu, "e o número é o que saiu com dois compiladores, com e sem otimizar. Muda ao trocar a versão do Jolt ou o jeito da grade, e aí se escreve o novo");
    large(.5f, false);
    if (argc > 1 && !strcmp(argv[1], "--medir")) large(.5f, true), large(.25f, false), large(.25f, true);  // para o guia: demora mais, e por isso não roda sempre
    printf("%d conferências, %d com erro; o ziguezague deu %016llx\n", done, errors, static_cast<unsigned long long>(one));
    return errors != 0;
}
