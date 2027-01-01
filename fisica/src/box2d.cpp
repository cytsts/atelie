// SPDX-License-Identifier: MIT
// O único arquivo que conhece o Box2D.
#include <box2d/box2d.h>

#include <map>
#include <set>
#include <unordered_map>

#include "atelie/physics2d.h"

namespace atelie {
static constexpr float Slop = .005f;                        // quanto dois corpos parados entram um no outro: a folga do Box2D
static constexpr float Skin = .01f;                         // quanto o personagem emagrece para andar: encostado, ele ainda desliza
static constexpr float Flat = .7f;                          // a plataforma de um lado só segura o que a acerta a menos de 45 graus do topo; o personagem, até o ângulo que ele sobe, e no máximo 60

static b2Vec2 out(Vec2 v) { return {v.x, v.y}; }
static Vec2 in(b2Vec2 v) { return {v.x, v.y}; }
static bool finite(Vec2 v) { return std::isfinite(v.x) && std::isfinite(v.y); }
static bool finite(const Place2D& a) { return finite(a.at) && std::isfinite(a.turn); }

// Seno e cosseno escritos aqui: os do sistema mudam de um para outro na última casa, e os do Box2D erram até um décimo de grau.
struct Turn { double s, c; };
static Turn turned(double degrees) {
    const double d = std::remainder(degrees, 360), quarter = std::round(d / 90), x = (d - quarter * 90) * (3.14159265358979323846 / 180), q = x * x;
    const double s = x * (1 - q / 6 * (1 - q / 20 * (1 - q / 42 * (1 - q / 72 * (1 - q / 110 * (1 - q / 156))))));
    const double c = 1 - q / 2 * (1 - q / 12 * (1 - q / 30 * (1 - q / 56 * (1 - q / 90 * (1 - q / 132)))));
    switch (int(quarter) & 3) {
        case 0: return {s, c};
        case 1: return {c, -s};
        case 2: return {-s, -c};
        default: return {-c, s};
    }
}
static b2Rot out(float degrees) { const Turn t = turned(degrees); return {float(t.c), float(t.s)}; }
static b2WorldTransform out(const Place2D& a) { return {out(a.at), out(a.turn)}; }
static float degrees(b2Rot r) {                             // o arco do Box2D é por alto: uma volta a mais da conta o acerta
    const double rough = double(b2Atan2(r.s, r.c)) * (180 / 3.14159265358979323846);
    const Turn t = turned(rough);
    return float(rough + (r.s * t.c - r.c * t.s) * (180 / 3.14159265358979323846));
}

// ---- formas ----
Shape2D Shape2D::box(Vec2 size) {
    if (!finite(size) || !(size.x > 0) || !(size.y > 0)) throw std::invalid_argument("caixa: a largura e a altura são maiores que zero");
    const float x = size.x / 2, y = size.y / 2;
    return convex(std::array{Vec2{-x, -y}, Vec2{x, -y}, Vec2{x, y}, Vec2{-x, y}});
}
Shape2D Shape2D::ball(float radius) {
    if (!std::isfinite(radius) || !(radius > 0)) throw std::invalid_argument("bola: o raio é maior que zero");
    Shape2D s;
    s.radius = radius;
    return s;
}
Shape2D Shape2D::capsule(float radius, float height) {
    if (!std::isfinite(height) || !(radius > 0) || !(height > radius * 2)) throw std::invalid_argument("cápsula: a altura conta com as pontas, e é maior que dois raios");
    Shape2D s;
    s.count = 2, s.radius = radius, s.points[0] = {0, radius - height / 2}, s.points[1] = {0, height / 2 - radius};
    return s;
}
Shape2D Shape2D::ramp(Vec2 size, bool to_left) {
    if (!finite(size) || !(size.x > 0) || !(size.y > 0)) throw std::invalid_argument("rampa: a largura e a altura são maiores que zero");
    const float x = size.x / 2, y = size.y / 2;
    return convex(std::array{Vec2{-x, y}, Vec2{x, y}, Vec2{to_left ? -x : x, -y}});
}
static b2Hull hull(std::span<const Vec2> points) {
    b2Vec2 all[B2_MAX_POLYGON_VERTICES];
    std::transform(points.begin(), points.end(), all, [](Vec2 v) { return out(v); });
    return b2ComputeHull(all, int(points.size()));
}
Shape2D Shape2D::convex(std::span<const Vec2> points) {
    if (points.size() < 3 || points.size() > B2_MAX_POLYGON_VERTICES) throw std::invalid_argument("forma: são de 3 a 8 pontos");
    for (const Vec2 p : points) if (!finite(p)) throw std::invalid_argument("forma: há um ponto que não é número");
    const b2Hull h = hull(points);
    if (h.count < 3) throw std::invalid_argument("forma: fina ou pequena demais, menos de um centímetro");
    Shape2D s;
    s.count = h.count;
    std::transform(h.points, h.points + h.count, s.points.begin(), in);
    return s;
}

// ---- mundo ----
struct One { b2BodyId body; b2ShapeId shape; Motion motion; bool one_way, sensor; };
struct World2D::Inner {
    struct Trip { Place2D to; float left; };
    b2WorldId id{};
    uint64_t serial = 0;
    float tick = Tick;                                      // do passo em curso
    std::map<uint64_t, One> all;                            // pelo nosso número, que nunca se repete
    struct Name { uint64_t number; bool fixed; };
    std::unordered_map<uint64_t, Name> names;               // da forma do Box2D para o nosso número, e se é de corpo parado
    std::vector<uint64_t> gone;                             // as formas de quem saiu: o aviso de que largou ainda vem
    std::map<uint64_t, Trip> trips;                         // os que estão sendo levados
    std::set<std::pair<uint64_t, uint64_t>> held;           // a plataforma de um lado só e quem ela já segura
    std::vector<Touch> touches;

    uint64_t name(b2ShapeId s) const { const auto i = names.find(b2StoreShapeId(s)); return i == names.end() ? 0 : i->second.number; }
    bool fixed(b2ShapeId s) const { const auto i = names.find(b2StoreShapeId(s)); return i != names.end() && i->second.fixed; }
    b2Vec2 over(const One& platform) const { return b2RotateVector(b2Body_GetRotation(platform.body), {0, -1}); }
    bool holds(uint64_t platform, uint64_t other, b2Vec2 normal, const b2Manifold& m, b2Vec2 origin);
    void advance(float seconds);
};

// A plataforma segura quem estava em cima dela um passo atrás, e quem ela já segurava.
bool World2D::Inner::holds(uint64_t platform, uint64_t other, b2Vec2 normal, const b2Manifold& m, b2Vec2 origin) {
    const One& p = all.at(platform);
    if (!p.one_way) return true;
    const b2Vec2 up = over(p);
    if (b2Dot(normal, up) < Flat) return false;
    if (held.contains({platform, other})) return true;
    const b2ManifoldPoint& deep = m.pointCount > 1 && m.points[1].separation < m.points[0].separation ? m.points[1] : m.points[0];
    const b2Vec2 at = origin + deep.anchorA;
    const float closing = b2Dot(b2Body_GetWorldPointVelocity(p.body, at) - b2Body_GetWorldPointVelocity(all.at(other).body, at), up);
    if (deep.separation < -(4 * Slop + std::max(0.f, closing) * tick)) return false;
    held.insert({platform, other});
    return true;
}
static_assert(B2_MAX_POLYGON_VERTICES == 8);

World2D::World2D(Vec2 gravity) : inner(std::make_unique<Inner>()) {
    if (!finite(gravity)) throw std::invalid_argument("a gravidade é um número para cada lado");
    b2WorldDef d = b2DefaultWorldDef();
    d.gravity = out(gravity);
    inner->id = b2CreateWorld(&d);
    if (!b2World_IsValid(inner->id)) throw std::length_error("já há mundos 2D demais: cabem 128 de uma vez");
    b2World_SetPreSolveCallback(inner->id,
        [](b2ShapeId a, b2ShapeId b, b2Manifold* m, void* context) {
            auto& w = *static_cast<Inner*>(context);
            const uint64_t first = w.name(a), second = w.name(b);
            const b2Vec2 origin = b2Body_GetPosition(w.all.at(first).body);
            if (w.holds(first, second, m->normal, *m, origin) && w.holds(second, first, -m->normal, *m, origin)) return;
            m->pointCount = 0, w.held.erase({first, second}), w.held.erase({second, first});
        },
        [](b2ShapeId a, b2ShapeId b, b2Vec2, b2Vec2 normal, void* context) {  // o que é veloz e ia atravessar neste passo
            auto& w = *static_cast<Inner*>(context);
            const One &first = w.all.at(w.name(a)), &second = w.all.at(w.name(b));
            return (!first.one_way || b2Dot(normal, w.over(first)) >= Flat) && (!second.one_way || b2Dot(-normal, w.over(second)) >= Flat);
        }, inner.get());
}
World2D::~World2D() { b2DestroyWorld(inner->id); }

static b2Filter filter(int group, Groups meets) {
    b2Filter f = b2DefaultFilter();
    f.categoryBits = uint64_t(1) << group, f.maskBits = uint64_t(meets) | uint64_t(1) << 63;  // o último é de quem pergunta: até quem não encontra ninguém se acha
    return f;
}
static b2QueryFilter asked(Groups groups) { return {uint64_t(1) << 63, groups}; }

Body World2D::add(const Shape2D& shape, const Put2D& put) {
    if (!finite(put.at) || !finite(put.speed) || !std::isfinite(put.mass) || put.mass < 0) throw std::invalid_argument("o corpo entra num lugar, com velocidade e massa que sejam números");
    if (!(put.friction >= 0 && put.friction <= 1) || !(put.bounce >= 0 && put.bounce <= 1)) throw std::invalid_argument("atrito e quique vão de 0 a 1");
    if (!(put.drag >= 0) || !(put.spin_drag >= 0) || !std::isfinite(put.drag + put.spin_drag)) throw std::invalid_argument("o amortecimento, drag ou spin_drag, é um número de zero para cima");
    if (put.group < 0 || put.group > 15) throw std::invalid_argument("o grupo vai de 0 a 15");
    b2BodyDef b = b2DefaultBodyDef();
    b.type = put.motion == Motion::Free ? b2_dynamicBody : put.motion == Motion::Driven ? b2_kinematicBody : b2_staticBody;
    b.position = out(put.at.at), b.rotation = out(put.at.turn);
    if (put.motion == Motion::Free) b.linearVelocity = out(put.speed);
    if (put.motion == Motion::Free) b.linearDamping = put.drag, b.angularDamping = put.spin_drag;  // o Box2D amorteceria também o levado
    b.motionLocks.angularZ = put.upright, b.isBullet = put.fast;
    b2ShapeDef s = b2DefaultShapeDef();
    s.density = 100, s.material.friction = put.friction, s.material.restitution = put.bounce, s.filter = filter(put.group, put.meets);
    s.isSensor = put.sensor, s.enableSensorEvents = s.enableContactEvents = true, s.enablePreSolveEvents = put.one_way;
    const b2BodyId body = b2CreateBody(inner->id, &b);
    b2ShapeId form;
    if (shape.count == 1) {
        const b2Circle c{out(shape.points[0]), shape.radius};
        form = b2CreateCircleShape(body, &s, &c);
    } else if (shape.count == 2) {
        const b2Capsule c{out(shape.points[0]), out(shape.points[1]), shape.radius};
        form = b2CreateCapsuleShape(body, &s, &c);
    } else {
        const b2Hull h = hull({shape.points.data(), size_t(shape.count)});
        const b2Polygon p = b2MakePolygon(&h, 0);
        form = b2CreatePolygonShape(body, &s, &p);
    }
    if (put.mass > 0 && put.motion == Motion::Free) {
        b2MassData m = b2Body_GetMassData(body);
        m.rotationalInertia *= put.mass / m.mass, m.mass = put.mass;
        b2Body_SetMassData(body, m);
    }
    const uint64_t number = ++inner->serial;
    inner->all[number] = {body, form, put.motion, put.one_way, put.sensor};
    inner->names[b2StoreShapeId(form)] = {number, put.motion == Motion::Fixed};
    return {number};
}
void World2D::remove(Body b) {
    const auto i = inner->all.find(b.id);
    if (i == inner->all.end()) return;
    b2DestroyBody(i->second.body);                          // isto já acorda quem dormia em cima dele
    inner->gone.push_back(b2StoreShapeId(i->second.shape)), inner->trips.erase(b.id), inner->all.erase(i);
}
bool World2D::has(Body b) const { return inner->all.contains(b.id); }
size_t World2D::size() const { return inner->all.size(); }

Place2D World2D::place(Body b) const {
    if (!has(b)) return {};
    const b2WorldTransform t = b2Body_GetTransform(inner->all.at(b.id).body);
    return {in(t.p), degrees(t.q)};
}
static void stop(b2BodyId b) { b2Body_SetLinearVelocity(b, {0, 0}), b2Body_SetAngularVelocity(b, 0); }
void World2D::place(Body b, const Place2D& at) {
    if (!has(b) || !finite(at)) return;
    const One& o = inner->all.at(b.id);
    const b2WorldTransform to = out(at);
    b2Body_WakeTouching(o.body), b2Body_SetTransform(o.body, to.p, to.q);
    if (o.motion != Motion::Fixed) b2Body_SetAwake(o.body, true);
    if (inner->trips.erase(b.id)) stop(o.body);
}
void World2D::drive(Body b, const Place2D& at, float seconds) { if (has(b) && finite(at) && inner->all.at(b.id).motion == Motion::Driven) inner->trips[b.id] = {at, seconds > 0 ? seconds : Tick}; }
Vec2 World2D::speed(Body b) const { return has(b) ? in(b2Body_GetLinearVelocity(inner->all.at(b.id).body)) : Vec2{}; }
void World2D::speed(Body b, Vec2 v) { if (has(b) && finite(v) && inner->all.at(b.id).motion == Motion::Free) b2Body_SetLinearVelocity(inner->all.at(b.id).body, out(v)); }
void World2D::push(Body b, Vec2 impulse) { if (has(b) && finite(impulse)) b2Body_ApplyLinearImpulseToCenter(inner->all.at(b.id).body, out(impulse), true); }
bool World2D::resting(Body b) const { return has(b) && !b2Body_IsAwake(inner->all.at(b.id).body); }

void World2D::Inner::advance(float seconds) {
    tick = seconds;
    for (auto trip = trips.begin(); trip != trips.end();) {
        auto& [number, t] = *trip;
        const b2BodyId b = all.at(number).body;
        const b2WorldTransform to = out(t.to);
        if (t.left > 1e-5f) b2Body_SetTargetTransform(b, to, std::max(t.left, seconds), true), t.left -= seconds, ++trip;
        else b2Body_SetTransform(b, to.p, to.q), stop(b), trip = trips.erase(trip);  // chegou: sem isto, seguiria andando
    }
    b2World_Step(id, seconds, 4);
    const auto tell = [&](b2ShapeId a, b2ShapeId b, bool began, bool sensor) {
        const uint64_t first = name(a), second = name(b);
        if (!began) held.erase({first, second}), held.erase({second, first});
        if (sensor && fixed(a) && fixed(b)) return;         // o sensor parado não avisa do chão em que está encostado, nem quando um dos dois já saiu
        touches.push_back({{first}, {second}, began, sensor});
    };
    const b2ContactEvents c = b2World_GetContactEvents(id);
    const b2SensorEvents s = b2World_GetSensorEvents(id);
    for (int i = 0; i < c.endCount; i++) tell(c.endEvents[i].shapeIdA, c.endEvents[i].shapeIdB, false, false);
    for (int i = 0; i < s.endCount; i++) tell(s.endEvents[i].sensorShapeId, s.endEvents[i].visitorShapeId, false, true);
    for (int i = 0; i < c.beginCount; i++) tell(c.beginEvents[i].shapeIdA, c.beginEvents[i].shapeIdB, true, false);
    for (int i = 0; i < s.beginCount; i++) tell(s.beginEvents[i].sensorShapeId, s.beginEvents[i].visitorShapeId, true, true);
    for (const uint64_t shape : gone) names.erase(shape);
    gone.clear();
}
static int parts(float seconds) { return std::clamp(int(std::ceil(std::min(seconds, 1.f) * 60 - .01f)), 1, 16); }  // passo comprido vai em pedaços
void World2D::step(float seconds) {
    inner->touches.clear();
    if (!(seconds > 0) || !std::isfinite(seconds)) return;
    for (int i = 0, n = parts(seconds); i < n; i++) inner->advance(seconds / float(n));
}
const std::vector<Touch>& World2D::touches() const { return inner->touches; }

// ---- consultas ----
std::optional<Hit2D> World2D::ray(Vec2 from, Vec2 way, Groups groups) const {
    if (!finite(from) || !finite(way) || !(b2Length(out(way)) > 0)) return {};
    struct Best { const Inner& w; std::optional<Hit2D> hit; float far; } best{*inner, {}, b2Length(out(way))};
    b2World_CastRay(inner->id, out(from), out(way), asked(groups), [](b2ShapeId s, b2Vec2 at, b2Vec2 normal, float share, void* context) {
        auto& b = *static_cast<Best*>(context);
        if (share <= 0 || b2Shape_IsSensor(s)) return -1.f;
        b.hit = {{b.w.name(s)}, in(at), in(normal), b.far * share};
        return share;
    }, &best);
    return best.hit;
}
static b2ShapeProxy proxy(std::span<const Vec2> points, float radius, b2Rot turn) {
    b2Vec2 all[B2_MAX_POLYGON_VERTICES];
    std::transform(points.begin(), points.end(), all, [&](Vec2 v) { return b2RotateVector(turn, out(v)); });
    return b2MakeProxy(all, int(points.size()), radius);
}
std::optional<Hit2D> World2D::sweep(const Shape2D& shape, const Place2D& at, Vec2 way, Groups groups) const {
    if (!finite(at) || !finite(way) || !(b2Length(out(way)) > 0)) return {};
    struct Best { const Inner& w; std::optional<Hit2D> hit; float far; } best{*inner, {}, b2Length(out(way))};
    const b2ShapeProxy form = proxy({shape.points.data(), size_t(shape.count)}, shape.radius, out(at.turn));
    b2World_CastShape(inner->id, out(at.at), &form, out(way), asked(groups), [](b2ShapeId s, b2Vec2 where, b2Vec2 normal, float share, void* context) {
        auto& b = *static_cast<Best*>(context);
        if (b2Shape_IsSensor(s)) return -1.f;
        b.hit = {{b.w.name(s)}, in(where), in(normal), b.far * share};
        return share;
    }, &best);
    return best.hit;
}
std::vector<Body> World2D::touching(const Shape2D& shape, const Place2D& at, Groups groups) const {
    struct All { const Inner& w; std::vector<Body> who; } all{*inner, {}};
    if (!finite(at)) return {};
    const b2ShapeProxy form = proxy({shape.points.data(), size_t(shape.count)}, shape.radius, out(at.turn));
    b2World_OverlapShape(inner->id, out(at.at), &form, asked(groups), [](b2ShapeId s, void* context) {
        auto& a = *static_cast<All*>(context);
        if (!b2Shape_IsSensor(s)) a.who.push_back({a.w.name(s)});
        return true;
    }, &all);
    std::sort(all.who.begin(), all.who.end());
    return all.who;
}

// ---- personagem ----
// O personagem não é empurrado pela conta do Box2D: ele pergunta o que há em volta e decide onde parar. Por isso não treme, não escorrega
// parado numa rampa e anda sempre na mesma velocidade. O corpo dele vai atrás, para os outros baterem nele e os sensores o verem.
struct Character2D::Stride {
    struct Wall { uint64_t who; b2Vec2 normal; float deep; };  // em que a cápsula encosta, para onde isso olha e quanto ela entrou
    World2D::Inner& w;
    uint64_t self;
    const std::vector<uint64_t>& through;                   // as plataformas de que ele está descendo
    b2QueryFilter filter;
    b2Capsule body;
    b2Vec2 up, right;
    float flat, walkable, tick;                             // o cosseno da mais íngreme que segura, sendo de um lado só, o da que se sobe, e o tempo do passo
    bool walking;                                           // com o pé no chão, a rampa íngreme é parede
    bool dropping = false;                                  // começou a descer agora: nenhuma plataforma de um lado só conta
    std::vector<Wall> near{}, hits{};                       // em que se encosta agora, e em que se bateu no caminho

    // A plataforma de um lado só conta para quem está com o pé no topo dela, ou chegando lá por cima.
    bool counts(uint64_t who, b2Vec2 normal, float deep) const {
        const One& o = w.all.at(who);
        if (who == self || o.sensor) return false;
        if (!o.one_way) return true;
        if (dropping || std::find(through.begin(), through.end(), who) != through.end()) return false;
        const b2Vec2 top = w.over(o);
        return b2Dot(normal, top) >= flat && deep <= 4 * Slop + std::max(0.f, b2Dot(b2Body_GetLinearVelocity(o.body), top)) * tick;
    }
    void look(b2Vec2 at) {
        near.clear();
        b2World_CollideMover(w.id, at, &body, filter, [](b2ShapeId s, const b2PlaneResult* p, void* context) {
            auto& me = *static_cast<Stride*>(context);
            if (const uint64_t who = me.w.name(s); me.counts(who, p->plane.normal, p->plane.offset)) me.near.push_back({who, p->plane.normal, p->plane.offset});
            return true;
        }, this);
    }
    std::vector<uint64_t> platforms(b2Vec2 at) const {      // as de um lado só em que ele encosta, contem ou não
        struct All { const World2D::Inner& w; std::vector<uint64_t> who; } all{w, {}};
        b2World_CollideMover(w.id, at, &body, filter, [](b2ShapeId s, const b2PlaneResult*, void* context) {
            auto& a = *static_cast<All*>(context);
            if (const uint64_t who = a.w.name(s); a.w.all.at(who).one_way) a.who.push_back(who);
            return true;
        }, &all);
        return all.who;
    }
    // Quanto de `way` dá para andar até bater, de 0 a 1. Quem já está encostado fica com `look`.
    float cast(b2Vec2 at, b2Vec2 way, Wall* hit = nullptr) const {
        struct Best { const Stride& me; b2Vec2 way; Wall hit; float share; } best{*this, way, {}, 1};
        if (!(b2LengthSquared(way) > 1e-12f)) return 1;
        const b2ShapeProxy thin = b2MakeProxy(&body.center1, 2, body.radius - Skin);
        b2World_CastShape(w.id, at, &thin, way, filter, [](b2ShapeId s, b2Vec2, b2Vec2 normal, float share, void* context) {
            auto& b = *static_cast<Best*>(context);
            const uint64_t who = b.me.w.name(s);
            if (share <= 0 || !b.me.counts(who, normal, 0) || (b.me.w.all.at(who).one_way && b2Dot(b.way, normal) >= 0)) return -1.f;
            b.hit = {who, normal, 0}, b.share = share;
            return share;
        }, &best);
        if (hit) *hit = best.hit;
        return best.share;
    }
    b2Vec2 slide(b2Vec2 at, b2Vec2 way) {                   // anda, e escorrega pelo que encontra
        const b2Vec2 to = at + way;
        for (int turn = 0; turn < 5; turn++) {
            look(at);
            std::vector<b2CollisionPlane> planes;
            for (const Wall& n : near) {
                b2Plane p{n.normal, n.deep};
                if (w.all.at(n.who).motion == Motion::Free) p.offset = std::min(n.deep, Slop);  // o solto barra, mas não empurra: quem sai é ele
                const float lean = b2Dot(n.normal, up), aside = b2Dot(n.normal, right);
                if (walking && lean > 0 && lean < walkable) p = {aside < 0 ? -right : right, (n.deep - Slop) / std::fabs(aside) + Slop};
                planes.push_back({p, FLT_MAX, 0, true});
            }
            b2Vec2 step = b2SolvePlanes(to - at, planes.data(), int(planes.size())).delta;
            step = cast(at, step) * step, at = at + step;
            for (size_t i = 0; i < near.size(); i++) if (planes[i].push > 0) hits.push_back(near[i]);
            if (b2LengthSquared(step) < 1e-8f) break;
        }
        return at;
    }
    // O chão até `reach` para baixo. Se há, encosta nele, sem andar para o lado: é o que impede de escorregar parado.
    std::optional<Wall> floor(b2Vec2& at, float reach) {
        Wall under{};
        if (const float share = cast(at, -reach * up, &under); share < 1 && b2Dot(under.normal, up) >= walkable) {
            at = at - share * reach * up, look(at);
            float lift = -FLT_MAX;
            for (const Wall& n : near) if (const float lean = b2Dot(n.normal, up); lean >= walkable) lift = std::max(lift, (n.deep - Slop) / lean);
            if (lift > -FLT_MAX) at = at + lift * up;
            return under;
        }
        // Entalado entre duas quinas, nenhuma serve de chão sozinha, e as duas juntas seguram.
        look(at);
        const Wall *left = nullptr, *other = nullptr;
        for (const Wall& n : near) if (b2Dot(n.normal, up) > .1f) (b2Dot(n.normal, right) > 0 ? left : other) = &n;
        if (left && other) return Wall{left->who, up, 0};
        return {};
    }
};

static std::array<float, 4> spot_of(b2BodyId b) { const b2WorldTransform t = b2Body_GetTransform(b); return {t.p.x, t.p.y, t.q.c, t.q.s}; }

Character2D::Character2D(World2D& w, Vec2 at, float r, float h, int g, Groups m) : world(w), where(at), radius(0), height(0), group(g), meets(m) { reshape(at, r, h, g, m); }
void Character2D::reshape(Vec2 place, float r, float h, int g, Groups m) {
    if (r != radius || h != height || g != group || m != meets) {
        if (!(r > 2 * Skin)) throw std::invalid_argument("personagem: o raio é maior que dois centímetros");
        const Body now = world.add(Shape2D::capsule(r - Skin, h - 2 * Skin),  // mais magro: assim o corpo não empurra por conta própria o que ele só encosta
                                   {.at = {place}, .motion = Motion::Driven, .group = g, .meets = m});
        b2Body_EnableSleeping(world.inner->all.at(now.id).body, false);
        world.remove(self), self = now, radius = r, height = h, group = g, meets = m;
    }
    if (finite(place)) where = place, world.place(self, {place});
}
Character2D::~Character2D() { world.remove(self); }

static b2Vec2 up_in(b2WorldId w) { const b2Vec2 g = b2World_GetGravity(w); return b2LengthSquared(g) > 0 ? -b2Normalize(g) : b2Vec2{0, -1}; }

Vec2 Character2D::speed() const { const b2Vec2 up = up_in(world.inner->id), right{-up.y, up.x}; return in(along * (on_ground ? b2Vec2{-slope.y, slope.x} : right) + rise * up); }
void Character2D::speed(Vec2 v) {
    if (!finite(v)) return;
    const b2Vec2 up = up_in(world.inner->id);
    along = b2Dot(out(v), {-up.y, up.x}), rise = b2Dot(out(v), up), rush = 0, jumping = false;
    if (rise > 0) on_ground = false, late = 0;
}
void Character2D::dash(Vec2 v, float seconds) { if (finite(v) && std::isfinite(seconds) && seconds > 0) speed(v), rush = seconds; }
void Character2D::at(Vec2 place) { if (finite(place)) where = place, along = rise = late = early = rush = 0, on_ground = jumping = dropping = false, side = 0, through.clear(), world.place(self, {place}); }

static void check(const Skills& s) {
    const auto fits = [](float v, const char* name) { if (!std::isfinite(v) || v < 0) throw std::invalid_argument("personagem: skills." + std::string(name) + " é um número, de zero para cima"); };
    fits(s.speed, "speed"), fits(s.gain, "gain"), fits(s.air_gain, "air_gain"), fits(s.jump, "jump"), fits(s.fall, "fall");
    fits(s.late, "late"), fits(s.early, "early"), fits(s.strength, "strength");
    if (!(s.steep >= 1 && s.steep <= 89)) throw std::invalid_argument("personagem: skills.steep vai de 1 a 89 graus");
}
void Character2D::step(const Intent& wants, float seconds) {
    check(skills);
    if (!(seconds > 0) || !world.has(self)) return;
    if (const int n = parts(seconds); n > 1) { for (int i = 0; i < n; i++) step(wants, seconds / float(n)); return; }
    World2D::Inner& w = *world.inner;
    const auto one = [&](uint64_t who) -> const One* { const auto i = w.all.find(who); return i == w.all.end() ? nullptr : &i->second; };
    const b2Vec2 up = up_in(w.id), right{-up.y, up.x}, before = out(where);
    const float gravity = b2Length(b2World_GetGravity(w.id)), way = std::isfinite(wants.way) ? std::clamp(wants.way, -1.f, 1.f) : 0;
    const float half = height / 2 - radius, walkable = float(turned(skills.steep).c);
    Stride stride{w, self.id, through, {uint64_t(1) << group, meets}, {half * up, -half * up, radius}, up, right, std::clamp(walkable, .5f, Flat), walkable, seconds, on_ground, dropping};
    b2Vec2 at = before;

    // Quem está em cima de algo que se mexeu vai junto com o ponto em que pisa: no que gira, o meio do corpo iria muito mais longe.
    b2Vec2 lead{0, 0};
    if (const One* under = on_ground ? one(floor.id) : nullptr; !under) on_ground = stride.walking = false;
    else if (const auto now = spot_of(under->body); now != spot) {
        const b2WorldTransform was{{spot[0], spot[1]}, {spot[2], spot[3]}};
        const b2Vec2 foot = at - half * up - radius * out(slope);
        lead = b2TransformPoint(b2Body_GetTransform(under->body), b2InvTransformPoint(was, foot)) - foot;
        at = stride.slide(at, lead), stride.hits.clear();
        carried = in((1 / seconds) * lead);
    } else carried = {};

    // O que ele quer.
    const float most = (on_ground ? skills.gain : skills.air_gain) * seconds, target = way * skills.speed;
    if (!(rush > 0)) along += std::clamp(target - along, -most, most);
    early = wants.jump && !held ? skills.early : early - seconds, held = wants.jump;
    late = on_ground ? skills.late : late - seconds;
    const One* under = on_ground ? one(floor.id) : nullptr;
    if (wants.drop && under && under->one_way) {       // sai com a velocidade que tinha: a da rampa em que andava e a de quem o levava
        const b2Vec2 v = along * b2Vec2{-slope.y, slope.x} + out(carried);
        along = b2Dot(v, right), rise = std::min(0.f, b2Dot(v, up)), dropped = late = early = rush = 0;
        dropping = stride.dropping = true, on_ground = stride.walking = false;
    }
    const bool jumps = early > 0 && late > 0;
    if (jumps) {
        along += b2Dot(out(carried), right), rise = std::sqrt(2 * gravity * std::max(0.f, skills.jump)) + std::max(0.f, b2Dot(out(carried), up));
        on_ground = stride.walking = false, jumping = true, late = early = rush = 0;
    }
    const bool walked = on_ground, rushed = rush > 0, dives = rushed && rise < 0;
    b2Vec2 move;
    if (walked) rise = 0, move = along * seconds * b2Vec2{-slope.y, slope.x};
    else {
        if (jumping && !held && rise > 0) rise *= .5f, jumping = false;  // soltou o botão: sobe menos
        const float was = rise;
        if (!(rush > 0)) rise = std::max(rise - gravity * seconds, -skills.fall);
        move = along * seconds * right + (was + rise) / 2 * seconds * up;
    }
    at = stride.slide(at, move);
    rush = rush > 1.5f * seconds ? rush - seconds : 0;      // o que sobra menor que meio passo é só arredondamento

    // Empurra o que é solto e está no caminho, e perde a velocidade que ia para dentro do que o parou.
    const float eager = along;
    side = 0;
    std::set<uint64_t> pushed;
    for (const Stride::Wall& h : stride.hits) {
        const One& o = w.all.at(h.who);
        const float lean = b2Dot(h.normal, up), aside = b2Dot(h.normal, right);
        if (lean >= stride.walkable) continue;              // chão
        if (lean <= -stride.walkable) {                     // teto
            if (b2Dot(move - seconds * b2Body_GetLinearVelocity(o.body), h.normal) < 0) rush = 0;  // só roçar nele não acaba o arranco
            rise = std::min(rise, 0.f);
            continue;
        }
        if (std::fabs(lean) < .5f && o.motion == Motion::Free && eager * aside < 0 && pushed.insert(h.who).second) {
            const float mass = b2Body_GetMass(o.body), misses = std::fabs(eager) - b2Dot(b2Body_GetLinearVelocity(o.body), aside < 0 ? right : -right);
            if (misses > 0) b2Body_ApplyLinearImpulseToCenter(o.body, std::min(skills.strength * seconds, mass * misses) * (aside < 0 ? right : -right), true);
        }
        if (std::fabs(lean) < .2f && o.motion != Motion::Free) side = aside > 0 ? -1 : 1;
        const b2Vec2 speed = along * right + rise * up - b2Body_GetLinearVelocity(o.body);
        if (const float into = b2Dot(speed, h.normal); into < 0) {
            const b2Vec2 loses = -into * h.normal;
            rush = 0;
            if (walked) along = aside * eager < 0 ? b2Dot(b2Body_GetLinearVelocity(o.body), right) : along;
            else along += b2Dot(loses, right), rise += b2Dot(loses, up);
        }
    }

    if (rushed && !(rush > 0)) rise = std::min(rise, 0.f);  // acabado o arranco, não sobra subida: ele vai até onde se pediu

    // O chão. Quem já andava nele o acompanha na descida; quem cai só para quando chega.
    std::optional<Stride::Wall> found;
    if (rise <= 0) found = stride.floor(at, walked ? .1f + std::fabs(along) * seconds * 1.5f : .02f);
    on_ground = found.has_value();
    if (found) floor = {found->who}, slope = in(found->normal), spot = spot_of(w.all.at(found->who).body), rise = 0, jumping = dropping = false, through.clear();
    if (found && dives) rush = 0;
    // Descendo: as vizinhas em que encosta também se atravessam, até ele estar fundo demais para a quina delas o segurar. Cada uma volta a
    // valer quando ele a larga.
    if (dropping || !through.empty()) {
        std::vector<uint64_t> touched = stride.platforms(at);
        if (!dropping) std::erase_if(touched, [&](uint64_t who) { return std::find(through.begin(), through.end(), who) == through.end(); });
        through = std::move(touched), dropped += b2Dot(before - at, up);
        dropping = dropping && !through.empty() && dropped < radius - stride.flat * (radius - 4 * Slop);
    }
    if (b2DistanceSquared(at, before) < 1e-10f) return;     // parado de verdade, sem o resto da conta
    where = in(at);
    const b2BodyId mine = w.all.at(self.id).body;
    b2Body_WakeTouching(mine), b2Body_SetTransform(mine, at, b2Rot_identity);
}

}  // namespace atelie
