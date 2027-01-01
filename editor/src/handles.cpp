// SPDX-License-Identifier: MIT
#include "atelie/handles.h"

namespace atelie {
constexpr float Degree = 3.14159265358979f / 180;

std::vector<Vec3> Handles::arc(int axis, Vec3 eye, int parts) const {
    const Vec3 around = turn[axis];
    Vec3 u = cross(around, turn[(axis + 1) % 3]);           // dois lados em esquadro com o eixo do giro
    if (length(u) < 1e-4f) u = cross(around, turn[(axis + 2) % 3]);
    u = normalize(u);
    Vec3 v = cross(around, u);
    if (dot(u, eye - origin) < 0) u = -u;                   // o quarto de volta que fica do lado de quem olha
    if (dot(v, eye - origin) < 0) v = -v;
    std::vector<Vec3> points;
    for (int i = 0; i <= parts; i++) {
        const float a = 90 * Degree * float(i) / float(parts);
        points.push_back(origin + (u * std::cos(a) + v * std::sin(a)) * (reach * .72f));
    }
    return points;
}

static float to_segment(Vec2 p, Vec2 a, Vec2 b) {
    const Vec2 ab{b.x - a.x, b.y - a.y}, ap{p.x - a.x, p.y - a.y};
    const float size = ab.x * ab.x + ab.y * ab.y, t = size > 0 ? std::clamp((ap.x * ab.x + ap.y * ab.y) / size, 0.f, 1.f) : 0;
    return std::hypot(ap.x - ab.x * t, ap.y - ab.y * t);
}
Grip Handles::at(const Viewpoint& sight, Rect view, float x, float y, float slack) const {
    Grip found = Grip::None;
    float nearest = slack;
    const auto along = [&](Vec3 a, Vec3 b, Grip g) {
        const auto pa = sight.project(a, view), pb = sight.project(b, view);
        if (!pa || !pb) return;
        if (const float far = to_segment({x, y}, *pa, *pb); far <= nearest) nearest = far, found = g;
    };
    for (int k = 0; k < 3; k++) {
        along(origin + move[k] * (reach * .2f), tip(k), Grip(int(Grip::MoveX) + k));  // junto da origem as três setas se encontram: ali não vale nenhuma
        const auto points = arc(k, sight.eye());
        for (size_t i = 0; i + 1 < points.size(); i++) along(points[i], points[i + 1], Grip(int(Grip::TurnX) + k));
    }
    return found;
}

std::optional<Handles> handles_for(const Scene& whole, const std::string& piece, const Viewpoint& sight, Rect view, float size) {
    const auto me = whole.pieces.find(piece);
    if (me == whole.pieces.end()) return std::nullopt;
    const Affine parent = whole.place(me->second.parent), place = parent * own_place(me->second, whole.flat);
    Handles h;
    h.origin = place.at, h.reach = size / std::max(sight.per_metre(place.at, view), 1e-6f);
    const Vec3 axes[3] = {parent.x, parent.y, parent.z};
    for (int k = 0; k < 3; k++) h.move[k] = normalize(axes[k]), h.stretch[k] = std::max(length(axes[k]), 1e-6f);
    // O giro vale x, depois y, depois z. Por isso o número de z vira a peça em torno do z do pai; o de y, em torno do y que z já virou; e o de x, do x que os dois viraram.
    Piece only;
    const Value* turn = me->second.find("lugar.giro");
    const auto* list = turn ? turn->as<Value::Numbers>() : nullptr;
    const double y = list && list->size() == 3 ? (*list)[1] : 0, z = list && list->size() == 3 ? (*list)[2] : 0;
    only.fields.insert_or_assign("lugar.giro", Value::Numbers{0, 0, z});
    h.turn[2] = h.move[2], h.turn[1] = normalize(parent.turn(own_place(only, false).y));
    only.fields.insert_or_assign("lugar.giro", Value::Numbers{0, y, z});
    h.turn[0] = normalize(parent.turn(own_place(only, false).x));
    return h;
}

float slide(const Ray& from, const Ray& to, Vec3 origin, Vec3 axis) {
    const auto along = [&](const Ray& r) {
        const Vec3 w = origin - r.from;
        const float b = dot(axis, r.way), d = dot(axis, w), e = dot(r.way, w), bottom = 1 - b * b;
        return bottom > 1e-6f ? (b * e - d) / bottom : 0.f;  // com o raio ao longo do eixo, não há como saber
    };
    return along(to) - along(from);
}
float swing(const Ray& from, const Ray& to, Vec3 origin, Vec3 axis) {
    const auto spoke = [&](const Ray& r, Vec3& out) {
        const float facing = dot(r.way, axis);
        if (std::fabs(facing) < .05f) return false;
        out = r.at(dot(origin - r.from, axis) / facing) - origin;
        return true;
    };
    Vec3 a, b;
    if (!spoke(from, a) || !spoke(to, b)) return 0;
    return std::atan2(dot(cross(a, b), axis), dot(a, b)) / Degree;
}
}  // namespace atelie
