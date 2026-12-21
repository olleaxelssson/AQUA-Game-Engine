#include <engine/studio.hpp>
#include <Jolt/Jolt.h>
#include <Jolt/RegisterTypes.h>
#include <Jolt/Core/Factory.h>
#include <Jolt/Core/TempAllocator.h>
#include <Jolt/Core/JobSystemThreadPool.h>
#include <Jolt/Physics/PhysicsSystem.h>
#include <Jolt/Physics/Body/BodyCreationSettings.h>
#include <Jolt/Physics/Collision/Shape/BoxShape.h>
#include <Jolt/Physics/Collision/Shape/SphereShape.h>
#include <Jolt/Physics/Collision/Shape/RotatedTranslatedShape.h>
#include <Jolt/Physics/Collision/ObjectLayerPairFilterMask.h>
#include <Jolt/Physics/Collision/BroadPhase/BroadPhaseLayerInterfaceMask.h>
#include <Jolt/Physics/Collision/BroadPhase/ObjectVsBroadPhaseLayerFilterMask.h>
#include <Jolt/Physics/Collision/RayCast.h>
#include <Jolt/Physics/Collision/CastResult.h>
#include <Jolt/Physics/Body/BodyLock.h>
#include <mutex>
#include <unordered_map>
#include <bx/math.h>
namespace engine {
namespace {
struct Registry {
    Registry() {
        if (JPH::Factory::sInstance)
            throw std::runtime_error("Jolt already initialized externally");
        JPH::RegisterDefaultAllocator();
        JPH::Factory::sInstance = new JPH::Factory;
        JPH::RegisterTypes();
    }
    ~Registry() {
        JPH::UnregisterTypes();
        delete JPH::Factory::sInstance;
        JPH::Factory::sInstance = nullptr;
    }
};
JPH::Vec3 j(Vec3 v) { return {v.x, v.y, v.z}; }
JPH::RefConst<JPH::Shape> shapeFor(const Object& o) {
    auto scale = j(o.transform.scale);
    if (o.model == "@sphere")
        return new JPH::SphereShape(scale.GetX() * .5f);
    if (o.model == "@box")
        return new JPH::BoxShape(scale * .5f, .01f);
    auto vertices = readModel(o.model);
    auto lo = j(vertices.front().pos), hi = lo;
    for (auto& v : vertices) {
        lo = JPH::Vec3::sMin(lo, j(v.pos));
        hi = JPH::Vec3::sMax(hi, j(v.pos));
    }
    auto half = JPH::Vec3::sMax((hi - lo) * scale * .5f, JPH::Vec3::sReplicate(.025f));
    return new JPH::RotatedTranslatedShape((hi + lo) * scale * .5f, JPH::Quat::sIdentity(),
                                           new JPH::BoxShape(half, .01f));
}
} // namespace
// Records contact begin and end events. Jolt calls it from its worker threads during step().
struct Listener : JPH::ContactListener {
    std::mutex lock;
    std::unordered_map<JPH::uint32, size_t> objects; // Body ID to object index. Fixed after construction.
    std::vector<Physics::Contact> events;
    void add(JPH::BodyID a, JPH::BodyID b, bool begin, bool trigger) {
        auto i = objects.at(a.GetIndexAndSequenceNumber()), k = objects.at(b.GetIndexAndSequenceNumber());
        std::lock_guard hold(lock);
        events.push_back({std::min(i, k), std::max(i, k), begin, trigger});
    }
    void OnContactAdded(const JPH::Body& a, const JPH::Body& b, const JPH::ContactManifold&,
                        JPH::ContactSettings&) override {
        add(a.GetID(), b.GetID(), true, a.IsSensor() || b.IsSensor());
    }
    void OnContactRemoved(const JPH::SubShapeIDPair& pair) override {
        add(pair.GetBody1ID(), pair.GetBody2ID(), false, sensors.contains(pair.GetBody1ID().GetIndexAndSequenceNumber()) ||
                                                           sensors.contains(pair.GetBody2ID().GetIndexAndSequenceNumber()));
    }
    std::unordered_map<JPH::uint32, bool> sensors; // Bodies are not readable in OnContactRemoved.
};
// Each object layer holds the object's layer bit (group) and the layers it collides with (mask).
// shortcut: one broad phase layer for all bodies; split static and moving bodies into two (a reserved
// group bit) when scenes grow past a few thousand bodies.
struct Physics::Data {
    Level level;
    JPH::TempAllocatorImpl temp{16 * 1024 * 1024};
    JPH::JobSystemThreadPool jobs{JPH::cMaxPhysicsJobs, JPH::cMaxPhysicsBarriers, 3};
    JPH::BroadPhaseLayerInterfaceMask layers{1};
    JPH::ObjectLayerPairFilterMask pairs;
    JPH::ObjectVsBroadPhaseLayerFilterMask broad{layers};
    JPH::PhysicsSystem system;
    Listener listener;
    std::vector<JPH::BodyID> ids;
    ~Data() {
        auto& api = system.GetBodyInterface();
        for (auto id : ids)
            if (!id.IsInvalid()) {
                api.RemoveBody(id);
                api.DestroyBody(id);
            }
    }
};
Physics::Physics(const Level& level) {
    struct Release {
        ~Release() { releaseImports(); }
    } release;
    level.validate();
    static Registry registry;
    data = std::make_unique<Data>();
    auto& d = *data;
    d.level = level;
    d.layers.ConfigureLayer(JPH::BroadPhaseLayer(0), 0xffff, 0);
    d.system.Init(2048, 0, 8192, 4096, d.layers, d.broad, d.pairs);
    d.system.SetContactListener(&d.listener);
    for (auto& o : level.objects) {
        if (o.body == Body::None) {
            d.ids.emplace_back();
            continue;
        }
        bool moving = o.body == Body::Dynamic;
        bool sweeper = o.role == GameRole::Sweeper;
        auto t = o.transform;
        t.scale = {1, 1, 1};
        auto m = t.matrix();
        auto col = [&](int i) { return JPH::Vec4(m.m[i], m.m[i + 1], m.m[i + 2], 0); };
        auto q = JPH::Mat44(col(0), col(4), col(8), JPH::Vec3::sZero()).GetQuaternion().Normalized();
        JPH::BodyCreationSettings settings(shapeFor(o), j(t.position), q,
                                           moving ? JPH::EMotionType::Dynamic : sweeper ? JPH::EMotionType::Kinematic : JPH::EMotionType::Static,
                                           moving ? 1 : 0);
        settings.mFriction = o.friction;
        settings.mRestitution = o.bounce;
        settings.mObjectLayer = JPH::ObjectLayerPairFilterMask::sGetObjectLayer(uint16_t(1u << o.layer), o.collides);
        settings.mIsSensor = o.trigger;
        if (moving) {
            settings.mOverrideMassProperties = JPH::EOverrideMassProperties::CalculateInertia;
            settings.mMassPropertiesOverride.mMass = o.mass;
            settings.mMotionQuality = JPH::EMotionQuality::LinearCast;
        }
        auto id = d.system.GetBodyInterface().CreateAndAddBody(
            settings, (moving || sweeper) ? JPH::EActivation::Activate : JPH::EActivation::DontActivate);
        if (id.IsInvalid())
            throw std::runtime_error("Cannot create body");
        d.ids.push_back(id);
        d.listener.objects[id.GetIndexAndSequenceNumber()] = d.ids.size() - 1;
        if (o.trigger)
            d.listener.sensors[id.GetIndexAndSequenceNumber()] = true;
    }
}
Physics::~Physics() = default;
void Physics::step(float dt) {
    if (!(dt > 0 && dt <= .05f))
        throw std::invalid_argument("Invalid physics step");
    if (data->system.Update(dt, 1, &data->temp, &data->jobs) != JPH::EPhysicsUpdateError::None)
        throw std::runtime_error("Physics capacity exceeded");
}
Vec3 Physics::position(size_t index) const {
    auto id=data->ids.at(index);
    if(id.IsInvalid())throw std::invalid_argument("Expected a body");
    auto p=data->system.GetBodyInterface().GetPosition(id);
    return {float(p.GetX()),float(p.GetY()),float(p.GetZ())};
}
void Physics::moveSensor(size_t index, Vec3 target, float dt) {
    if(data->level.objects.at(index).role!=GameRole::Sweeper || !(dt>0 && dt<=.05f))
        throw std::invalid_argument("Expected a moving course sensor and a valid time step");
    auto& api=data->system.GetBodyInterface();
    auto id=data->ids.at(index);
    api.MoveKinematic(id,j(target),api.GetRotation(id),dt);
}
Vec3 Physics::velocity(size_t index) const {
    if (data->level.objects.at(index).body != Body::Dynamic)
        throw std::invalid_argument("Expected dynamic body");
    auto v = data->system.GetBodyInterface().GetLinearVelocity(data->ids.at(index));
    return {v.GetX(), v.GetY(), v.GetZ()};
}
void Physics::impulse(size_t index, Vec3 v) {
    if (data->level.objects.at(index).body != Body::Dynamic)
        throw std::invalid_argument("Expected dynamic body");
    data->system.GetBodyInterface().AddImpulse(data->ids.at(index), j(v));
}
std::vector<Matrix> Physics::matrices() const {
    std::vector<Matrix> out;
    for (size_t i = 0; i < data->ids.size(); i++) {
        auto& o = data->level.objects[i];
        Matrix m = o.transform.matrix();
        if (!data->ids[i].IsInvalid()) {
            auto pose = data->system.GetBodyInterface().GetWorldTransform(data->ids[i]);
            float s[] = {o.transform.scale.x, o.transform.scale.y, o.transform.scale.z, 1};
            for (int c = 0; c < 4; c++)
                for (int r = 0; r < 4; r++)
                    m.m[4 * c + r] = pose.GetColumn4(c)[r] * s[c];
        } else if (o.parent >= 0) {
            auto local = m;
            bx::mtxMul(m.m, local.m, out.at(o.parent).m);
        }
        out.push_back(m);
    }
    return out;
}
std::vector<Physics::Contact> Physics::contacts() {
    std::lock_guard hold(data->listener.lock);
    return std::exchange(data->listener.events, {});
}
std::optional<Physics::Hit> Physics::raycast(Vec3 from, Vec3 direction, float length, uint16_t layers) const {
    auto dir = j(direction);
    if (!(length > 0 && length < 1e6f) || dir.IsNaN() || !(dir.Length() > 1e-6f))
        throw std::invalid_argument("Invalid ray");
    dir = dir.Normalized();
    struct Layers : JPH::ObjectLayerFilter {
        uint16_t mask;
        bool ShouldCollide(JPH::ObjectLayer layer) const override {
            return (JPH::ObjectLayerPairFilterMask::sGetGroup(layer) & mask) != 0;
        }
    } layerFilter;
    layerFilter.mask = layers;
    struct Solid : JPH::BodyFilter {
        bool ShouldCollideLocked(const JPH::Body& body) const override { return !body.IsSensor(); }
    } bodyFilter;
    JPH::RRayCast ray{j(from), dir * length};
    JPH::RayCastResult result;
    if (!data->system.GetNarrowPhaseQuery().CastRay(ray, result, {}, layerFilter, bodyFilter))
        return std::nullopt;
    JPH::BodyLockRead lock(data->system.GetBodyLockInterface(), result.mBodyID);
    if (!lock.Succeeded())
        return std::nullopt;
    auto point = ray.GetPointOnRay(result.mFraction);
    auto normal = lock.GetBody().GetWorldSpaceSurfaceNormal(result.mSubShapeID2, point);
    if (normal.Dot(dir) > 0) // A ray that starts inside a body sees the far side.
        normal = -normal;
    return Hit{data->listener.objects.at(result.mBodyID.GetIndexAndSequenceNumber()),
               {point.GetX(), point.GetY(), point.GetZ()},
               {normal.GetX(), normal.GetY(), normal.GetZ()},
               result.mFraction * length};
}
} // namespace engine
