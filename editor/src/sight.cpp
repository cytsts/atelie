// SPDX-License-Identifier: MIT
#include "atelie/sight.h"

namespace atelie {
constexpr float Degree = 3.14159265358979f / 180;

Vec3 Viewpoint::front() const { return {std::cos(pitch * Degree) * std::sin(yaw * Degree), std::cos(pitch * Degree) * std::cos(yaw * Degree), std::sin(pitch * Degree)}; }
Vec3 Viewpoint::right() const { return {std::cos(yaw * Degree), -std::sin(yaw * Degree), 0}; }
Vec3 Viewpoint::up() const { return cross(right(), front()); }
Vec3 Viewpoint::eye() const { return target - front() * distance; }

void Viewpoint::orbit(float dx, float dy) {
    yaw = std::fmod(yaw + dx * .3f, 360.f), pitch = std::clamp(pitch - dy * .3f, -89.f, 89.f);
}
void Viewpoint::pan(float dx, float dy, Rect view) {
    const float metres = 2 * distance * std::tan(lens * Degree / 2) / std::max(view.w, 1.f);  // quanto vale uma unidade da vista, na distância do alvo
    target = target - right() * (dx * metres) + up() * (dy * metres);
}
void Viewpoint::walk(float ahead, float aside, float above) {
    const Vec3 forward{std::sin(yaw * Degree), std::cos(yaw * Degree), 0};
    target = target + forward * ahead + right() * aside + Vec3{0, 0, above};
}
void Viewpoint::zoom(float notches) { distance = std::clamp(distance * std::pow(.85f, notches), .2f, 5000.f); }
void Viewpoint::frame(Vec3 middle, float radius) {
    target = middle, distance = std::clamp(std::max(radius, .25f) / std::sin(std::atan(std::tan(lens * Degree / 2) * .5f)), .2f, 5000.f);
}

Ray Viewpoint::ray(float x, float y, Rect view) const {
    const float wide = std::tan(lens * Degree / 2), tall = wide * view.h / std::max(view.w, 1.f);
    const float u = (x - view.x) / std::max(view.w, 1.f) * 2 - 1, v = 1 - (y - view.y) / std::max(view.h, 1.f) * 2;
    return {eye(), normalize(front() + right() * (u * wide) + up() * (v * tall))};
}
std::optional<Vec2> Viewpoint::project(Vec3 p, Rect view) const {
    const Vec3 d = p - eye();
    const float deep = dot(d, front()), wide = std::tan(lens * Degree / 2), tall = wide * view.h / std::max(view.w, 1.f);
    if (deep < near) return std::nullopt;
    return Vec2{view.x + view.w * (dot(d, right()) / (deep * wide) + 1) / 2, view.y + view.h * (1 - dot(d, up()) / (deep * tall)) / 2};
}
float Viewpoint::per_metre(Vec3 p, Rect view) const { return view.w / (2 * std::tan(lens * Degree / 2) * std::max(dot(p - eye(), front()), near)); }

// ---- escolher ----
// O raio na medida da peça. A distância ao longo dele é a mesma nas duas medidas, porque a direção vai sem ajustar o tamanho.
static bool to_local(const Ray& r, const Affine& a, Ray& out) {
    const Vec3 c0 = cross(a.y, a.z), c1 = cross(a.z, a.x), c2 = cross(a.x, a.y);
    const float det = dot(a.x, c0);
    if (std::fabs(det) < 1e-20f) return false;              // peça achatada: não há o que acertar
    const auto back = [&](Vec3 v) { return Vec3{dot(c0, v), dot(c1, v), dot(c2, v)} * (1 / det); };
    out = {back(r.from - a.at), back(r.way)};
    return true;
}
static std::optional<float> slab(const Ray& r, Vec3 low, Vec3 high) {
    float first = 0, last = INFINITY;
    for (int k = 0; k < 3; k++) {
        if (std::fabs(r.way[k]) < 1e-12f) { if (r.from[k] < low[k] || r.from[k] > high[k]) return std::nullopt; continue; }
        float a = (low[k] - r.from[k]) / r.way[k], b = (high[k] - r.from[k]) / r.way[k];
        if (a > b) std::swap(a, b);
        first = std::max(first, a), last = std::min(last, b);
        if (first > last) return std::nullopt;
    }
    return first;
}
std::optional<float> hit_box(const Ray& ray, const Affine& place, Vec3 low, Vec3 high) {
    Ray local;
    return to_local(ray, place, local) ? slab(local, low, high) : std::nullopt;
}
std::optional<float> hit_mesh(const Ray& ray, const Affine& place, const Mesh& mesh) {
    Ray r;
    if (mesh.levels.empty() || !to_local(ray, place, r)) return std::nullopt;
    float best = INFINITY;
    for (const Mesh::Part& part : mesh.levels[0].parts) for (uint32_t i = part.first; i + 2 < part.first + part.count && i + 2 < mesh.indices.size(); i += 3) {
        const Vec3 a = mesh.points[mesh.indices[i]].p, ab = mesh.points[mesh.indices[i + 1]].p - a, ac = mesh.points[mesh.indices[i + 2]].p - a;
        const Vec3 p = cross(r.way, ac);                    // Möller e Trumbore, valendo os dois lados da face
        const float det = dot(ab, p);
        if (std::fabs(det) < 1e-20f) continue;
        const Vec3 s = r.from - a, q = cross(s, ab);
        const float u = dot(s, p) / det, v = dot(r.way, q) / det, far = dot(ac, q) / det;
        if (u >= 0 && v >= 0 && u + v <= 1 && far >= 0 && far < best) best = far;
    }
    return best < INFINITY ? std::optional(best) : std::nullopt;
}
std::optional<Picked> pick(const Ray& ray, const std::vector<Target>& targets) {
    std::optional<Picked> best;
    for (size_t i = 0; i < targets.size(); i++) {
        const Target& t = targets[i];
        auto far = hit_box(ray, t.place, t.low, t.high);    // a caixa primeiro: quem erra a caixa erra a malha
        if (far && t.mesh) far = hit_mesh(ray, t.place, *t.mesh);
        if (far && (!best || *far < best->far)) best = Picked{int(i), *far};
    }
    return best;
}
bool clip(Rect r, Vec2& a, Vec2& b) {
    float t0 = 0, t1 = 1;
    const float dx = b.x - a.x, dy = b.y - a.y;
    const float p[4] = {-dx, dx, -dy, dy}, q[4] = {a.x - r.x, r.x + r.w - a.x, a.y - r.y, r.y + r.h - a.y};
    for (int i = 0; i < 4; i++) {
        if (p[i] == 0) { if (q[i] < 0) return false; continue; }
        const float t = q[i] / p[i];
        if (p[i] < 0) t0 = std::max(t0, t); else t1 = std::min(t1, t);
    }
    if (t0 > t1) return false;
    const Vec2 start = a;
    a = {start.x + dx * t0, start.y + dy * t0}, b = {start.x + dx * t1, start.y + dy * t1};
    return true;
}
}  // namespace atelie
