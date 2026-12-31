// SPDX-License-Identifier: MIT
// As cenas de prova sem placa de vídeo: a malha inteira, o lugar das coisas e a cor do céu.
#include <cstdio>
#include <set>

#include "sky.h"
#include "world.h"

using namespace scenes;
static int errors = 0, done = 0;
static void check(bool ok, const char* what) { done++; if (!ok) errors++, printf("ERRO: %s\n", what); }

static uint64_t sum(const World& w) {                       // a mesma cena tem sempre a mesma soma
    uint64_t h = 1469598103934665603ull;
    const auto add = [&](const void* data, size_t size) { const auto* p = static_cast<const uint8_t*>(data); for (size_t k = 0; k < size; k++) h = (h ^ p[k]) * 1099511628211ull; };
    add(w.shape.v.data(), w.shape.v.size() * sizeof(Vertex)), add(w.shape.i.data(), w.shape.i.size() * 4);
    for (auto& g : w.groups) add(g.places.data(), g.places.size() * sizeof(Place));
    for (auto& m : w.meadows) add(m.places.data(), m.places.size() * sizeof(Place));
    return h;
}
static void mesh(const World& w) {
    const Shape& s = w.shape;
    bool finite = true, unit = true, known = true, inside = true;
    for (auto& v : s.v) {
        finite &= std::isfinite(v.p.x + v.p.y + v.p.z + v.uv.x + v.uv.y), unit &= std::fabs(length(v.n) - 1) < .01f, known &= (v.how & 255) <= uint32_t(Material::Grass);
    }
    for (uint32_t i : s.i) inside &= i < s.v.size();
    check(finite, "todo ponto tem lugar"), check(unit, "toda normal tem tamanho um"), check(known, "todo material existe"), check(inside, "todo triângulo aponta para pontos que existem");
    const auto fits = [&](const Model& m) { return m.count > 0 && m.count % 3 == 0 && m.first + size_t(m.count) <= s.i.size(); };
    bool whole = true, cells = true;
    for (auto& g : w.groups) whole &= fits(g.near) && fits(g.middle) && fits(g.far) && g.far.count <= g.near.count;
    for (auto& m : w.meadows) { size_t next = 0; for (auto& c : m.cells) cells &= c.first == next, next += c.count; cells &= fits(m.blade) && next == m.places.size(); }
    check(whole, "toda peça tem triângulos, e a de longe não pesa mais que a de perto"), check(cells, "as quadras de capim cobrem todas as moitas, sem repetir");
}
static void places(const World& w) {
    bool dry = true, on_ground = true;
    for (auto& m : w.meadows) if (m.reach < 100) for (auto& p : m.places) dry &= p.p.z > 0, on_ground &= std::fabs(p.p.z - ground(p.p.x, p.p.y)) < .01f;
    check(dry && on_ground, "o capim nasce no chão e no seco");
    const auto in_room = [&](Vec3 p) { const Vec3 q = inverse(w.room).apply(p); return std::fabs(q.x) < w.room_half.x && std::fabs(q.y) < w.room_half.y && q.z > 0 && q.z < w.room_half.z; };
    check(in_room(w.inside.eye) && !in_room(w.outside.eye), "uma câmera está na sala e a outra, fora");
    check(std::fabs(w.inside.eye.z - floor_at(w.inside.eye.x, w.inside.eye.y) - 1.55f) < .15f, "na sala se olha da altura de uma pessoa");
    check(floor_at(24, 48) < -2 && std::fabs(floor_at(17, 24.7f) - .62f) < .01f, "o lago é fundo e o trapiche fica acima dele");
    check(w.lamps.size() <= 8 && w.room_lamps.size() <= 8, "as luzes cabem no que a sombra lê");
}
static void walking(const World& w) {
    const Rigid to_house = inverse(w.room);
    const auto in_house = [&](Vec3 p) { const Vec3 q = to_house.apply({p.x, p.y, 0}); return std::fabs(q.x) < w.room_half.x && std::fabs(q.y) < w.room_half.y; };
    const auto go = [&](Vec3 from, float angle, int steps, auto each) { for (int k = 0; k < steps; k++) from = walk(w, from, {std::cos(angle) * .1f, std::sin(angle) * .1f, 0}), each(from); return from; };
    const auto toward = [&](Vec3 at) { return std::atan2(at.y - w.outside.eye.y, at.x - w.outside.eye.x); };
    bool kept = true, out = true, dry = true;
    int moved = 0;
    for (float a = 0; a < 6.28f; a += .39f) moved += length(go(w.inside.eye, a, 200, [&](Vec3 p) { kept &= in_house(p); }) - w.inside.eye) > 2;
    std::vector<float> ways{toward(w.room.t), toward({24, 48, 0})};                    // para a casa, para o meio do lago e em volta
    for (float a = 0; a < 6.28f; a += .39f) ways.push_back(a);
    for (float a : ways) go(w.outside.eye, a, 2500, [&](Vec3 p) { out &= !in_house(p), dry &= floor_at(p.x, p.y) > -.75f && std::hypot(p.x - 12, p.y - 30) < 161; });
    check(kept && moved >= 8, "na sala se anda, sem atravessar a parede"), check(out, "de fora não se entra pela parede"), check(dry, "não se anda para o fundo do lago nem para fora do vale");
}
static void light() {
    Sky noon, dusk, night;
    noon.compute(12), dusk.compute(17.6f), night.compute(0);
    const Vec3 up = noon.look(normalize(Vec3{.2f, .4f, .9f}));
    check(up.z > up.x * 1.5f && up.x > 0, "ao meio-dia o céu é azul");
    check(noon.light.x > 10 && dusk.light.x > dusk.light.z * 3 && dusk.light.x < noon.light.x, "no fim da tarde o sol é mais fraco e avermelhado");
    check(noon.night == 0 && night.night == 1 && night.light.x > 0 && night.light.z > night.light.x && night.light.z < .1f, "à noite sobra a luz azulada da lua");
    const Vec3 above = noon.on({0, 0, 1}), below = noon.on({0, 0, -1});
    check(above.z > below.z * 2 && below.x > 0, "a face virada para o céu recebe mais que a virada para o chão");
    bool good = true;
    for (float hour = 0; hour < 24; hour += .5f) { Sky s; s.compute(hour); for (auto& c : s.table) good &= std::isfinite(c.x + c.y + c.z) && c.x >= 0 && c.y >= 0 && c.z >= 0; good &= s.to_light.z > 0 && std::isfinite(s.light.x); }
    check(good, "em nenhuma hora o céu tem cor impossível");
}
int main() {
    const World w = build_world();
    mesh(w), places(w), walking(w), light();
    check(sum(w) == sum(build_world()), "a cena montada duas vezes é a mesma");
    printf("%d conferências, %d erros; %.1f milhões de pontos\n", done, errors, double(w.shape.v.size()) / 1e6);
    return errors != 0;
}
