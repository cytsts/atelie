// SPDX-License-Identifier: MIT
// O único arquivo que conhece o Jolt.
#include <Jolt/Jolt.h>

#include <Jolt/Core/Factory.h>
#include <Jolt/Core/JobSystemSingleThreaded.h>
#include <Jolt/Core/JobSystemThreadPool.h>
#include <Jolt/Core/TempAllocator.h>
#include <Jolt/Physics/Body/BodyCreationSettings.h>
#include <Jolt/Physics/Body/BodyLock.h>
#include <Jolt/Physics/Collision/CastResult.h>
#include <Jolt/Physics/Collision/CollideShape.h>
#include <Jolt/Physics/Collision/CollisionCollectorImpl.h>
#include <Jolt/Physics/Collision/RayCast.h>
#include <Jolt/Physics/Collision/Shape/BoxShape.h>
#include <Jolt/Physics/Collision/Shape/CapsuleShape.h>
#include <Jolt/Physics/Collision/Shape/HeightFieldShape.h>
#include <Jolt/Physics/Collision/Shape/MeshShape.h>
#include <Jolt/Physics/Collision/Shape/RotatedTranslatedShape.h>
#include <Jolt/Physics/Collision/Shape/ScaledShape.h>
#include <Jolt/Physics/Collision/Shape/SphereShape.h>
#include <Jolt/Physics/Collision/ShapeCast.h>
#include <Jolt/Physics/PhysicsSystem.h>
#include <Jolt/RegisterTypes.h>

#include <cstdarg>
#include <map>

#include "atelie/physics.h"

namespace atelie {

static JPH::Vec3 out(Vec3 v) { return {v.x, v.y, v.z}; }
static JPH::Quat out(Quat q) { q = normalize(q); return {q.x, q.y, q.z, q.w}; }
static Vec3 in(JPH::Vec3 v) { return {v.GetX(), v.GetY(), v.GetZ()}; }
static Rigid in(JPH::Vec3 v, JPH::Quat q) { return {{q.GetX(), q.GetY(), q.GetZ(), q.GetW()}, in(v)}; }

static void say(const char* text, ...) {
    va_list rest;
    va_start(rest, text);
    vfprintf(stderr, text, rest), fputc('\n', stderr);
    va_end(rest);
}
static void start() {                                       // uma vez no programa, antes de qualquer forma
    static const struct Library {
        Library() {
            JPH::RegisterDefaultAllocator();
            JPH::Trace = say;
            JPH::Factory::sInstance = new JPH::Factory;
            JPH::RegisterTypes();
        }
        ~Library() { JPH::UnregisterTypes(), delete std::exchange(JPH::Factory::sInstance, nullptr); }
    } library;
}

// ---- formas ----
struct Shape::Inner { JPH::ShapeRefC shape; };

static bool finite(Vec3 v) { return std::isfinite(v.x) && std::isfinite(v.y) && std::isfinite(v.z); }
static bool finite(const Rigid& a) { return finite(a.t) && finite(Vec3{a.r.x, a.r.y, a.r.z}) && std::isfinite(a.r.w); }
template <class Settings> static JPH::ShapeRefC made(const Settings& s, const char* what) {
    const auto result = s.Create();
    if (result.HasError()) throw std::invalid_argument(std::string(what) + ": " + result.GetError().c_str());
    return result.Get();
}
static JPH::Quat upright() { return JPH::Quat::sRotation(JPH::Vec3::sAxisX(), JPH::JPH_PI / 2); }  // no Jolt, y é para cima

Shape Shape::box(Vec3 size) {
    start();
    const float least = std::min({size.x, size.y, size.z});
    if (!finite(size) || !(least > 0)) throw std::invalid_argument("caixa: as três medidas são maiores que zero");
    return Shape(std::make_shared<Inner>(Inner{made(JPH::BoxShapeSettings(out(size * .5f), std::min(JPH::cDefaultConvexRadius, least * .1f)), "caixa")}));
}
Shape Shape::ball(float radius) {
    start();
    if (!std::isfinite(radius) || !(radius > 0)) throw std::invalid_argument("bola: o raio é maior que zero");
    return Shape(std::make_shared<Inner>(Inner{made(JPH::SphereShapeSettings(radius), "bola")}));
}
Shape Shape::capsule(float radius, float height) {
    start();
    if (!std::isfinite(height) || !(radius > 0) || !(height > radius * 2)) throw std::invalid_argument("cápsula: a altura conta com as pontas, e é maior que dois raios");
    return Shape(std::make_shared<Inner>(Inner{made(JPH::RotatedTranslatedShapeSettings(JPH::Vec3::sZero(), upright(), new JPH::CapsuleShapeSettings(height / 2 - radius, radius)), "cápsula")}));
}
Shape Shape::mesh(std::span<const Vec3> points, std::span<const uint32_t> triangles) {
    start();
    if (triangles.empty() || triangles.size() % 3) throw std::invalid_argument("malha: são três índices por triângulo");
    JPH::VertexList all;
    for (const Vec3 p : points) if (all.emplace_back(p.x, p.y, p.z); !finite(p)) throw std::invalid_argument("malha: há um ponto que não é número");
    JPH::IndexedTriangleList faces;
    for (size_t i = 0; i < triangles.size(); i += 3) {
        if (std::max({triangles[i], triangles[i + 1], triangles[i + 2]}) >= points.size()) throw std::invalid_argument("malha: um triângulo usa um ponto que não existe");
        faces.emplace_back(triangles[i], triangles[i + 1], triangles[i + 2], 0);
    }
    return Shape(std::make_shared<Inner>(Inner{made(JPH::MeshShapeSettings(std::move(all), std::move(faces)), "malha")}));
}
Shape Shape::terrain(std::span<const float> heights, int columns, float step) {
    start();
    const int rows = columns > 1 ? int(heights.size() / size_t(columns)) : 0;
    if (rows < 2 || size_t(rows) * size_t(columns) != heights.size() || !std::isfinite(step) || !(step > 0)) throw std::invalid_argument("terreno: são linhas inteiras, ao menos duas por duas, com um passo maior que zero");
    // O do Jolt é quadrado, com y para cima. De pé, a linha dele que cresce vai para o nosso y negativo: por isso entra de trás para a frente.
    const int side = std::max({rows, columns, 4});          // menos que quatro ele não aceita
    JPH::HeightFieldShapeSettings s;
    s.mSampleCount = JPH::uint32(side), s.mScale = JPH::Vec3(step, 1, step), s.mOffset = JPH::Vec3(0, 0, -float(side - 1) * step);
    s.mHeightSamples.resize(size_t(side) * size_t(side), JPH::HeightFieldShapeConstants::cNoCollisionValue);
    for (int row = 0; row < rows; row++) for (int column = 0; column < columns; column++) {
        const float h = heights[size_t(row) * size_t(columns) + size_t(column)];
        if (std::isfinite(h)) s.mHeightSamples[size_t(side - 1 - row) * size_t(side) + size_t(column)] = h;
    }
    s.mBitsPerSample = s.CalculateBitsPerSampleForError(.002f);
    return Shape(std::make_shared<Inner>(Inner{made(JPH::RotatedTranslatedShapeSettings(JPH::Vec3::sZero(), upright(), made(s, "terreno")), "terreno")}));
}
Shape Shape::scaled(Vec3 times) const {
    const JPH::Vec3 s = out(times);
    if (!finite(times) || !inner->shape->IsValidScale(s)) throw std::invalid_argument("escala: não pode ser zero, e bola e cápsula crescem igual para todo lado");
    if (inner->shape->GetSubType() == JPH::EShapeSubType::Scaled) return Shape(std::make_shared<Inner>(Inner{new JPH::ScaledShape(static_cast<const JPH::ScaledShape&>(*inner->shape).GetInnerShape(), static_cast<const JPH::ScaledShape&>(*inner->shape).GetScale() * s)}));
    return Shape(std::make_shared<Inner>(Inner{new JPH::ScaledShape(inner->shape, s)}));
}

// ---- grupos ----
// A camada de um corpo diz se ele se mexe, o grupo dele e com quem bate.
static JPH::ObjectLayer layer(bool moves, int group, Groups meets) { return JPH::ObjectLayer(uint32_t(meets) << 8 | uint32_t(group & 15) << 1 | uint32_t(moves)); }
static bool agrees(JPH::ObjectLayer a, JPH::ObjectLayer b) { return uint32_t(a) >> 8 >> (uint32_t(b) >> 1 & 15) & 1; }

struct Layers final : JPH::BroadPhaseLayerInterface, JPH::ObjectVsBroadPhaseLayerFilter, JPH::ObjectLayerPairFilter {
    JPH::uint GetNumBroadPhaseLayers() const override { return 2; }
    JPH::BroadPhaseLayer GetBroadPhaseLayer(JPH::ObjectLayer l) const override { return JPH::BroadPhaseLayer(JPH::uint8(uint32_t(l) & 1)); }
    bool ShouldCollide(JPH::ObjectLayer l, JPH::BroadPhaseLayer to) const override { return uint32_t(l) & 1 || JPH::BroadPhaseLayer::Type(to) == 1; }
    bool ShouldCollide(JPH::ObjectLayer a, JPH::ObjectLayer b) const override { return agrees(a, b) && agrees(b, a); }
#if defined(JPH_EXTERNAL_PROFILE) || defined(JPH_PROFILE_ENABLED)
    const char* GetBroadPhaseLayerName(JPH::BroadPhaseLayer) const override { return ""; }
#endif
};
struct Asked final : JPH::ObjectLayerFilter {
    explicit Asked(Groups g) : groups(g) {}
    bool ShouldCollide(JPH::ObjectLayer l) const override { return groups >> (uint32_t(l) >> 1 & 15) & 1; }
    Groups groups;
};

// ---- mundo ----
struct World::Inner {
    Layers layers;
    JPH::TempAllocatorImplWithMallocFallback scratch{16 << 20};
    std::unique_ptr<JPH::JobSystem> jobs;
    JPH::PhysicsSystem all;
    size_t fresh = 0;                                       // quantos entraram desde que a busca foi arrumada
    uint64_t serial = 0;
    struct Trip { Rigid to; float left; };
    std::map<uint64_t, Trip> trips;                         // os que estão sendo levados
    JPH::BodyInterface& bodies() { return all.GetBodyInterface(); }
    void wake_around(JPH::BodyID id) {                      // quem dormia encostado nele perdeu o apoio
        JPH::AABox around = bodies().GetTransformedShape(id).GetWorldSpaceBounds();
        around.ExpandBy(JPH::Vec3::sReplicate(.05f));
        bodies().ActivateBodiesInAABox(around, {}, {});
    }
};
// O Jolt reaproveita o número depois de 256 trocas. O nosso leva também a ordem de entrada, guardada no corpo.
static JPH::BodyID real(Body b) { return JPH::BodyID(uint32_t(b.id)); }
static Body ours(const JPH::PhysicsSystem& all, JPH::BodyID id) { return {all.GetBodyInterface().GetUserData(id)}; }

World::World(Vec3 gravity, uint32_t most, int threads) {
    start();
    inner = std::make_unique<Inner>();
    if (threads <= 0) threads = std::clamp(int(std::thread::hardware_concurrency()) / 2, 1, 8);
    if (threads == 1) inner->jobs = std::make_unique<JPH::JobSystemSingleThreaded>(JPH::cMaxPhysicsJobs);
    else inner->jobs = std::make_unique<JPH::JobSystemThreadPool>(JPH::cMaxPhysicsJobs, JPH::cMaxPhysicsBarriers, threads - 1);  // quem chama trabalha junto
    most = std::clamp(most, 1u, 1u << 20);
    inner->all.Init(most, 0, std::max(most, 1024u), std::clamp(most, 1024u, 32768u), inner->layers, inner->layers, inner->layers);
    inner->all.SetGravity(out(gravity));
}
World::~World() {
    JPH::BodyIDVector ids;
    inner->all.GetBodies(ids);
    if (!ids.empty()) inner->bodies().RemoveBodies(ids.data(), int(ids.size())), inner->bodies().DestroyBodies(ids.data(), int(ids.size()));
}

Body World::add(const Shape& shape, const Put& put) {
    const JPH::Shape* form = shape.inner->shape;
    if (put.motion != Motion::Fixed && form->MustBeStatic()) throw std::invalid_argument("malha e terreno só servem a corpo parado");
    if (!finite(put.at) || !finite(put.speed) || !std::isfinite(put.mass) || put.mass < 0) throw std::invalid_argument("o corpo entra num lugar, com velocidade e massa que sejam números");
    if (!(put.friction >= 0 && put.friction <= 1) || !(put.bounce >= 0 && put.bounce <= 1)) throw std::invalid_argument("atrito e quique vão de 0 a 1");
    if (put.group < 0 || put.group > 15) throw std::invalid_argument("o grupo vai de 0 a 15");
    const bool moves = put.motion != Motion::Fixed;
    JPH::BodyCreationSettings s(form, out(put.at.t), out(put.at.r), put.motion == Motion::Free ? JPH::EMotionType::Dynamic : moves ? JPH::EMotionType::Kinematic : JPH::EMotionType::Static, layer(moves, put.group, put.meets));
    s.mFriction = put.friction, s.mRestitution = put.bounce, s.mLinearDamping = 0;  // sem ar: o que se atira cai onde a conta diz
    if (put.motion == Motion::Free) s.mLinearVelocity = out(put.speed);
    if (put.mass > 0) s.mOverrideMassProperties = JPH::EOverrideMassProperties::CalculateInertia, s.mMassPropertiesOverride.mMass = put.mass;
    if (put.fast) s.mMotionQuality = JPH::EMotionQuality::LinearCast;
    const JPH::BodyID id = inner->bodies().CreateAndAddBody(s, moves ? JPH::EActivation::Activate : JPH::EActivation::DontActivate);
    if (id.IsInvalid()) throw std::length_error("o mundo está cheio: crie-o com lugar para mais corpos");
    inner->fresh++;
    const Body b{++inner->serial << 32 | id.GetIndexAndSequenceNumber()};
    inner->bodies().SetUserData(id, b.id);
    return b;
}
void World::remove(Body b) { if (has(b)) inner->trips.erase(b.id), inner->wake_around(real(b)), inner->bodies().RemoveBody(real(b)), inner->bodies().DestroyBody(real(b)); }
bool World::has(Body b) const { return b && inner->bodies().GetUserData(real(b)) == b.id; }
size_t World::size() const { return inner->all.GetNumBodies(); }

Rigid World::place(Body b) const {
    if (!has(b)) return {};
    JPH::RVec3 at;
    JPH::Quat turn;
    inner->bodies().GetPositionAndRotation(real(b), at, turn);
    return in(at, turn);
}
void World::place(Body b, const Rigid& at) {
    if (!has(b) || !finite(at)) return;
    inner->wake_around(real(b)), inner->bodies().SetPositionAndRotation(real(b), out(at.t), out(at.r), JPH::EActivation::Activate);
    if (inner->trips.erase(b.id)) inner->bodies().SetLinearAndAngularVelocity(real(b), {}, {});
}
void World::drive(Body b, const Rigid& at, float seconds) { if (has(b) && finite(at) && inner->bodies().GetMotionType(real(b)) == JPH::EMotionType::Kinematic) inner->trips[b.id] = {at, seconds > 0 ? seconds : Tick}; }
Vec3 World::speed(Body b) const { return has(b) ? in(inner->bodies().GetLinearVelocity(real(b))) : Vec3{}; }
void World::push(Body b, Vec3 impulse) { if (has(b)) inner->bodies().AddImpulse(real(b), out(impulse)); }
bool World::resting(Body b) const { return has(b) && !inner->bodies().IsActive(real(b)); }

bool World::step(float seconds) {
    if (!(seconds > 0)) return true;
    for (auto trip = inner->trips.begin(); trip != inner->trips.end();) {
        auto& [id, t] = *trip;
        if (t.left > 1e-5f) inner->bodies().MoveKinematic(real({id}), out(t.to.t), out(t.to.r), std::max(t.left, seconds)), t.left -= seconds, ++trip;
        else inner->bodies().SetLinearAndAngularVelocity(real({id}), {}, {}), trip = inner->trips.erase(trip);  // chegou: sem isto, seguiria andando
    }
    if (inner->fresh > 64) inner->all.OptimizeBroadPhase(), inner->fresh = 0;
    const int parts = std::clamp(int(std::ceil(seconds * 60 - .01f)), 1, 16);  // passo comprido vai em pedaços, ou os corpos se atravessam
    return inner->all.Update(seconds, parts, &inner->scratch, inner->jobs.get()) == JPH::EPhysicsUpdateError::None;
}

// ---- consultas ----
static Hit hit(const JPH::PhysicsSystem& all, JPH::BodyID body, JPH::SubShapeID part, Vec3 from, Vec3 way, float share) {
    Hit h{ours(all, body), from + way * share, {}, length(way) * share};
    if (const JPH::BodyLockRead lock(all.GetBodyLockInterface(), body); lock.Succeeded()) h.normal = in(lock.GetBody().GetWorldSpaceSurfaceNormal(part, out(h.at)));
    if (dot(h.normal, way) > 0) h.normal = -h.normal;       // a parede vista por trás também olha para quem a acertou
    return h;
}
std::optional<Hit> World::ray(Vec3 from, Vec3 way, Groups groups) const {
    if (!finite(from) || !finite(way) || !(length(way) > 0)) return {};
    JPH::RayCastSettings s;
    s.SetBackFaceMode(JPH::EBackFaceMode::CollideWithBackFaces);
    JPH::ClosestHitCollisionCollector<JPH::CastRayCollector> found;
    inner->all.GetNarrowPhaseQuery().CastRay(JPH::RRayCast(out(from), out(way)), s, found, {}, Asked(groups));
    if (!found.HadHit()) return {};
    return hit(inner->all, found.mHit.mBodyID, found.mHit.mSubShapeID2, from, way, found.mHit.mFraction);
}
static JPH::RMat44 middle(const JPH::Shape* s, const Rigid& at) { return JPH::RMat44::sRotationTranslation(out(at.r), out(at.t)).PreTranslated(s->GetCenterOfMass()); }

std::optional<Hit> World::sweep(const Shape& shape, const Rigid& at, Vec3 way, Groups groups) const {
    const JPH::Shape* form = shape.inner->shape;
    if (form->MustBeStatic()) throw std::invalid_argument("malha e terreno não andam");
    if (!finite(at) || !finite(way) || !(length(way) > 0)) return {};
    JPH::ShapeCastSettings s;
    s.SetBackFaceMode(JPH::EBackFaceMode::CollideWithBackFaces), s.mReturnDeepestPoint = true;
    JPH::ClosestHitCollisionCollector<JPH::CastShapeCollector> found;
    inner->all.GetNarrowPhaseQuery().CastShape(JPH::RShapeCast(form, JPH::Vec3::sOne(), middle(form, at), out(way)), s, JPH::RVec3::sZero(), found, {}, Asked(groups));
    if (!found.HadHit()) return {};
    const auto& f = found.mHit;
    return Hit{ours(inner->all, f.mBodyID2), in(f.mContactPointOn2), normalize(-in(f.mPenetrationAxis)), length(way) * f.mFraction};
}
std::vector<Body> World::touching(const Shape& shape, const Rigid& at, Groups groups) const {
    const JPH::Shape* form = shape.inner->shape;
    if (form->MustBeStatic()) throw std::invalid_argument("pergunte com caixa, bola ou cápsula");
    std::vector<Body> all;
    if (!finite(at)) return all;
    JPH::CollideShapeSettings s;
    s.mBackFaceMode = JPH::EBackFaceMode::CollideWithBackFaces;
    JPH::AllHitCollisionCollector<JPH::CollideShapeCollector> found;
    inner->all.GetNarrowPhaseQuery().CollideShape(form, JPH::Vec3::sOne(), middle(form, at), s, JPH::RVec3::sZero(), found, {}, Asked(groups));
    for (const auto& f : found.mHits) all.push_back(ours(inner->all, f.mBodyID2));
    std::sort(all.begin(), all.end());                      // uma malha responde por triângulo, e aqui o corpo aparece uma vez
    all.erase(std::unique(all.begin(), all.end()), all.end());
    return all;
}

}  // namespace atelie
