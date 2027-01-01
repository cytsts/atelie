// SPDX-License-Identifier: MIT
#include "atelie/shapes.h"

#include <algorithm>
#include <set>

namespace atelie {
constexpr float Marker = .25f;                              // a meia medida da caixa de quem não tem forma nenhuma

const Shapes::One& Shapes::find(const std::string& file) {
    const auto [at, fresh] = known.try_emplace(file);
    One& s = at->second;
    if (!fresh || !read) return s;
    auto mesh = read(file, s.why);
    if (!mesh || mesh->points.empty()) { if (s.why.empty()) s.why = "não deu para ler"; return s; }
    s.mesh = std::move(*mesh), s.low = {INFINITY, INFINITY, INFINITY}, s.high = -s.low, s.ok = true;
    for (const Point& p : s.mesh.points) for (int k = 0; k < 3; k++) s.low[k] = std::min(s.low[k], p.p[k]), s.high[k] = std::max(s.high[k], p.p[k]);
    return s;
}

std::vector<Target> targets_of(const Scene& whole, Shapes& shapes, Flaws& flaws) {
    std::set<std::string_view> holders;                     // quem tem peça dentro não ganha caixa de marca: o que se vê é o que está nela
    for (const auto& [id, p] : whole.pieces) if (!p.parent.empty()) holders.insert(p.parent);
    std::set<std::string> missing;
    std::vector<Target> seen;
    for (const auto& [id, p] : whole.pieces) {
        Target t{id, {}, {-Marker, -Marker, -Marker}, {Marker, Marker, Marker}, nullptr, true};
        const std::string model = p.text("malha.arquivo");
        const Value* size = p.find("colisao.medida");
        const auto* box = size ? size->as<Value::Numbers>() : nullptr;
        const Shapes::One* s = model.empty() ? nullptr : &shapes.find(model);
        if (s && !s->ok && shapes && missing.insert(model).second) flaws.push_back({id, "malha.arquivo", model + ": " + s->why});
        if (s && s->ok) t.mesh = &s->mesh, t.low = s->low, t.high = s->high, t.marker = false;
        else if (box && box->size() == 3 && std::min({(*box)[0], (*box)[1], (*box)[2]}) > 0) t.high = Vec3{float((*box)[0]), float((*box)[1]), float((*box)[2])} * .5f, t.low = -t.high, t.marker = false;
        else if (holders.contains(id) || p.original()) continue;
        t.place = whole.place(id);
        seen.push_back(std::move(t));
    }
    return seen;
}
}  // namespace atelie
