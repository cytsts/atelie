// SPDX-License-Identifier: MIT
#include "atelie/animation.h"

namespace atelie {

static int parent(const Skeleton& s, size_t i) { const int p = i < s.bones.size() ? s.bones[i].parent : -1; return p >= 0 && size_t(p) < i ? p : -1; }  // pai que não vem antes não conta
static Affine matrix(const Local& l) { return {l.turn.rotate({l.size.x, 0, 0}), l.turn.rotate({0, l.size.y, 0}), l.turn.rotate({0, 0, l.size.z}), l.at}; }

int Skeleton::find(std::string_view name) const {
    for (size_t i = 0; i < bones.size(); i++) if (bones[i].name == name) return int(i);
    return -1;
}
Pose Skeleton::rest() const {
    Pose out(bones.size());
    for (size_t i = 0; i < out.size(); i++) out[i] = bones[i].rest;
    return out;
}

// ---- movimentos ----
static float lap(float time, float seconds, bool loop) {    // o instante dentro do movimento
    if (!(seconds > 0) || !std::isfinite(time)) return 0;
    if (!loop) return std::clamp(time, 0.f, seconds);
    const float t = std::fmod(time, seconds);
    return t < 0 ? t + seconds : t;
}

void sample(const Clip& clip, float time, bool loop, Pose& pose) {
    const float t = lap(time, clip.seconds, loop);
    for (const Track& k : clip.tracks) {
        const size_t each = k.what == Track::Turn ? 4 : 3, wide = each * (k.step == Step::Curve ? 3 : 1), n = k.times.size();
        if (k.bone < 0 || size_t(k.bone) >= pose.size() || !n || k.values.size() < n * wide) continue;
        const size_t next = size_t(std::upper_bound(k.times.begin(), k.times.end(), t) - k.times.begin());  // a primeira marca depois de agora
        const size_t a = next ? next - 1 : 0, b = std::min(next, n - 1);
        const float span = k.times[b] - k.times[a], u = span > 0 ? (t - k.times[a]) / span : 0;
        const float *from = &k.values[a * wide], *to = &k.values[b * wide];
        float v[4] = {};
        if (k.step == Step::Curve) {                        // a curva do glTF: sai de uma marca no rumo da saída dela e chega na outra no rumo da chegada
            const float u2 = u * u, u3 = u2 * u;
            for (size_t c = 0; c < each; c++) v[c] = (2 * u3 - 3 * u2 + 1) * from[each + c] + (u3 - 2 * u2 + u) * span * from[2 * each + c] + (3 * u2 - 2 * u3) * to[each + c] + (u3 - u2) * span * to[c];
        } else if (k.step == Step::Hold || a == b) {
            for (size_t c = 0; c < each; c++) v[c] = from[c];
        } else if (k.what == Track::Turn) {
            const Quat q = slerp(normalize(Quat{from[0], from[1], from[2], from[3]}), normalize(Quat{to[0], to[1], to[2], to[3]}), u);
            v[0] = q.x, v[1] = q.y, v[2] = q.z, v[3] = q.w;
        } else {
            for (size_t c = 0; c < each; c++) v[c] = from[c] + (to[c] - from[c]) * u;
        }
        Local& l = pose[size_t(k.bone)];
        if (k.what == Track::Place) l.at = {v[0], v[1], v[2]};
        if (k.what == Track::Turn) l.turn = normalize(Quat{v[0], v[1], v[2], v[3]});
        if (k.what == Track::Size) l.size = {v[0], v[1], v[2]};
    }
}

Pose mix(const Pose& a, const Pose& b, float share) {
    Pose out = a;
    for (size_t i = 0; i < std::min(a.size(), b.size()); i++) out[i] = {lerp(a[i].at, b[i].at, share), slerp(a[i].turn, b[i].turn, share), lerp(a[i].size, b[i].size, share)};
    return out;
}

Playing& Mixer::play(const Clip& clip, float fade) {
    const bool at_once = !(fade > 0);                       // sem tempo de passagem, a troca vale já, e não só no próximo `advance`
    if (at_once) std::erase_if(playing, [&](const Playing& p) { return p.clip != &clip; });
    size_t found = playing.size();
    for (size_t i = 0; i < playing.size(); i++) {
        playing[i].goal = 0, playing[i].fade = fade;
        if (playing[i].clip == &clip) found = i;
    }
    if (found == playing.size()) playing.push_back({.clip = &clip, .weight = playing.empty() ? 1.f : 0.f});  // o primeiro não tem de quem vir
    Playing& p = playing[found];
    p.goal = 1, p.fade = fade;
    if (at_once) p.weight = 1;
    // Sem laço e já no fim, tocar de novo recomeça: senão ficava parado ali. De trás para a frente, o fim é o começo.
    if (!p.loop && ((p.speed > 0 && p.time >= clip.seconds) || (p.speed < 0 && p.time <= 0))) p.time = p.speed > 0 ? 0 : clip.seconds;
    return p;
}
void Mixer::advance(float seconds) {
    for (Playing& p : playing) {
        p.time += seconds * p.speed;
        if (p.clip) p.time = lap(p.time, p.clip->seconds, p.loop);  // também para o número não crescer sem fim e perder as casas
        const float step = p.fade > 0 ? std::fabs(seconds) / p.fade : 1;
        p.weight = p.weight < p.goal ? std::min(p.weight + step, p.goal) : std::max(p.weight - step, p.goal);
    }
    std::erase_if(playing, [](const Playing& p) { return !(p.weight > 0) && !(p.goal > 0); });
}
Pose Mixer::pose(const Skeleton& s) const {
    Pose out = s.rest();
    float total = 0;
    for (const Playing& p : playing) if (p.clip && p.weight > 0) {  // um de cada vez: cada um entra com a parte dele no que já se somou
        Pose one = s.rest();
        sample(*p.clip, p.time, p.loop, one);
        total += p.weight;
        out = total > p.weight ? mix(out, one, p.weight / total) : one;
    }
    return out;
}

// ---- da pose para a malha ----
std::vector<Affine> place(const Skeleton& s, const Pose& pose) {
    std::vector<Affine> out(std::min(s.bones.size(), pose.size()));
    for (size_t i = 0; i < out.size(); i++) { const int p = parent(s, i); out[i] = p >= 0 ? out[size_t(p)] * matrix(pose[i]) : matrix(pose[i]); }
    return out;
}
std::vector<Affine> skin(const Skeleton& s, const Pose& pose) {
    const auto at = place(s, pose);
    std::vector<Affine> out(s.joints.size());
    for (size_t i = 0; i < out.size(); i++) if (const int b = s.joints[i].bone; b >= 0 && size_t(b) < at.size()) out[i] = at[size_t(b)] * s.joints[i].back;
    return out;
}
Mesh posed(const Mesh& m, const std::vector<Affine>& bones) {
    Mesh out = m;
    out.pulls.clear();
    if (m.pulls.size() != m.points.size()) return out;
    Vec3 low{INFINITY, INFINITY, INFINITY}, high = -low;
    for (size_t i = 0; i < m.points.size(); i++) {
        const Point& was = m.points[i];
        const Vec3 lean{float(was.n[0]) / 127, float(was.n[1]) / 127, float(was.n[2]) / 127};
        Vec3 p, n;
        for (int k = 0; k < 4; k++) if (const float w = float(m.pulls[i].share[k]) / 255; w > 0) {
            const Affine one = m.pulls[i].joint[k] < bones.size() ? bones[m.pulls[i].joint[k]] : Affine{};  // osso que falta não puxa para lugar nenhum
            p += one.apply(was.p) * w, n += one.turn(lean) * w;
        }
        n = normalize(n);
        out.points[i].p = p;
        for (int k = 0; k < 3; k++) out.points[i].n[k] = int8_t(std::lround(n[k] * 127)), low[k] = std::min(low[k], p[k]), high[k] = std::max(high[k], p[k]);
    }
    out.middle = (low + high) * .5f, out.radius = 0;
    for (const Point& q : out.points) out.radius = std::max(out.radius, length(q.p - out.middle));
    return out;
}

// ---- pé no chão ----
static std::vector<Quat> turns(const Skeleton& s, const Pose& pose) {  // para onde cada osso está virado no modelo, sem contar o tamanho
    std::vector<Quat> out(std::min(s.bones.size(), pose.size()));
    for (size_t i = 0; i < out.size(); i++) { const int p = parent(s, i); out[i] = normalize(p >= 0 ? out[size_t(p)] * pose[i].turn : pose[i].turn); }
    return out;
}
static bool whole(const Skeleton& s, const Pose& pose, const Leg& l) {  // os três ossos existem, e cada um é filho do anterior
    const auto has = [&](int i) { return i >= 0 && size_t(i) < std::min(s.bones.size(), pose.size()); };
    return has(l.thigh) && has(l.shin) && has(l.foot) && parent(s, size_t(l.shin)) == l.thigh && parent(s, size_t(l.foot)) == l.shin;
}

bool reach(const Skeleton& s, Pose& pose, const Leg& leg, Vec3 goal) {
    if (!whole(s, pose, leg)) return false;
    const auto at = place(s, pose);
    const auto facing = turns(s, pose);
    const size_t thigh = size_t(leg.thigh), shin = size_t(leg.shin);
    const Vec3 a = at[thigh].at, b = at[shin].at, c = at[size_t(leg.foot)].at;
    const float upper = length(b - a), lower = length(c - b), far = length(goal - a);
    if (!(upper > 1e-6f) || !(lower > 1e-6f) || !std::isfinite(far)) return false;
    const float longest = upper + lower, shortest = std::max(std::fabs(upper - lower), 1e-6f * longest);
    const float d = std::clamp(far, shortest, longest);     // mais longe que isto, estica toda; mais perto, fecha toda
    const Vec3 line = normalize(c - a), way = far > 1e-6f ? (goal - a) * (1 / far) : line;
    const Quat aim = between(line, way);                    // primeiro a perna inteira vira para o alvo
    Vec3 side = (b - a) - line * dot(b - a, line);          // o lado em que o joelho está agora
    if (length(side) < 1e-3f * upper) side = leg.knee - line * dot(leg.knee, line);
    if (length(side) < 1e-6f) side = cross(line, std::fabs(line.x) < .9f ? Vec3{1, 0, 0} : Vec3{0, 1, 0});
    side = aim.rotate(normalize(side));
    // O triângulo de lados conhecidos: quanto do caminho até o alvo fica antes do joelho, e quanto o joelho sai para o lado.
    const float along = (upper * upper - lower * lower + d * d) / (2 * d), out = std::sqrt(std::max(upper * upper - along * along, 0.f));
    const Vec3 knee = a + way * along + side * out, tip = a + way * d;
    const Quat first = between(aim.rotate(b - a), knee - a) * aim;   // quanto a coxa gira, no modelo
    const Quat second = between(first.rotate(c - b), tip - knee);    // e a canela, depois de ir com a coxa
    const int above = parent(s, thigh);
    const Quat hip = first * facing[thigh];
    pose[thigh].turn = normalize(above >= 0 ? conjugate(facing[size_t(above)]) * hip : hip);
    pose[shin].turn = normalize(conjugate(hip) * second * first * facing[shin]);
    return far >= shortest * (1 - 1e-5f) && far <= longest * (1 + 1e-5f);
}

float plant(const Skeleton& s, Pose& pose, std::span<const Leg> legs, const Rigid& at, const Ground& ground, float most) {
    struct Foot { Vec3 was, up; float move = 0; bool ok = false; };
    const auto where = place(s, pose);
    const auto facing = turns(s, pose);
    const Quat home = conjugate(at.r);                      // do mundo para o modelo
    std::vector<Foot> feet(legs.size());
    float shift = INFINITY;
    for (size_t i = 0; i < legs.size(); i++) if (whole(s, pose, legs[i]) && ground) {
        Foot& f = feet[i];
        f.was = where[size_t(legs[i].foot)].at;
        const Vec3 world = at.apply(f.was);
        const Floor under = ground(world.x, world.y);
        f.up = normalize(under.up);
        if (!(f.up.z > .2f)) f.up = {0, 0, 1};              // parede não é chão
        if (!std::isfinite(under.height)) continue;         // buraco: a perna fica como o movimento a deixou
        // O osso fica `sole` acima da sola, medido de pé no chão reto; no inclinado, é a mesma distância do plano. O que o movimento levanta o pé continua levantado.
        const float wanted = under.height + legs[i].sole / f.up.z + (f.was.z - legs[i].sole);
        f.move = wanted - world.z;
        if (!(std::fabs(f.move) <= most)) continue;         // degrau alto demais, ou beira de barranco: também fica
        f.ok = true, shift = std::min(shift, f.move);
    }
    if (!std::isfinite(shift)) return 0;
    for (size_t i = 0; i < pose.size(); i++) if (parent(s, i) < 0) pose[i].at += home.rotate({0, 0, shift});  // o corpo inteiro vai com o pé que precisa ir mais para baixo
    for (size_t i = 0; i < legs.size(); i++) if (feet[i].ok) {
        if (feet[i].move - shift > 1e-6f) reach(s, pose, legs[i], feet[i].was + home.rotate({0, 0, feet[i].move}));  // o pé mais baixo já foi com o corpo
        const Quat tilt = between({0, 0, 1}, home.rotate(feet[i].up));
        const auto now = turns(s, pose);
        pose[size_t(legs[i].foot)].turn = normalize(conjugate(now[size_t(legs[i].shin)]) * tilt * facing[size_t(legs[i].foot)]);
    }
    return shift;
}

}  // namespace atelie
