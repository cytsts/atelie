// SPDX-License-Identifier: MIT
#include "atelie/solids.h"

#include <chrono>
#include <utility>

namespace atelie {
namespace {

using Clock = std::chrono::steady_clock;
float since(Clock::time_point& t) { const auto now = Clock::now(); return std::chrono::duration<float>(now - std::exchange(t, now)).count(); }

struct Stood { Rigid at; Vec3 times; bool square; };        // o lugar partido em giro e escala; `square` falso: os eixos entortaram, e não há giro que sirva
Stood stand(const Affine& a) {
    const Vec3 l{length(a.x), length(a.y), length(a.z)};
    if (!(std::min({l.x, l.y, l.z}) > 0)) return {{{}, a.at}, l, false};
    const Vec3 x = a.x * (1 / l.x), y = a.y * (1 / l.y), z = a.z * (1 / l.z);
    if (std::max({std::fabs(dot(x, y)), std::fabs(dot(y, z)), std::fabs(dot(z, x))}) > 1e-3f) return {{{}, a.at}, l, false};
    const float side = dot(cross(x, y), z) < 0 ? -1.f : 1.f;  // espelhada: um giro não faz isso, uma escala negativa faz
    return {{from_axes(x, normalize(y - x * dot(x, y))), a.at}, {l.x, l.y, l.z * side}, true};
}

struct Model { Solid form; Vec3 low, high; std::optional<Shape> shape; std::string why; float most = 0; bool whole = false; };  // most: a maior escala em que ele aparece

}  // namespace

Solids::Solids(World& world, const Scene& whole, const Read& read, Flaws& flaws, const Put& like, float error) {
    if (whole.flat) { flaws.push_back({"", "", "é uma cena 2D, e esta é a física do 3D"}); return; }
    enum Kind { Whole, Box };
    struct Wanted { std::string id, file; Kind kind; Affine at; Vec3 size; };
    std::vector<Wanted> wanted;
    std::map<std::string, Model> models;
    const auto wrong = [&](const std::string& id, const char* field, std::string what) { flaws.push_back({id, field, std::move(what)}); };

    for (const auto& [id, p] : whole.pieces) {              // quem para o quê, e qual o maior tamanho de cada arquivo
        const std::string file = p.text("malha.arquivo"), form = p.text("colisao.forma", p.find("colisao.medida") ? "caixa" : "malha");
        if (form == "nenhuma" || (file.empty() && !p.find("colisao.forma") && !p.find("colisao.medida"))) continue;
        if (form != "malha" && form != "caixa") { wrong(id, "colisao.forma", "é \"malha\", \"caixa\" ou \"nenhuma\""); continue; }
        Wanted w{id, file, form == "caixa" ? Box : Whole, whole.place(id), {}};
        if (const Value* v = p.find("colisao.medida")) {
            const auto* n = v->as<Value::Numbers>();
            if (!n || n->size() != 3 || !(std::min({(*n)[0], (*n)[1], (*n)[2]}) > 0)) { wrong(id, "colisao.medida", "são três números maiores que zero, de ponta a ponta, em metros"); continue; }
            if (w.kind != Box) { wrong(id, "colisao.medida", "só vale com colisao.forma = \"caixa\""); continue; }
            w.size = {float((*n)[0]), float((*n)[1]), float((*n)[2])}, w.file.clear();
        } else if (file.empty()) { wrong(id, "colisao.forma", "sem malha.arquivo, diga a caixa com colisao.medida"); continue; }
        if (!w.file.empty()) {
            Model& m = models[w.file];
            m.most = std::max({m.most, length(w.at.x), length(w.at.y), length(w.at.z)}), m.whole |= w.kind == Whole;
        }
        wanted.push_back(std::move(w));
    }

    auto clock = Clock::now();
    for (auto& [file, m] : models) {
        const auto mesh = read(file, m.why);
        if (!mesh) { if (m.why.empty()) m.why = "não deu para ler"; continue; }
        reading += since(clock);
        m.form = solid(*mesh, m.whole && m.most > 0 ? error / m.most : 0);
        m.low = {INFINITY, INFINITY, INFINITY}, m.high = -m.low;
        for (const Vec3 p : m.form.points) for (int k = 0; k < 3; k++) m.low[k] = std::min(m.low[k], p[k]), m.high[k] = std::max(m.high[k], p[k]);
        if (m.whole && !m.form.triangles.empty()) {
            try { m.shape = Shape::mesh(m.form.points, m.form.triangles), shapes++, triangles += m.form.triangles.size() / 3; }
            catch (const std::invalid_argument& e) { m.why = e.what(); }
        }
        making += since(clock);
    }

    for (const auto& w : wanted) {
        const Model* m = w.file.empty() ? nullptr : &models[w.file];
        if (m && !m->why.empty()) { wrong(w.id, "malha.arquivo", m->why); continue; }
        if (m && m->form.triangles.empty()) continue;       // só folha: não para ninguém
        const Stood s = stand(w.at);
        Put put = like;
        put.motion = Motion::Fixed, put.at = s.at;
        try {
            std::optional<Shape> shape;
            if (w.kind == Box) {
                const Vec3 size = m ? m->high - m->low : w.size, middle = m ? (m->high + m->low) * .5f : Vec3{};
                if (!s.square) { wrong(w.id, "colisao.forma", "o pai está esticado de um lado e a caixa entortaria: use \"malha\""); continue; }
                shape = Shape::box({std::max(size.x * s.times.x, .01f), std::max(size.y * s.times.y, .01f), std::max(size.z * std::fabs(s.times.z), .01f)});
                put.at.t = w.at.apply(middle), shapes++;
            } else if (s.square) {
                shape = length(s.times - Vec3{1, 1, 1}) < 1e-5f ? *m->shape : m->shape->scaled(s.times);
            } else {                                        // torta: a forma é só dela
                std::vector<Vec3> points;
                for (const Vec3 p : m->form.points) points.push_back(w.at.turn(p));
                shape = Shape::mesh(points, m->form.triangles), shapes++, triangles += m->form.triangles.size() / 3;
            }
            const Body b = world.add(*shape, put);
            bodies.emplace(w.id, b), pieces.emplace(b, w.id);
            const Vec3 from = m ? m->low : w.size * -.5f, to = m ? m->high : w.size * .5f;
            for (int k = 0; k < 8; k++) {
                const Vec3 p = w.at.apply({k & 1 ? to.x : from.x, k & 2 ? to.y : from.y, k & 4 ? to.z : from.z});
                for (int i = 0; i < 3; i++) low[i] = std::min(low[i], p[i]), high[i] = std::max(high[i], p[i]);
            }
        } catch (const std::exception& e) { wrong(w.id, "colisao.forma", e.what()); }
    }
    placing = since(clock);
}

const std::string* Solids::piece(Body b) const { const auto i = pieces.find(b); return i == pieces.end() ? nullptr : &i->second; }

}  // namespace atelie
