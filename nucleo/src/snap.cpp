// SPDX-License-Identifier: MIT
#include "atelie/snap.h"

#include <array>

namespace atelie {
constexpr std::string_view Part = "encaixe.";
constexpr double Degree = 3.14159265358979323846 / 180;

Grid grid_of(const Scene& s) {
    Grid g;
    if (s.flat) g.step = 0;
    const auto given = [&](const char* field, double& to) { if (const double v = s.self.number(field, to); std::isfinite(v) && v >= 0) to = v; };
    given("grade.passo", g.step), given("grade.giro", g.turn);
    return g;
}

// A peça `id` está em `top`, ou é ela: pelo pai, ou por ser de dentro de uma peça pronta que está.
static bool within(const Scene& s, std::string_view id, std::string_view top) {
    size_t left = s.pieces.size() + 1;                      // numa cena com defeito, os pais podem dar a volta
    for (auto i = s.pieces.find(id); i != s.pieces.end() && left--; i = s.pieces.find(i->second.parent)) if (i->first == top) return true;
    return false;
}
// Onde a peça fica na cena com a peça `moved` posta em `own`: a mesma conta, na mesma ordem, de `Scene::place`. É por ela que se confere o encaixe.
static Affine place_with(const Scene& s, std::string_view id, std::string_view moved, const Affine& own) {
    Affine a;
    size_t left = s.pieces.size();
    for (auto i = s.pieces.find(id); i != s.pieces.end() && left--; i = s.pieces.find(i->second.parent)) a = (i->first == moved ? own : own_place(i->second, s.flat)) * a;
    return a;
}
// Os pontos que a própria peça declara, ainda na medida dela.
struct Own { std::string name; Vec3 at, way; };
static std::vector<Own> declared(const Scene& s, const std::string& id, const Piece& p, Flaws* flaws) {
    std::vector<Own> found;
    const size_t half = s.flat ? 2 : 3;
    for (auto i = p.fields.lower_bound(Part); i != p.fields.end() && i->first.starts_with(Part); ++i) {
        const auto* n = i->second.as<Value::Numbers>();
        Own o{i->first.substr(Part.size()), {}, {}};
        if (n && n->size() == 2 * half) for (size_t k = 0; k < half; k++) o.at[int(k)] = float((*n)[k]), o.way[int(k)] = float((*n)[half + k]);
        if (n && n->size() == 2 * half && length(o.way) > 1e-6f) { found.push_back(std::move(o)); continue; }
        if (flaws) flaws->push_back({id, i->first, s.flat ? "são quatro números: o lugar [x, y] e para onde aponta [dx, dy], a partir da peça" : "são seis números: o lugar [x, y, z] e para onde aponta [dx, dy, dz], a partir da peça"});
    }
    return found;
}
static void add(std::vector<Socket>& to, const Scene& s, const std::string& id, const Piece& p, const Affine& place, Flaws* flaws) {
    for (Own& o : declared(s, id, p, flaws)) to.push_back({id, std::move(o.name), place.apply(o.at), normalize(place.turn(o.way))});
}
std::vector<Socket> sockets(const Scene& whole, std::string_view piece, Flaws* flaws) {
    std::vector<Socket> found;
    for (const auto& [id, p] : whole.pieces) if (p.fields.lower_bound(Part) != p.fields.end() && (piece.empty() || within(whole, id, piece))) add(found, whole, id, p, whole.place(id), flaws);
    return found;
}

using Three = std::array<double, 3>;
using Matrix = std::array<Three, 3>;                        // por linha
static Matrix inverse(const Affine& a) {                    // do giro e da escala; zero se a peça foi achatada
    const Matrix m{{{a.x.x, a.y.x, a.z.x}, {a.x.y, a.y.y, a.z.y}, {a.x.z, a.y.z, a.z.z}}};
    const auto minor = [&](int r, int c) { const int r1 = (r + 1) % 3, r2 = (r + 2) % 3, c1 = (c + 1) % 3, c2 = (c + 2) % 3; return m[size_t(r1)][size_t(c1)] * m[size_t(r2)][size_t(c2)] - m[size_t(r1)][size_t(c2)] * m[size_t(r2)][size_t(c1)]; };
    const double det = m[0][0] * minor(0, 0) + m[0][1] * minor(0, 1) + m[0][2] * minor(0, 2);
    Matrix out{};
    if (std::fabs(det) > 1e-30) for (int r = 0; r < 3; r++) for (int c = 0; c < 3; c++) out[size_t(r)][size_t(c)] = minor(c, r) / det;
    return out;
}
static Three times(const Matrix& m, Three v) { Three r; for (size_t k = 0; k < 3; k++) r[k] = m[k][0] * v[0] + m[k][1] * v[1] + m[k][2] * v[2]; return r; }
static Three wide(Vec3 v) { return {double(v.x), double(v.y), double(v.z)}; }
static Three unit(Three v) { const double l = std::sqrt(v[0] * v[0] + v[1] * v[1] + v[2] * v[2]); return l > 1e-30 ? Three{v[0] / l, v[1] / l, v[2] / l} : Three{0, 0, 1}; }

// Quantos graus a peça vira, em torno do eixo de pé do pai, para `from` ficar igual a `to`, os dois já na medida do pai. Vazio se só virar não resolve.
static std::optional<double> swing(Three from, Three to) {
    if (from[0] * to[0] + from[1] * to[1] + from[2] * to[2] > 1 - 1e-9) return 0.;
    const double flat_from = std::hypot(from[0], from[1]), flat_to = std::hypot(to[0], to[1]);
    if (std::fabs(from[2] - to[2]) > 1e-4 || flat_from < 1e-4 || flat_to < 1e-4) return std::nullopt;
    return std::atan2(from[0] * to[1] - from[1] * to[0], from[0] * to[0] + from[1] * to[1]) / Degree;
}

std::optional<Join> join(const Scene& whole, const std::string& piece, float reach) {
    const auto me = whole.pieces.find(piece);
    if (me == whole.pieces.end()) return std::nullopt;
    std::vector<Socket> mine, others;
    for (const auto& [id, p] : whole.pieces) if (p.fields.lower_bound(Part) != p.fields.end()) add(within(whole, id, piece) ? mine : others, whole, id, p, whole.place(id), nullptr);
    const Affine parent = whole.place(me->second.parent);
    const Matrix to_parent = inverse(parent);
    const Socket *a = nullptr, *b = nullptr;
    double turned = 0;
    float best = reach;
    for (const Socket& m : mine) for (const Socket& o : others) {
        const float far = length(m.at - o.at);
        if (far > best || (a && far == best)) continue;
        const auto degrees = swing(unit(times(to_parent, wide(m.way))), unit(times(to_parent, wide(-o.way))));
        if (degrees) a = &m, b = &o, turned = *degrees, best = far;
    }
    if (!a) return std::nullopt;

    std::optional<Value> new_turn;
    Piece now = me->second;
    const size_t last = whole.flat ? 0 : 2;                 // qual número do giro é o do eixo de pé
    if (std::fabs(turned) > 1e-9) {
        Value::Numbers turn(whole.flat ? 1 : 3, 0.);
        const Value* had = now.find("lugar.giro");
        if (const auto* n = had ? had->as<double>() : nullptr) turn[0] = *n;
        if (const auto* list = had ? had->as<Value::Numbers>() : nullptr) for (size_t k = 0; k < std::min(turn.size(), list->size()); k++) turn[k] = (*list)[k];
        double z = turn[last] + turned;
        if (const double clean = std::round(z / 15) * 15; std::fabs(z - clean) < 1e-3) z = clean;  // a conta do ângulo deixa sobra: 89,99999 é 90
        while (z > 180) z -= 360;
        while (z <= -180) z += 360;
        turn[last] = z;
        if (whole.flat) new_turn.emplace(turn[0]); else new_turn.emplace(turn);
        now.fields.insert_or_assign("lugar.giro", *new_turn);
    }

    // O lugar: onde o ponto cai com a peça na origem do pai, e quanto falta dali até o outro. Depois se confere onde ele caiu de verdade.
    const std::string& owner = a->piece;
    const Own point = [&] { for (Own& o : declared(whole, owner, whole.pieces.at(owner), nullptr)) if (o.name == a->name) return o; return Own{}; }();
    Vec3 at;                                                // o lugar da peça a partir do pai
    const auto lands = [&] { now.fields.insert_or_assign("lugar.em", whole.flat ? Value(Vec2{at.x, at.y}) : Value(at)); return place_with(whole, owner, piece, own_place(now, whole.flat)).apply(point.at); };
    const Vec3 from_origin = lands();
    const Three far = wide(b->at), near = wide(from_origin), first = times(to_parent, {far[0] - near[0], far[1] - near[1], far[2] - near[2]});  // a diferença em double não arredonda
    at = {float(first[0]), float(first[1]), float(first[2])};
    const Vec3 got = lands();
    return Join{*a, *b, *now.find("lugar.em"), std::move(new_turn), got.x == b->at.x && got.y == b->at.y && got.z == b->at.z};
}
}  // namespace atelie
