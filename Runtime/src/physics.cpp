#include <engine/brain.hpp>
#include <engine/flat.hpp>
#include <engine/handshape.hpp>
#include <engine/surface.hpp>
#include <engine/voxels.hpp>
#include <engine/math.hpp>
#include <engine/studio.hpp>
#include <Jolt/Jolt.h>
#include <Jolt/RegisterTypes.h>
#include <Jolt/Core/Factory.h>
#include <Jolt/Core/TempAllocator.h>
#include <Jolt/Core/JobSystemThreadPool.h>
#include <Jolt/Physics/PhysicsSystem.h>
#include <Jolt/Physics/Body/BodyCreationSettings.h>
#include <Jolt/Physics/Collision/Shape/BoxShape.h>
#include <Jolt/Physics/Collision/Shape/EmptyShape.h>
#include <Jolt/Physics/Collision/Shape/SphereShape.h>
#include <Jolt/Physics/Collision/Shape/RotatedTranslatedShape.h>
#include <Jolt/Physics/Collision/Shape/ConvexHullShape.h>
#include <Jolt/Physics/Collision/Shape/MeshShape.h>
#include <Jolt/Physics/Collision/Shape/HeightFieldShape.h>
#include <Jolt/Physics/Collision/Shape/CylinderShape.h>
#include <Jolt/Physics/Collision/Shape/MutableCompoundShape.h>
#include <Jolt/Physics/Collision/Shape/StaticCompoundShape.h>
#include <Jolt/Physics/Collision/ObjectLayerPairFilterMask.h>
#include <Jolt/Physics/Collision/BroadPhase/BroadPhaseLayerInterfaceMask.h>
#include <Jolt/Physics/Collision/BroadPhase/ObjectVsBroadPhaseLayerFilterMask.h>
#include <Jolt/Physics/Collision/RayCast.h>
#include <Jolt/Physics/Collision/CastResult.h>
#include <Jolt/Physics/Collision/CollideShape.h>
#include <Jolt/Physics/Collision/CollisionCollectorImpl.h>
#include <Jolt/Physics/Body/BodyLock.h>
#include <Jolt/Physics/Character/CharacterVirtual.h>
#include <Jolt/Physics/Collision/Shape/CapsuleShape.h>
#include <Jolt/Physics/Collision/GroupFilterTable.h>
#include <Jolt/Physics/Constraints/DistanceConstraint.h>
#include <Jolt/Physics/Constraints/PulleyConstraint.h>
#include <Jolt/Physics/Constraints/FixedConstraint.h>
#include <Jolt/Physics/Constraints/HingeConstraint.h>
#include <Jolt/Physics/Constraints/PointConstraint.h>
#include <Jolt/Physics/Constraints/SixDOFConstraint.h>
#include <Jolt/Physics/Constraints/SliderConstraint.h>
#include <Jolt/Physics/Constraints/SwingTwistConstraint.h>
#include <Jolt/Physics/Ragdoll/Ragdoll.h>
#include <Jolt/Physics/SoftBody/SoftBodyContactListener.h>
#include <Jolt/Physics/SoftBody/SoftBodyCreationSettings.h>
#include <Jolt/Physics/SoftBody/SoftBodyMotionProperties.h>
#include <Jolt/Physics/SoftBody/SoftBodySharedSettings.h>
#include <Jolt/Physics/Vehicle/VehicleCollisionTester.h>
#include <Jolt/Physics/Vehicle/VehicleConstraint.h>
#include <Jolt/Physics/Vehicle/WheeledVehicleController.h>
#include <map>
#include <mutex>
#include <numeric>
#include <ranges>
#include <set>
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
void registerTypes() { static Registry registry; }
JPH::Vec3 j(Vec3 v) { return {v.x, v.y, v.z}; }
JPH::Quat turnOf(Vec3 rotation) {
    Transform t;
    t.rotation = rotation;
    auto m = t.matrix();
    auto col = [&](int i) { return JPH::Vec4(m.m[i], m.m[i + 1], m.m[i + 2], 0); };
    return JPH::Mat44(col(0), col(4), col(8), JPH::Vec3::sZero()).GetQuaternion().Normalized();
}
JPH::RefConst<JPH::Shape> made(const JPH::ShapeSettings& settings, const Object& o) {
    auto result = settings.Create();
    if (result.HasError())
        throw std::runtime_error("No collision shape for " + o.name + ": " + result.GetError().c_str());
    return result.Get();
}
} // namespace
std::vector<Trunk> solidTrunks(const Object& o, const Level& level) {
    auto& t = *o.terrain;
    std::vector<std::pair<float, float>> ends(t.kinds.size()); // The lowest and highest point of a plant of size 1.
    std::vector<Matrix> poses;
    for (size_t k = 0; k < t.kinds.size(); k++) {
        if (t.kinds[k].trunk <= 0)
            continue;
        if (poses.empty())
            poses = level.matrices();
        auto root = size_t(t.kinds[k].object);
        auto& [low, high] = ends[k] = {INFINITY, -INFINITY};
        std::vector<bool> inside(level.objects.size());
        for (size_t i = root; i < inside.size(); i++) { // The parts that the renderer draws.
            auto& part = level.objects[i];
            inside[i] = i == root || (part.parent >= 0 && inside[part.parent] && part.visible);
            if (!inside[i] || part.terrain || part.model.empty())
                continue;
            auto& m = poses[i].m;
            for (auto& v : readModel(part.model)) {
                float y = v.pos.x * m[1] + v.pos.y * m[5] + v.pos.z * m[9] + m[13] - poses[root].m[13];
                low = std::min(low, y), high = std::max(high, y);
            }
        }
    }
    std::vector<Trunk> out;
    for (auto& p : t.plants) {
        auto [low, high] = ends[size_t(p.kind)];
        const float radius = t.kinds[size_t(p.kind)].trunk * p.size, half = (high - low) / 2 * p.size;
        if (radius > .01f && half > .01f)
            out.push_back({{p.x, t.height(p.x, p.z), p.z}, (low + high) / 2 * p.size, half, radius});
    }
    return out;
}
namespace {
JPH::RefConst<JPH::Shape> trunksOf(const Object& o, const Level& level) { // Null when it has none.
    JPH::StaticCompoundShapeSettings all;
    const auto upright = turnOf(o.transform.rotation).Conjugated(); // Plants stand up also on a turned terrain.
    for (auto& t : solidTrunks(o, level))
        all.AddShape(j(t.at) * j(o.transform.scale) + upright * JPH::Vec3(0, t.middle, 0), upright,
                     new JPH::CylinderShape(t.half, t.radius, std::min({.05f, t.radius / 2, t.half / 2})));
    if (all.mSubShapes.empty())
        return nullptr;
    if (all.mSubShapes.size() == 1) // A compound needs two.
        return made(JPH::RotatedTranslatedShapeSettings(all.mSubShapes[0].mPosition, all.mSubShapes[0].mRotation, all.mSubShapes[0].mShapePtr), o);
    return made(all, o);
}
JPH::Quat partTurn(const ColliderPart& p) {
    return turnOf(p.rotation * (pi / 180.f));
}
JPH::RefConst<JPH::Shape> primitive(const ColliderPart& p) {
    auto s = p.size;
    if (p.kind == Collider::Box)
        return new JPH::BoxShape(j(s) * .5f, .004f);
    if (p.kind == Collider::Capsule && s.y > 2 * s.x)
        return new JPH::CapsuleShape(s.y * .5f - s.x, s.x);
    return new JPH::SphereShape(s.x);
}
void setDrives(JPH::SixDOFConstraint& c, const std::array<JointAxis, 6>& axes) {
    using Axis = JPH::SixDOFConstraintSettings::EAxis;
    float place[6]{}, speed[6]{};
    for (int k = 0; k < 6; k++) {
        auto& a = axes[k];
        if (a.mode == JointAxis::Mode::Locked)
            continue;
        const bool goes = a.drive == JointAxis::Drive::Position;
        (goes ? place : speed)[k] = a.drive == JointAxis::Drive::None ? 0 : a.target;
        c.SetMotorState(Axis(k), a.drive == JointAxis::Drive::None ? JPH::EMotorState::Off : goes ? JPH::EMotorState::Position : JPH::EMotorState::Velocity);
    }
    c.SetTargetPositionCS({place[0], place[1], place[2]}), c.SetTargetVelocityCS({speed[0], speed[1], speed[2]});
    c.SetTargetOrientationCS(JPH::Quat::sEulerAngles({place[3], place[4], place[5]})), c.SetTargetAngularVelocityCS({speed[3], speed[4], speed[5]});
}
// The corners of each convex part of the object and of what is below it, from the body without its scale.
std::vector<JPH::Array<JPH::Vec3>> solidParts(const Object& o, const Level* level, size_t at) {
    std::vector<JPH::Array<JPH::Vec3>> out;
    auto add = [&](const std::string& model, const Matrix* local) {
        for (auto& part : partsOfModel(model)->parts) {
            auto& points = out.emplace_back();
            for (auto p : part) {
                const auto q = local ? bx::mul(bx::Vec3{p.x, p.y, p.z}, local->m) : bx::Vec3{p.x, p.y, p.z};
                points.push_back(JPH::Vec3(q.x, q.y, q.z) * j(o.transform.scale));
            }
        }
    };
    if (!o.model.empty())
        add(o.model, nullptr);
    std::map<int, Matrix> below;
    for (size_t i = at + 1; level && i < level->objects.size(); i++) {
        auto& part = level->objects[i];
        const auto above = below.find(part.parent);
        if (!part.visible || (part.parent != int(at) && above == below.end()))
            continue;
        auto local = part.transform.matrix();
        if (above != below.end())
            bx::mtxMul(local.m, part.transform.matrix().m, above->second.m);
        below[int(i)] = local;
        if (!part.model.empty() && !part.terrain && !followsPath(part) && part.model.find("#pose") == std::string::npos)
            add(part.model, &local);
    }
    if (out.empty())
        throw std::runtime_error("The group " + o.name + " has no model in it, so it cannot have a body");
    return out;
}
JPH::RefConst<JPH::Shape> chunkShape(const std::array<Voxels::Mesh, Voxels::kinds>& piece) {
    JPH::VertexList points;
    JPH::IndexedTriangleList triangles;
    for (auto& mesh : piece)
        for (size_t i = 0; mesh && i < mesh->size(); i += 3) {
            const auto n = uint32_t(points.size());
            for (size_t k = 0; k < 3; k++)
                points.push_back({(*mesh)[i + k].pos.x, (*mesh)[i + k].pos.y, (*mesh)[i + k].pos.z});
            triangles.push_back(JPH::IndexedTriangle(n, n + 1, n + 2, 0));
        }
    if (triangles.empty())
        return new JPH::EmptyShape;
    JPH::MeshShapeSettings settings(std::move(points), std::move(triangles)); // It joins equal corners.
    settings.mBuildQuality = JPH::MeshShapeSettings::EBuildQuality::FavorBuildSpeed;
    const auto out = settings.Create();
    return out.HasError() ? JPH::RefConst<JPH::Shape>(new JPH::EmptyShape) : out.Get();
}
JPH::RefConst<JPH::Shape> primaryShape(const Object& o, const Level* level = nullptr, size_t at = 0) {
    if (auto* tiles = findComponent(o, "Tiles")) {
        const auto s = j(o.transform.scale);
        JPH::StaticCompoundShapeSettings parts;
        const SolidTiles solid(*tiles);
        for (auto& slope : solid.slopes) {
            JPH::Array<JPH::Vec3> points;
            for (auto& p : slope.corners())
                for (float z : {-.5f, .5f})
                    points.push_back(JPH::Vec3(p.x, p.y, z) * s);
            parts.AddShape(JPH::Vec3::sZero(), JPH::Quat::sIdentity(), made(JPH::ConvexHullShapeSettings(points, .01f), o));
        }
        for (auto& b : solid.boxes)
            parts.AddShape(JPH::Vec3(b.x + b.width * .5f, b.y + b.height * .5f, 0) * s, JPH::Quat::sIdentity(), new JPH::BoxShape(JPH::Vec3(b.width * .5f, b.height * .5f, .5f) * s, .01f));
        if (parts.mSubShapes.empty())
            return new JPH::EmptyShape;
        return parts.mSubShapes.size() == 1 ? made(JPH::RotatedTranslatedShapeSettings(parts.mSubShapes[0].mPosition, JPH::Quat::sIdentity(), parts.mSubShapes[0].mShapePtr), o) : made(parts, o);
    }
    if (auto& p = o.customShape)
        return new JPH::RotatedTranslatedShape(j(p->center), partTurn(*p), primitive(*p));
    auto scale = j(o.transform.scale);
    auto kind = o.collider;
    if (auto& t = o.terrain) {
        t->validate();
        float step = t->size / t->cells;
        auto heights = t->heights.flat();
        for (size_t i = 0; i < t->holes.size(); i++)
            if (t->holes[i])
                heights[i] = JPH::HeightFieldShapeConstants::cNoCollisionValue;
        auto ground = made(JPH::HeightFieldShapeSettings(heights.data(), JPH::Vec3(-t->size / 2, 0, -t->size / 2) * scale,
                                                  JPH::Vec3(step, 1, step) * scale, JPH::uint32(t->cells + 1)), o);
        auto trunks = level ? trunksOf(o, *level) : nullptr;
        if (!trunks)
            return ground;
        JPH::StaticCompoundShapeSettings both; // One in the other: all in one list has too many parts for Jolt's numbers.
        both.AddShape(JPH::Vec3::sZero(), JPH::Quat::sIdentity(), ground);
        both.AddShape(JPH::Vec3::sZero(), JPH::Quat::sIdentity(), trunks);
        return made(both, o);
    }
    auto meshOf = [&](const std::vector<LitVertex>& vertices, JPH::Vec3 scale) {
        JPH::TriangleList triangles;
        for (size_t i = 0; i + 2 < vertices.size(); i += 3) {
            JPH::Vec3 p[3], out = JPH::Vec3::sZero();
            for (int k = 0; k < 3; k++)
                p[k] = j(vertices[i + k].pos) * scale, out += j(vertices[i + k].normal) / scale;
            if ((p[1] - p[0]).Cross(p[2] - p[0]).Dot(out) < 0) // Jolt collides with the counterclockwise side only.
                std::swap(p[1], p[2]);
            triangles.push_back(JPH::Triangle(p[0], p[1], p[2]));
        }
        return made(JPH::MeshShapeSettings(triangles), o);
    };
    if (level && findComponent(o, "Voxels") && !wholeOf(*level, o)) { // One part for each chunk, see reshape.
        const auto ground = Voxels::of(o);
        std::vector<JPH::RefConst<JPH::Shape>> parts(ground->pieces.size());
        eachAtOnce(parts.size(), [&](size_t i) { parts[i] = chunkShape(ground->pieces[i]); });
        JPH::MutableCompoundShapeSettings all;
        for (auto& p : parts)
            all.AddShape(JPH::Vec3::sZero(), JPH::Quat::sIdentity(), p);
        return made(all, o);
    }
    if (level && findComponent(o, "HandShape") && o.body == Body::Dynamic) { // Only a shape without dents can fall.
        JPH::Array<JPH::Vec3> points;
        for (auto& p : HandShape::of(o)->points)
            points.push_back(j(p) * scale);
        return made(JPH::ConvexHullShapeSettings(points, .01f), o);
    }
    if (level && followsPath(o)) { // From the world to the body, which has no scale.
        const auto poses = level->matrices();
        auto mesh = pathMesh(*level, poses, at);
        if (partsOf(o)) // Its roof, glass and floors have no body of their own.
            for (size_t i = at + 1; i < level->objects.size(); i++)
                if (auto& part = level->objects[i]; part.parent == int(at) && part.visible && wholeOf(*level, part)) {
                    const auto more = pathMesh(*level, poses, i);
                    mesh.insert(mesh.end(), more.begin(), more.end());
                }
        if (mesh.empty())
            return new JPH::EmptyShape;
        const auto back = turnOf(o.transform.rotation).Conjugated();
        auto to = [](Vec3& v, JPH::Vec3 p) { v = {p.GetX(), p.GetY(), p.GetZ()}; };
        for (auto& v : mesh)
            to(v.pos, back * (j(v.pos) - j(o.transform.position))), to(v.normal, back * j(v.normal));
        return meshOf(mesh, JPH::Vec3::sReplicate(1));
    }
    if (kind == Collider::Auto) {
        if (o.model == "@sphere")
            return new JPH::SphereShape(scale.GetX() * .5f);
        if (o.model == "@box")
            return new JPH::BoxShape(scale * .5f, std::min(.01f, scale.ReduceMin() * .25f));
        if (o.model == "@cylinder" && scale.GetX() == scale.GetZ()) // Round, so it rolls: the drawn one has flat sides.
            return new JPH::CylinderShape(scale.GetY() * .5f, scale.GetX() * .5f, std::min(.01f, scale.ReduceMin() * .25f));
        const bool flat = o.model == "@circle" || o.model == "@square" || o.model == "@sheet";
        kind = o.model == "@bean" ? Collider::Capsule : findShape(o.model) && !flat ? Collider::Hull : Collider::Box;
    }
    if (kind == Collider::Parts) {
        JPH::StaticCompoundShapeSettings all;
        for (auto& points : solidParts(o, level, at))
            all.AddShape(JPH::Vec3::sZero(), JPH::Quat::sIdentity(), made(JPH::ConvexHullShapeSettings(points, .01f), o));
        return all.mSubShapes.size() == 1 ? JPH::RefConst<JPH::Shape>(all.mSubShapes[0].mShapePtr) : made(all, o);
    }
    if (kind == Collider::Hull || kind == Collider::Mesh)
        if (const auto outlines = pictureOutlines(o); !outlines.empty()) { // A Sprite: as its picture, and as deep as the object.
            JPH::Array<JPH::Vec3> points;
            std::vector<LitVertex> walls;
            for (auto& line : outlines)
                for (size_t k = 0; k < line.size(); k++) {
                    const Vec3 a = line[k], b = line[(k + 1) % line.size()], out = unit(Vec3{b.y - a.y, a.x - b.x, 0});
                    const Vec3 corners[]{{a.x, a.y, -.5f}, {b.x, b.y, -.5f}, {b.x, b.y, .5f}, {a.x, a.y, .5f}};
                    points.push_back(j(corners[0]) * scale), points.push_back(j(corners[3]) * scale);
                    for (int n : {0, 1, 2, 0, 2, 3})
                        walls.push_back({.pos = {corners[n].x, corners[n].y, corners[n].z}, .normal = {out.x, out.y, out.z}});
                }
            return kind == Collider::Mesh ? meshOf(walls, scale) : made(JPH::ConvexHullShapeSettings(points, .01f), o);
        }
    auto vertices = readModel(o.model);
    if (kind == Collider::Hull) {
        JPH::Array<JPH::Vec3> points;
        for (auto& v : vertices)
            points.push_back(j(v.pos) * scale);
        return made(JPH::ConvexHullShapeSettings(points, .01f), o);
    }
    if (kind == Collider::Mesh)
        return meshOf(vertices, scale);
    auto lo = j(vertices.front().pos), hi = lo;
    for (auto& v : vertices) {
        lo = JPH::Vec3::sMin(lo, j(v.pos));
        hi = JPH::Vec3::sMax(hi, j(v.pos));
    }
    auto half = JPH::Vec3::sMax((hi - lo) * scale * .5f, JPH::Vec3::sReplicate(.025f));
    auto centre = (hi + lo) * scale * .5f;
    auto turn = JPH::Quat::sIdentity();
    JPH::RefConst<JPH::Shape> shape;
    if (kind == Collider::Box)
        shape = new JPH::BoxShape(half, .01f);
    else if (kind == Collider::Sphere)
        shape = new JPH::SphereShape(half.ReduceMax());
    else {
        int axis = half.GetHighestComponentIndex();
        float radius = std::max(half[(axis + 1) % 3], half[(axis + 2) % 3]), straight = half[axis] - radius;
        if (straight > 1e-3f)
            shape = new JPH::CapsuleShape(straight, radius);
        else
            shape = new JPH::SphereShape(half[axis]);
        if (axis != 1) // Jolt's capsules stand along Y.
            turn = JPH::Quat::sFromTo(JPH::Vec3::sAxisY(), axis == 0 ? JPH::Vec3::sAxisX() : JPH::Vec3::sAxisZ());
    }
    return new JPH::RotatedTranslatedShape(centre, turn, shape);
}
JPH::RefConst<JPH::Shape> shapeFor(const Object& o, const Level* level, size_t at) {
    auto first = primaryShape(o, level, at);
    if (std::none_of(o.colliders.begin(), o.colliders.end(), [](auto& p) { return !p.trigger; }))
        return first;
    JPH::StaticCompoundShapeSettings parts;
    parts.AddShape(JPH::Vec3::sZero(), JPH::Quat::sIdentity(), first);
    for (auto& p : o.colliders)
        if (!p.trigger)
            parts.AddShape(j(p.center), partTurn(p), primitive(p));
    return made(parts, o);
}
// Equal objects have one shape: 1,000 rocks need the memory and the time of one.
struct SharedShapes {
    std::map<std::tuple<std::string, Collider, float, float, float>, JPH::RefConst<JPH::Shape>> known;
    JPH::RefConst<JPH::Shape> of(const Object& o, const Level& level, size_t at) {
        const auto below = [&] { return std::any_of(level.objects.begin() + ptrdiff_t(at) + 1, level.objects.end(), [&](auto& c) { return c.parent == int(at); }); };
        if (o.model.empty() || (o.collider == Collider::Parts && below()) || o.terrain || o.customShape || !o.colliders.empty() || findComponent(o, "Tiles") || followsPath(o))
            return shapeFor(o, &level, at);
        const auto s = o.transform.scale;
        auto name = o.model;
        if (auto* c = findComponent(o, "Sprite"); c && (o.collider == Collider::Hull || o.collider == Collider::Mesh)) { // By its picture.
            name += "|" + o.material.texture;
            for (auto* field : {"columns", "rows", "frame", "flip_x", "flip_y", "repeat_x", "repeat_y"})
                name += "|" + std::to_string(int(valueOf(*c, field, -1)));
        }
        auto& shape = known[{name, o.collider, s.x, s.y, s.z}];
        if (!shape)
            shape = shapeFor(o, &level, at);
        return shape;
    }
};
} // namespace
std::vector<Vec3> colliderEdges(const Object& object) {
    Level one;
    one.objects = {object};
    return colliderEdges(one, 0);
}
std::vector<Vec3> colliderEdges(const Level& level, size_t at) {
    auto& object = level.objects.at(at);
    struct Release {
        ~Release() { releaseImports(); }
    } release;
    if (auto* tiles = findComponent(object, "Tiles")) { // The front of each box.
        std::vector<Vec3> out;
        const auto s = object.transform.scale;
        const SolidTiles solid(*tiles);
        for (auto& slope : solid.slopes)
            for (auto points = slope.corners(); size_t k : std::views::iota(size_t(0), points.size()))
                for (auto& p : {points[k], points[(k + 1) % points.size()]})
                    out.push_back({p.x * s.x, p.y * s.y, 0});
        for (auto& b : solid.boxes) {
            const Vec3 p[]{{b.x * s.x, b.y * s.y, 0}, {(b.x + b.width) * s.x, b.y * s.y, 0}, {(b.x + b.width) * s.x, (b.y + b.height) * s.y, 0}, {b.x * s.x, (b.y + b.height) * s.y, 0}};
            for (int k = 0; k < 4; k++)
                out.push_back(p[k]), out.push_back(p[(k + 1) % 4]);
        }
        return out;
    }
    if (followsPath(object)) // Its mesh shows.
        return {};
    registerTypes();
    auto shape = primaryShape(object, &level, at);
    // Jolt lists triangles for the inner shape only.
    auto offset = JPH::Vec3::sZero();
    auto turn = JPH::Quat::sIdentity();
    if (shape->GetSubType() == JPH::EShapeSubType::RotatedTranslated) {
        auto outer = shape;
        auto& moved = static_cast<const JPH::RotatedTranslatedShape&>(*outer);
        offset = moved.GetPosition(), turn = moved.GetRotation();
        shape = moved.GetInnerShape();
    }
    // An edge matters where the surface bends or ends. Edges inside a flat face are left out.
    struct Edge {
        Vec3 a, b;
        JPH::Vec3 normal;
        int uses = 0;
        bool sharp = false;
    };
    using Key = std::array<int, 3>;
    std::map<std::pair<Key, Key>, Edge> edges;
    auto key = [](const JPH::Float3& p) { return Key{int(std::lround(p.x * 2000)), int(std::lround(p.y * 2000)), int(std::lround(p.z * 2000))}; };
    JPH::Shape::GetTrianglesContext context;
    constexpr int batch = 256;
    std::vector<JPH::Float3> points(batch * 3);
    std::vector<Vec3> out;
    auto add = [&](const JPH::Shape& shape, JPH::Vec3 middle, JPH::Quat turn) {
    edges.clear();
    shape.GetTrianglesStart(context, JPH::AABox::sBiggest(), middle, turn, JPH::Vec3::sReplicate(1));
    while (int n = shape.GetTrianglesNext(context, batch, points.data()))
        for (int t = 0; t < n; t++) {
            auto* p = &points[t * 3];
            auto normal = (JPH::Vec3(p[1]) - JPH::Vec3(p[0])).Cross(JPH::Vec3(p[2]) - JPH::Vec3(p[0])).NormalizedOr(JPH::Vec3::sZero());
            for (int k = 0; k < 3; k++) {
                auto &a = p[k], &b = p[(k + 1) % 3];
                auto ka = key(a), kb = key(b);
                if (ka == kb)
                    continue;
                auto& e = edges[std::minmax(ka, kb)];
                if (e.uses++)
                    e.sharp |= std::abs(e.normal.Dot(normal)) < .999f;
                else
                    e.a = {a.x, a.y, a.z}, e.b = {b.x, b.y, b.z}, e.normal = normal;
            }
        }
    for (auto& [k, e] : edges)
        if (e.sharp || e.uses == 1)
            out.insert(out.end(), {e.a, e.b});
    };
    if (shape->GetSubType() == JPH::EShapeSubType::StaticCompound)
        for (auto& part : static_cast<const JPH::StaticCompoundShape&>(*shape).GetSubShapes())
            add(*part.mShape, offset + turn * (shape->GetCenterOfMass() + part.GetPositionCOM()), turn * part.GetRotation());
    else
        add(*shape, offset + turn * shape->GetCenterOfMass(), turn);
    return out;
}
// Records contact begin and end events. Jolt calls it from its worker threads during step().
struct Listener : JPH::ContactListener, JPH::SoftBodyContactListener {
    std::mutex lock;
    std::unordered_map<JPH::uint32, size_t> objects; // Body ID to object index. Does not change during a step.
    std::vector<Physics::Contact> events;
    std::map<JPH::BodyID, std::vector<size_t>> through; // SoftBody::Shape::through.
    JPH::SoftBodyValidateResult OnSoftBodyContactValidate(const JPH::Body& soft, const JPH::Body& other, JPH::SoftBodyContactSettings&) override {
        const auto mine = through.find(soft.GetID());
        const auto object = objects.find(other.GetID().GetIndexAndSequenceNumber());
        return mine != through.end() && object != objects.end() && std::ranges::count(mine->second, object->second) ? JPH::SoftBodyValidateResult::RejectContact : JPH::SoftBodyValidateResult::AcceptContact;
    }
    void add(JPH::BodyID a, JPH::BodyID b, bool begin, bool trigger, float speed = 0) {
        auto first = objects.find(a.GetIndexAndSequenceNumber()), second = objects.find(b.GetIndexAndSequenceNumber());
        if (first == objects.end() || second == objects.end()) // Physics::remove took one out, and has told about it.
            return;
        auto i = first->second, k = second->second;
        if (i == k) // Two bones of one character.
            return;
        std::lock_guard hold(lock);
        events.push_back({std::min(i, k), std::max(i, k), begin, trigger, speed});
    }
    void OnContactAdded(const JPH::Body& a, const JPH::Body& b, const JPH::ContactManifold& where,
                        JPH::ContactSettings& how) override {
        if (!thin.empty())
            pass(a, b, where, how);
        auto point = where.GetWorldSpaceContactPointOn1(0); // The velocities are from before the bodies push each other.
        float speed = (a.GetPointVelocity(point) - b.GetPointVelocity(point)).Dot(where.mWorldSpaceNormal); // The normal goes from a to b.
        add(a.GetID(), b.GetID(), true, a.IsSensor() || b.IsSensor(), std::max(speed, 0.f));
    }
    void OnContactRemoved(const JPH::SubShapeIDPair& pair) override {
        add(pair.GetBody1ID(), pair.GetBody2ID(), false, sensors.contains(pair.GetBody1ID().GetIndexAndSequenceNumber()) ||
                                                           sensors.contains(pair.GetBody2ID().GetIndexAndSequenceNumber()));
    }
    // OneWay: what comes up from below goes through, and what comes down stays on it. For the player, see Character.
    std::unordered_map<JPH::uint32, bool> thin;
    void pass(const JPH::Body& a, const JPH::Body& b, const JPH::ContactManifold& where, JPH::ContactSettings& how) const {
        const bool first = thin.contains(a.GetID().GetIndexAndSequenceNumber());
        if (first == thin.contains(b.GetID().GetIndexAndSequenceNumber()))
            return;
        const auto point = where.GetWorldSpaceContactPointOn1(0);
        const float side = first ? 1.f : -1.f; // The normal goes from a to b.
        const float up = where.mWorldSpaceNormal.GetY() * side, rise = (b.GetPointVelocity(point) - a.GetPointVelocity(point)).GetY() * side;
        if (up < .5f || rise > .5f || where.mPenetrationDepth > .05f + std::max(-rise, 0.f) / 60)
            how.mIsSensor = true;
    }
    void OnContactPersisted(const JPH::Body& a, const JPH::Body& b, const JPH::ContactManifold& where, JPH::ContactSettings& how) override {
        if (!thin.empty())
            pass(a, b, where, how);
    }
    std::unordered_map<JPH::uint32, bool> sensors; // Bodies are not readable in OnContactRemoved.
};
// Each object layer holds the object's layer bit (group) and the layers it collides with (mask).
// shortcut: one broad phase layer for all bodies; split static and moving bodies into two (a reserved
// group bit) when scenes grow past a few thousand bodies.
struct Physics::Data {
    Level level;
    JPH::TempAllocatorImplWithMallocFallback temp{16 * 1024 * 1024};
    JPH::JobSystemThreadPool jobs{JPH::cMaxPhysicsJobs, JPH::cMaxPhysicsBarriers, std::clamp(int(std::thread::hardware_concurrency()) - 1, 1, 7)}; // More than 7 was not measured.
    JPH::BroadPhaseLayerInterfaceMask layers{1};
    JPH::ObjectLayerPairFilterMask pairs;
    JPH::ObjectVsBroadPhaseLayerFilterMask broad{layers};
    JPH::PhysicsSystem system;
    Listener listener;
    std::vector<JPH::BodyID> ids;
    struct Link {
        size_t object, joint;
        JPH::Ref<JPH::TwoBodyConstraint> constraint;
        std::vector<Vec3> bends;
    };
    std::vector<Link> links;
    std::set<size_t> driven; // Fixed objects without components that a .brain file moves.
    std::map<size_t, JPH::Ref<JPH::VehicleConstraint>> vehicles; // By the object of the body.
    void unwheel(size_t object) {
        if (auto it = vehicles.find(object); it != vehicles.end())
            system.RemoveStepListener(it->second), system.RemoveConstraint(it->second), vehicles.erase(it);
    }
    float last = 1 / 120.f; // Seconds of the last step.
    JPH::uint groups = 0; // Of joined bodies.
    // Jolt reports each part of a shape, and the end of a contact when both bodies fall asleep. Callers want to know
    // when two bodies touch, so this keeps a pair at rest until one of them is awake without contact.
    struct Touch {
        int points = 0, alone = 0; // alone: steps awake without contact.
        bool told = false, trigger = false;
        float speed = 0;
    };
    std::map<std::pair<size_t, size_t>, Touch> touches;
    std::vector<Contact> events;
    // Query sensors at the final body pose. They never affect inertia, solid contacts or raycasts.
    struct Sensor {
        size_t owner, slot;
        JPH::RefConst<JPH::Shape> shape, whole; // Now, and before resize().
        std::set<size_t> inside;
        JPH::Vec3 grown = JPH::Vec3::sReplicate(1);
        JPH::RMat44 pose(Data& d) const {
            auto& p = d.level.objects[owner].colliders[slot - 1];
            return d.system.GetBodyInterface().GetWorldTransform(d.ids[owner]) *
                   JPH::RMat44::sRotationTranslation(partTurn(p), j(p.center) * grown); // Its middle moves out too.
        }
        Contact event(size_t other, bool begin) const {
            return {std::min(owner, other), std::max(owner, other), begin, true, 0, owner, slot};
        }
    };
    std::vector<Sensor> sensors;
    std::map<size_t, std::pair<JPH::RefConst<JPH::Shape>, Vec3>> grown; // What resize() began with: the shape, and its scale.
    void overlaps() {
        auto& api = system.GetBodyInterface();
        for (auto& s : sensors) {
            std::set<size_t> now;
            auto id = ids[s.owner];
            if (api.IsAdded(id)) {
                auto layer = api.GetObjectLayer(id);
                JPH::AllHitCollisionCollector<JPH::CollideShapeCollector> hits;
                system.GetNarrowPhaseQuery().CollideShape(s.shape, JPH::Vec3::sReplicate(1), s.pose(*this), {},
                    JPH::RVec3::sZero(), hits, system.GetDefaultBroadPhaseLayerFilter(layer), system.GetDefaultLayerFilter(layer),
                    JPH::IgnoreSingleBodyFilter(id));
                for (auto& hit : hits.mHits) {
                    auto it = listener.objects.find(hit.mBodyID2.GetIndexAndSequenceNumber());
                    if (it == listener.objects.end()) // A cloth or a rope.
                        continue;
                    auto other = it->second;
                    if (level.objects[s.owner].body == Body::Dynamic || level.objects[other].body == Body::Dynamic)
                        now.insert(other);
                }
            }
            for (auto i : now)
                if (!s.inside.contains(i))
                    events.push_back(s.event(i, true));
            for (auto i : s.inside)
                if (!now.contains(i))
                    events.push_back(s.event(i, false));
            s.inside.swap(now);
        }
    }
    bool awake(size_t i) {
        auto& api = system.GetBodyInterface();
        return !api.IsAdded(ids[i]) || api.IsActive(ids[i]);
    }
    void collect() {
        for (auto& e : std::exchange(listener.events, {})) {
            auto& t = touches[{e.a, e.b}];
            t.points += e.begin ? 1 : -1;
            t.trigger = e.trigger;
            t.speed = std::max(t.speed, e.speed);
        }
        for (auto it = touches.begin(); it != touches.end();) {
            auto& [pair, t] = *it;
            auto tell = [&](bool begin) { events.push_back({pair.first, pair.second, begin, t.trigger, begin ? t.speed : 0}); };
            if (t.points > 0) {
                t.alone = 0;
                if (!std::exchange(t.told, true))
                    tell(true);
            } else if (!t.told || ((awake(pair.first) || awake(pair.second)) && ++t.alone > 1)) { // Contacts return one step after waking.
                if (t.told)
                    tell(false);
                it = touches.erase(it);
                continue;
            }
            ++it;
        }
    }
    void stir(const Link& l) { // Both ends of a joint that changed.
        auto& api = system.GetBodyInterface();
        for (auto* b : {l.constraint->GetBody1(), l.constraint->GetBody2()})
            if (b->IsDynamic() && api.IsAdded(b->GetID()))
                api.ActivateBody(b->GetID());
    }
    // What sleeps against a body that jumps or leaves must notice.
    void wake(size_t index) {
        auto& api = system.GetBodyInterface();
        for (auto& [pair, t] : touches)
            if (auto other = pair.first == index ? pair.second : pair.first; pair.first == index || pair.second == index)
                if (level.objects[other].body == Body::Dynamic && api.IsAdded(ids[other]))
                    api.ActivateBody(ids[other]);
    }
    ~Data() {
        for (auto& l : links)
            system.RemoveConstraint(l.constraint);
        while (!vehicles.empty())
            unwheel(vehicles.begin()->first);
        auto& api = system.GetBodyInterface();
        for (auto id : ids)
            if (!id.IsInvalid()) {
                if (api.IsAdded(id)) // enable(id, false) already took it out.
                    api.RemoveBody(id);
                api.DestroyBody(id);
            }
    }
};
Physics::Shapes Physics::shapes(const Level& level) {
    registerTypes();
    Shapes out;
    SharedShapes shared;
    for (size_t i = 0; i < level.objects.size(); i++)
        out.list.push_back(level.objects[i].body == Body::None ? nullptr : std::make_shared<JPH::RefConst<JPH::Shape>>(shared.of(level.objects[i], level, i)));
    return out;
}
Physics::Shapes Physics::shapes(const std::vector<size_t>& at) const {
    Shapes out;
    for (auto i : at)
        out.list.push_back(data->ids.at(i).IsInvalid() ? nullptr : std::make_shared<JPH::RefConst<JPH::Shape>>(data->system.GetBodyInterface().GetShape(data->ids[i])));
    return out;
}
Physics::Physics(const Level& level) {
    struct Release {
        ~Release() { releaseImports(); }
    } release;
    level.validate();
    registerTypes();
    data = std::make_unique<Data>();
    auto& d = *data;
    d.layers.ConfigureLayer(JPH::BroadPhaseLayer(0), 0xffff, 0);
    // Bodies, mutexes, pairs, contacts: a box between others has 13 pairs.
    // shortcut: enough for 8,192 bodies that move and touch. Each further one costs 5 kB in every level, so raise it when a game needs that.
    d.system.Init(maxObjects + 1024, 0, 16 * 8192, 8 * 8192,
                  d.layers, d.broad, d.pairs);
    d.system.SetContactListener(&d.listener), d.system.SetSoftBodyContactListener(&d.listener);
    std::vector<size_t> all(level.objects.size());
    std::iota(all.begin(), all.end(), size_t(0));
    d.level = level;
    add(all, d.level);
}
void Physics::add(const std::vector<size_t>& at, const Level& level, const Shapes* shapes) {
    auto& d = *data;
    d.level.objects.resize(level.objects.size());
    d.ids.resize(level.objects.size());
    // Bodies that a joint connects pass through each other.
    JPH::Ref<JPH::GroupFilterTable> joined;
    auto place = [&](int object) { return JPH::uint(std::lower_bound(at.begin(), at.end(), size_t(object)) - at.begin()); };
    for (auto i : at)
        for (auto& link : level.objects[i].joints)
            if (link.to >= 0) {
                if (!joined)
                    joined = new JPH::GroupFilterTable(JPH::uint(at.size())), d.groups++;
                joined->DisableCollision(place(int(i)), place(link.to));
            }
    const auto moved = movedNames(level);
    SharedShapes shared;
    for (size_t n = 0; n < at.size(); n++) {
        auto& o = d.level.objects[at[n]];
        if (&d.level != &level)
            o = level.objects[at[n]];
        if (moved.contains(o.name) && o.components.empty())
            d.driven.insert(at[n]);
        if (o.body == Body::None)
            continue;
        bool moving = o.body == Body::Dynamic;
        bool sweeper = o.role == GameRole::Sweeper;
        JPH::BodyCreationSettings settings(shapes ? *std::static_pointer_cast<const JPH::RefConst<JPH::Shape>>(shapes->list.at(n)) : shared.of(o, level, at[n]), j(o.transform.position), turnOf(o.transform.rotation),
                                           moving ? JPH::EMotionType::Dynamic : sweeper ? JPH::EMotionType::Kinematic : JPH::EMotionType::Static,
                                           moving ? 1 : 0);
        settings.mFriction = o.friction;
        settings.mRestitution = o.bounce;
        settings.mObjectLayer = JPH::ObjectLayerPairFilterMask::sGetObjectLayer(uint16_t(1u << o.layer), o.collides);
        settings.mIsSensor = o.trigger;
        settings.mAllowDynamicOrKinematic = !moving && canMove(at[n]) && !o.terrain; // For drive().
        if (settings.mAllowDynamicOrKinematic && (o.collider == Collider::Mesh || followsPath(o))) { // Jolt cannot weigh it. drive() does not use the mass.
            settings.mOverrideMassProperties = JPH::EOverrideMassProperties::MassAndInertiaProvided;
            settings.mMassPropertiesOverride.SetMassAndInertiaOfSolidBox(JPH::Vec3::sReplicate(1), 1000);
        }
        if (joined)
            settings.mCollisionGroup = JPH::CollisionGroup(joined, d.groups, JPH::uint(n));
        if (moving) {
            settings.mOverrideMassProperties = JPH::EOverrideMassProperties::CalculateInertia;
            settings.mMassPropertiesOverride.mMass = o.mass;
            settings.mMotionQuality = JPH::EMotionQuality::LinearCast;
            if (d.level.plane != Plane::None) {
                settings.mAllowedDOFs = JPH::EAllowedDOFs::TranslationX | JPH::EAllowedDOFs::TranslationY | JPH::EAllowedDOFs::RotationZ;
                settings.mEnhancedInternalEdgeRemoval = true; // Things slide over the seams of tiles.
            }
            if (d.level.plane == Plane::Above) // The ground below slows them down.
                settings.mGravityFactor = 0, settings.mLinearDamping = settings.mAngularDamping = 4;
        }
        auto id = d.system.GetBodyInterface().CreateAndAddBody(
            settings, (moving || sweeper) ? JPH::EActivation::Activate : JPH::EActivation::DontActivate);
        if (id.IsInvalid())
            throw std::runtime_error("Cannot create body");
        d.ids[at[n]] = id;
        for (size_t k = 0; k < o.colliders.size(); ++k)
            if (o.colliders[k].trigger)
                d.sensors.push_back({at[n], k + 1, primitive(o.colliders[k]), nullptr, {}}), d.sensors.back().whole = d.sensors.back().shape;
        d.listener.objects[id.GetIndexAndSequenceNumber()] = at[n];
        if (o.trigger)
            d.listener.sensors[id.GetIndexAndSequenceNumber()] = true;
        if (findComponent(o, "OneWay"))
            d.listener.thin[id.GetIndexAndSequenceNumber()] = true;
    }
    auto body = [&](int i) -> JPH::Body& { // Nothing else uses the system yet.
        return i < 0 ? JPH::Body::sFixedToWorld : *d.system.GetBodyLockInterfaceNoLock().TryGetBody(d.ids[i]);
    };
    for (auto i : at)
        for (size_t k = 0; k < level.objects[i].joints.size(); k++) {
            auto& link = level.objects[i].joints[k];
            auto &self = body(int(i)), &other = body(link.to);
            auto at = self.GetPosition() + self.GetRotation() * (j(link.anchor) * j(level.objects[i].transform.scale));
            auto axis = (self.GetRotation() * j(link.axis)).Normalized(), side = axis.GetNormalizedPerpendicular();
            JPH::TwoBodyConstraint* made = nullptr;
            // The other body comes first: Jolt solves a slider's turning from body 1, which should be the heavier one.
            auto create = [&](const auto& settings) { made = settings.Create(other, self); };
            if (link.type == BodyJoint::Type::Weld) {
                JPH::FixedConstraintSettings s;
                s.mPoint1 = s.mPoint2 = at;
                create(s);
            } else if (link.type == BodyJoint::Type::Ball) {
                JPH::PointConstraintSettings s;
                s.mPoint1 = s.mPoint2 = at;
                create(s);
            } else if (link.type == BodyJoint::Type::Hinge) {
                JPH::HingeConstraintSettings s;
                s.mPoint1 = s.mPoint2 = at;
                s.mHingeAxis1 = s.mHingeAxis2 = axis;
                s.mNormalAxis1 = s.mNormalAxis2 = side;
                if (link.limited)
                    s.mLimitsMin = std::max(link.low, -JPH::JPH_PI), s.mLimitsMax = std::min(link.high, JPH::JPH_PI);
                create(s);
            } else if (link.type == BodyJoint::Type::Slider) {
                JPH::SliderConstraintSettings s;
                s.mPoint1 = s.mPoint2 = at;
                s.mSliderAxis1 = s.mSliderAxis2 = axis;
                s.mNormalAxis1 = s.mNormalAxis2 = side;
                if (link.limited)
                    s.mLimitsMin = link.low, s.mLimitsMax = link.high;
                create(s);
            } else if (link.type == BodyJoint::Type::Configurable) {
                using Axis = JPH::SixDOFConstraintSettings::EAxis;
                JPH::SixDOFConstraintSettings s;
                s.mPosition1 = s.mPosition2 = at;
                s.mAxisX1 = s.mAxisX2 = self.GetRotation().RotateAxisX();
                s.mAxisY1 = s.mAxisY2 = self.GetRotation().RotateAxisY();
                s.mSwingType = JPH::ESwingType::Pyramid; // For limits that differ on the two sides.
                for (int k = 0; k < 6; k++) {
                    auto& a = link.axes[k];
                    if (a.mode == JointAxis::Mode::Locked)
                        s.MakeFixedAxis(Axis(k));
                    else if (a.mode == JointAxis::Mode::Limited)
                        s.SetLimitedAxis(Axis(k), k < 3 ? a.low : std::max(a.low, -JPH::JPH_PI), k < 3 ? a.high : std::min(a.high, JPH::JPH_PI));
                    s.mMotorSettings[k] = {a.bounces, a.damping, a.force, a.force};
                }
                create(s);
                auto& c = static_cast<JPH::SixDOFConstraint&>(*made);
                setDrives(c, link.axes);
            } else {
                JPH::DistanceConstraintSettings s;
                s.mPoint1 = at + j(link.rope);
                s.mPoint2 = at;
                s.mMinDistance = 0;
                s.mMaxDistance = j(link.rope).Length();
                create(s);
            }
            d.links.push_back({i, k, made, {}});
            d.system.AddConstraint(made);
        }
}
Physics::~Physics() = default;
void Physics::reshape(size_t index, const Voxels& ground, const std::vector<size_t>& chunks) {
    auto& d = *data;
    const auto id = index < d.ids.size() ? d.ids[index] : JPH::BodyID();
    if (id.IsInvalid() || chunks.empty())
        return;
    auto& api = d.system.GetBodyInterface();
    auto shape = api.GetShape(id);
    if (shape->GetSubType() != JPH::EShapeSubType::MutableCompound)
        return;
    std::vector<JPH::RefConst<JPH::Shape>> parts(chunks.size());
    eachAtOnce(parts.size(), [&](size_t i) { parts[i] = chunkShape(ground.pieces[chunks[i]]); });
    if (shape->GetRefCount() > 2) { // Another copy of the object has it too.
        shape = static_cast<const JPH::MutableCompoundShape&>(*shape).Clone();
        api.SetShape(id, shape, false, JPH::EActivation::DontActivate);
    }
    auto& all = const_cast<JPH::MutableCompoundShape&>(static_cast<const JPH::MutableCompoundShape&>(*shape));
    const auto middle = all.GetCenterOfMass();
    JPH::AABox around;
    const auto pose = api.GetWorldTransform(id);
    for (size_t i = 0; i < chunks.size(); i++) {
        auto& old = *all.GetSubShape(uint32_t(chunks[i])).mShape;
        for (auto* s : {&old, parts[i].GetPtr()})
            if (s->GetSubType() != JPH::EShapeSubType::Empty)
                around.Encapsulate(s->GetWorldSpaceBounds(pose.PreTranslated(s->GetCenterOfMass()), JPH::Vec3::sReplicate(1)));
        all.ModifyShape(uint32_t(chunks[i]), JPH::Vec3::sZero(), JPH::Quat::sIdentity(), parts[i]);
    }
    api.NotifyShapeChanged(id, middle, false, JPH::EActivation::DontActivate);
    if (around.IsValid()) {
        around.ExpandBy(JPH::Vec3::sReplicate(.1f));
        api.ActivateBodiesInAABox(around, {}, {});
    }
}
void Physics::resize(size_t index, Vec3 scale) {
    auto& d = *data;
    const auto id = d.ids.at(index);
    if (id.IsInvalid())
        return;
    auto& api = d.system.GetBodyInterface();
    auto& [shape, from] = d.grown.try_emplace(index, api.GetShape(id), d.level.objects[index].transform.scale).first->second;
    const auto by = j(scale) / j(from);
    for (auto& s : d.sensors)
        if (s.owner == index) {
            const auto turn = partTurn(d.level.objects[index].colliders[s.slot - 1]); // Its sides, along those of the object.
            const JPH::Vec3 sides((turn.RotateAxisX() * by).Length(), (turn.RotateAxisY() * by).Length(), (turn.RotateAxisZ() * by).Length());
            if (const auto now = s.whole->ScaleShape(sides); !now.HasError())
                s.shape = now.Get(), s.grown = by;
        }
    const auto now = shape->ScaleShape(by); // The nearest that this kind of shape can have: a ball stays round.
    if (now.HasError())
        return;
    api.SetShape(id, now.Get(), false, JPH::EActivation::DontActivate);
    d.wake(index);
}
Level& Physics::liveLevel() { return data->level; }
void Physics::remove(const std::vector<size_t>& at) {
    detachBodies(at);
    for (auto i : at)
        data->level.objects[i] = {.name = "(empty)", .model = ""};
}
void Physics::detachBodies(const std::vector<size_t>& at) {
    auto& d = *data;
    auto& api = d.system.GetBodyInterface();
    const std::set<size_t> gone(at.begin(), at.end());
    std::erase_if(d.sensors, [&](auto& s) {
        bool removed = gone.contains(s.owner);
        std::erase_if(s.inside, [&](size_t i) {
            if (!removed && !gone.contains(i))
                return false;
            d.events.push_back(s.event(i, false));
            return true;
        });
        return removed;
    });
    for (auto i : at)
        d.grown.erase(i), d.unwheel(i);
    std::erase_if(d.links, [&](auto& l) {
        if (!gone.contains(l.object))
            return false;
        d.system.RemoveConstraint(l.constraint);
        return true;
    });
    for (auto i : at)
        if (!d.ids[i].IsInvalid())
            d.wake(i);
    std::erase_if(d.touches, [&](auto& t) {
        auto& [pair, touch] = t;
        if (!gone.contains(pair.first) && !gone.contains(pair.second))
            return false;
        if (touch.told)
            d.events.push_back({pair.first, pair.second, false, touch.trigger});
        return true;
    });
    for (auto i : at) {
        if (auto id = std::exchange(d.ids[i], {}); !id.IsInvalid()) {
            if (api.IsAdded(id))
                api.RemoveBody(id);
            api.DestroyBody(id);
            d.listener.objects.erase(id.GetIndexAndSequenceNumber()), d.listener.sensors.erase(id.GetIndexAndSequenceNumber()), d.listener.thin.erase(id.GetIndexAndSequenceNumber());
        }
    }
}
Physics::Pose Physics::pose(size_t index) const {
    auto id = data->ids.at(index);
    if (id.IsInvalid())
        return {};
    auto& api = data->system.GetBodyInterface();
    JPH::RVec3 p;
    JPH::Quat q;
    api.GetPositionAndRotation(id, p, q);
    auto v = api.GetLinearVelocity(id), s = api.GetAngularVelocity(id);
    return {{float(p.GetX()), float(p.GetY()), float(p.GetZ())}, {q.GetX(), q.GetY(), q.GetZ(), q.GetW()}, {v.GetX(), v.GetY(), v.GetZ()}, {s.GetX(), s.GetY(), s.GetZ()}};
}
void Physics::pose(size_t index, const Pose& p) {
    auto id = data->ids.at(index);
    if (id.IsInvalid())
        return;
    auto& api = data->system.GetBodyInterface();
    api.SetPositionAndRotation(id, j(p.position), JPH::Quat(p.rotation[0], p.rotation[1], p.rotation[2], p.rotation[3]).Normalized(), JPH::EActivation::DontActivate);
    if (data->level.objects[index].body == Body::Dynamic)
        api.SetLinearAndAngularVelocity(id, j(p.velocity), j(p.spin));
}
std::pair<Vec3, Vec3> Physics::ground(const std::vector<size_t>& at) const {
    JPH::AABox box; // Empty: low is above high.
    for (auto i : at)
        if (auto& o = data->level.objects.at(i); o.body == Body::Fixed && !o.trigger)
            box.Encapsulate(data->system.GetBodyInterface().GetTransformedShape(data->ids[i]).GetWorldSpaceBounds());
    return {{box.mMin.GetX(), box.mMin.GetY(), box.mMin.GetZ()}, {box.mMax.GetX(), box.mMax.GetY(), box.mMax.GetZ()}};
}
void Physics::step(float dt) {
    if (!(dt > 0 && dt <= .05f))
        throw std::invalid_argument("Invalid physics step");
    if (data->system.Update(dt, 1, &data->temp, &data->jobs) != JPH::EPhysicsUpdateError::None)
        throw std::runtime_error("Physics capacity exceeded");
    data->last = dt;
    data->collect();
    data->overlaps();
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
void Physics::impulse(size_t index, Vec3 v, Vec3 at) {
    if (data->level.objects.at(index).body != Body::Dynamic)
        throw std::invalid_argument("Expected dynamic body");
    data->system.GetBodyInterface().AddImpulse(data->ids.at(index), j(v), JPH::RVec3(at.x, at.y, at.z));
}
void Physics::spin(size_t index, Vec3 radians) {
    if (data->level.objects.at(index).body != Body::Dynamic)
        throw std::invalid_argument("Expected dynamic body");
    data->system.GetBodyInterface().SetAngularVelocity(data->ids.at(index), j(radians));
}
size_t Physics::memory() const {
    size_t bytes = 0;
    JPH::Shape::VisitedShapes seen;
    JPH::BodyIDVector all;
    data->system.GetBodies(all);
    for (auto id : all)
        if (auto shape = data->system.GetBodyInterface().GetShape(id))
            bytes += sizeof(JPH::Body) + shape->GetStatsRecursive(seen).mSizeBytes;
    return bytes;
}
std::vector<Matrix> Physics::matrices() const {
    std::vector<Matrix> out;
    matrices(out);
    return out;
}
void Physics::matrices(std::vector<Matrix>& out) const {
    placeObjects(data->level.objects, out, [&](size_t i) -> std::optional<Matrix> {
        if (data->ids[i].IsInvalid())
            return {};
        auto pose = data->system.GetBodyInterface().GetWorldTransform(data->ids[i]);
        auto scale = data->level.objects[i].transform.scale;
        float s[] = {scale.x, scale.y, scale.z, 1};
        Matrix m;
        for (int c = 0; c < 4; c++)
            for (int r = 0; r < 4; r++)
                m.m[4 * c + r] = pose.GetColumn4(c)[r] * s[c];
        return m;
    });
}
std::vector<Physics::Contact> Physics::contacts() {
    return std::exchange(data->events, {});
}
Vec3 Physics::standing(Vec3 at) const {
    if (data->level.plane != Plane::None)
        return at;
    if (auto floor = raycast({at.x, at.y + 1, at.z}, {0, -1, 0}, 1000))
        at = floor->point;
    return {at.x, at.y + .1f, at.z};
}
std::vector<Physics::Surface> Physics::surfaces(Vec3 low, Vec3 high, const std::function<bool(size_t)>& use) const {
    struct Used : JPH::BodyFilter {
        const Data* d;
        const std::function<bool(size_t)>* use;
        bool ShouldCollideLocked(const JPH::Body& b) const override {
            auto it = d->listener.objects.find(b.GetID().GetIndexAndSequenceNumber());
            return it != d->listener.objects.end() && !b.IsSensor() && (*use)(it->second);
        }
    } filter;
    filter.d = data.get(), filter.use = &use;
    JPH::AllHitCollisionCollector<JPH::TransformedShapeCollector> found;
    const JPH::AABox bounds(j(low), j(high));
    data->system.GetNarrowPhaseQuery().CollectTransformedShapes(bounds, found, {}, {}, filter);
    std::vector<Surface> out;
    for (auto& shape : found.mHits) {
        auto& s = out.emplace_back(Surface{{}, shape.mShape->GetType() == JPH::EShapeType::Convex});
        JPH::Shape::GetTrianglesContext context;
        shape.GetTrianglesStart(context, bounds, JPH::RVec3::sZero());
        JPH::Float3 corners[3 * 256];
        while (int n = shape.GetTrianglesNext(context, 256, corners))
            for (int k = 0; k < 3 * n; k++)
                s.triangles.push_back({corners[k].x, corners[k].y, corners[k].z});
    }
    return out;
}
std::optional<Physics::Box> Physics::box(size_t object) const {
    auto id = data->ids.at(object);
    auto& api = data->system.GetBodyInterface();
    if (id.IsInvalid() || !api.IsAdded(id))
        return std::nullopt;
    auto shape = api.GetTransformedShape(id);
    auto local = shape.mShape->GetLocalBounds();
    auto pose = shape.GetCenterOfMassTransform();
    auto v = [](JPH::Vec3 p) { return Vec3{p.GetX(), p.GetY(), p.GetZ()}; };
    auto half = local.GetExtent();
    return Box{v(pose * local.GetCenter()), {v(pose.GetAxisX() * half.GetX()), v(pose.GetAxisY() * half.GetY()), v(pose.GetAxisZ() * half.GetZ())}};
}
bool Physics::filled(Vec3 center, Vec3 size, size_t without, bool still, const std::function<bool(size_t object)>& use) const {
    if (!(size.x > 0 && size.y > 0 && size.z > 0))
        throw std::invalid_argument("Invalid box");
    struct Solid : JPH::BodyFilter {
        JPH::BodyID without;
        bool still;
        const Data* d;
        const std::function<bool(size_t)>* use;
        bool Uses(const JPH::Body& b) const {
            auto it = d->listener.objects.find(b.GetID().GetIndexAndSequenceNumber());
            return it != d->listener.objects.end() && (*use)(it->second);
        }
        bool ShouldCollide(const JPH::BodyID& id) const override { return id != without; }
        bool ShouldCollideLocked(const JPH::Body& body) const override { return !body.IsSensor() && !body.IsSoftBody() && !(still && body.IsDynamic()) && (!*use || Uses(body)); }
    } solid;
    solid.still = still, solid.use = &use, solid.d = data.get();
    if (without < data->ids.size())
        solid.without = data->ids[without];
    const JPH::BoxShape box(j(size * .5f), 0);
    box.SetEmbedded();
    JPH::AnyHitCollisionCollector<JPH::CollideShapeCollector> hit;
    data->system.GetNarrowPhaseQuery().CollideShape(&box, JPH::Vec3::sReplicate(1), JPH::RMat44::sTranslation(j(center)), {}, JPH::RVec3(j(center)), hit, {}, {}, solid);
    return hit.HadHit();
}
std::optional<Physics::Hit> Physics::raycast(Vec3 from, Vec3 direction, float length, uint16_t layers, size_t without) const {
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
        JPH::BodyID without;
        bool ShouldCollide(const JPH::BodyID& id) const override { return id != without; }
        bool ShouldCollideLocked(const JPH::Body& body) const override { return !body.IsSensor() && !body.IsSoftBody(); }
    } bodyFilter;
    if (without < data->ids.size())
        bodyFilter.without = data->ids[without];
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
void Physics::place(size_t index, Vec3 position) {
    auto id = data->ids.at(index);
    if (id.IsInvalid() || data->level.objects[index].body != Body::Fixed)
        throw std::invalid_argument("Expected a fixed body");
    auto& api = data->system.GetBodyInterface();
    api.SetPosition(id, j(position), JPH::EActivation::DontActivate);
    data->level.objects[index].transform.position = position;
    data->wake(index);
    for (auto& l : data->links) // What hangs on it must follow, also when it sleeps.
        if (data->level.objects[l.object].joints[l.joint].to == int(index) && api.IsAdded(data->ids[l.object]))
            api.ActivateBody(data->ids[l.object]);
}
void Physics::drive(size_t index, Vec3 position, Vec3 rotation, float dt) {
    auto& o = data->level.objects.at(index);
    if (o.body == Body::Dynamic || (o.body == Body::Fixed && !canMove(index)) || !(dt > 0 && dt <= .05f))
        throw std::invalid_argument("Expected a fixed object with components, or one without a body, and a valid time step");
    o.transform.position = position, o.transform.rotation = rotation;
    auto id = data->ids[index];
    auto& api = data->system.GetBodyInterface();
    if (id.IsInvalid())
        return;
    // shortcut: terrain jumps from pose to pose and carries nothing; use an exact mesh for ground that moves.
    if (o.terrain || !api.IsAdded(id)) {
        api.SetPositionAndRotation(id, j(position), turnOf(rotation), JPH::EActivation::DontActivate);
        data->wake(index);
        return;
    }
    if (api.GetMotionType(id) == JPH::EMotionType::Static)
        api.SetMotionType(id, JPH::EMotionType::Kinematic, JPH::EActivation::Activate);
    api.MoveKinematic(id, j(position), turnOf(rotation), dt);
}
bool Physics::canMove(size_t index) const { return !data->level.objects.at(index).components.empty() || data->driven.contains(index); }
void Physics::enable(size_t index, bool on) {
    auto id = data->ids.at(index);
    if (id.IsInvalid())
        throw std::invalid_argument("Expected a body");
    auto& api = data->system.GetBodyInterface();
    if (on == api.IsAdded(id))
        return;
    data->wake(index);
    if (on)
        api.AddBody(id, data->level.objects[index].body == Body::Fixed ? JPH::EActivation::DontActivate : JPH::EActivation::Activate);
    else
        api.RemoveBody(id);
    if (auto it = data->vehicles.find(index); it != data->vehicles.end())
        it->second->SetEnabled(on);
    for (auto& l : data->links) { // Jolt must not solve a joint with a body that is out of the system.
        int to = data->level.objects[l.object].joints[l.joint].to;
        l.constraint->SetEnabled(api.IsAdded(data->ids[l.object]) && (to < 0 || api.IsAdded(data->ids[to])));
        if (to == int(index) && api.IsAdded(data->ids[l.object]))
            api.ActivateBody(data->ids[l.object]); // It lost or regained its hold.
    }
}
std::vector<Physics::JointEnds> Physics::joints() const {
    std::vector<JointEnds> out;
    for (auto& l : data->links) {
        auto end = [](const JPH::Body& b, const JPH::Mat44& local) {
            auto p = b.GetCenterOfMassTransform() * local.GetTranslation();
            return Vec3{float(p.GetX()), float(p.GetY()), float(p.GetZ())};
        };
        auto& c = *l.constraint;
        out.push_back({l.object, l.joint, end(*c.GetBody2(), c.GetConstraintToBody2Matrix()), end(*c.GetBody1(), c.GetConstraintToBody1Matrix()), l.bends});
    }
    return out;
}
void Physics::bend(size_t object, size_t joint, std::vector<Vec3> places) {
    auto& d = *data;
    const auto l = std::ranges::find_if(d.links, [&](auto& l) { return l.object == object && l.joint == joint; });
    if (l == d.links.end() || d.level.objects[object].joints[joint].type != BodyJoint::Type::Rope)
        throw std::invalid_argument("Only a rope can bend");
    auto &other = *l->constraint->GetBody1(), &self = *l->constraint->GetBody2();
    const auto at = [](const JPH::Body& b, const JPH::Mat44& local) { return b.GetCenterOfMassTransform() * local.GetTranslation(); };
    const auto a = at(other, l->constraint->GetConstraintToBody1Matrix()), b = at(self, l->constraint->GetConstraintToBody2Matrix());
    float whole = j(d.level.objects[object].joints[joint].rope).Length();
    JPH::Ref<JPH::TwoBodyConstraint> made;
    if (places.empty()) {
        JPH::DistanceConstraintSettings s;
        s.mPoint1 = a, s.mPoint2 = b, s.mMinDistance = 0, s.mMaxDistance = whole;
        made = s.Create(other, self);
    } else {
        for (size_t k = 1; k < places.size(); k++)
            whole -= length(places[k] - places[k - 1]);
        JPH::PulleyConstraintSettings s;
        s.mBodyPoint1 = a, s.mBodyPoint2 = b, s.mFixedPoint1 = j(places.back()), s.mFixedPoint2 = j(places.front());
        s.mMinLength = 0, s.mMaxLength = std::max(whole, .01f);
        made = s.Create(other, self);
    }
    // shortcut: a Spring on this rope is lost with its first corner. Keep its settings in Link when somebody needs both.
    d.system.RemoveConstraint(l->constraint);
    d.system.AddConstraint(made);
    l->constraint = made, l->bends = std::move(places);
    d.stir(*l);
}
void Physics::motor(size_t object, float turn, float slide, float force) {
    if (!std::isfinite(turn) || !std::isfinite(slide) || !(force >= 0))
        throw std::invalid_argument("Invalid motor");
    for (auto& l : data->links) {
        if (l.object != object)
            continue;
        if (l.constraint->GetSubType() == JPH::EConstraintSubType::Hinge) {
            auto& c = static_cast<JPH::HingeConstraint&>(*l.constraint);
            c.GetMotorSettings().SetTorqueLimit(force);
            c.SetTargetAngularVelocity(turn), c.SetMotorState(JPH::EMotorState::Velocity);
        } else if (l.constraint->GetSubType() == JPH::EConstraintSubType::Slider) {
            auto& c = static_cast<JPH::SliderConstraint&>(*l.constraint);
            c.GetMotorSettings().SetForceLimit(force);
            c.SetTargetVelocity(slide), c.SetMotorState(JPH::EMotorState::Velocity);
        }
        data->stir(l);
    }
}
void Physics::spring(size_t object, float bounces, float damping) {
    if (!(bounces > 0 && bounces <= 60) || !(damping >= 0 && damping <= 100))
        throw std::invalid_argument("Invalid spring");
    const JPH::SpringSettings how(JPH::ESpringMode::FrequencyAndDamping, bounces, damping);
    for (auto& l : data->links) {
        if (l.object != object)
            continue;
        if (l.constraint->GetSubType() == JPH::EConstraintSubType::Hinge) {
            auto& c = static_cast<JPH::HingeConstraint&>(*l.constraint);
            c.GetMotorSettings() = {}, c.GetMotorSettings().mSpringSettings = how;
            c.SetTargetAngle(0), c.SetMotorState(JPH::EMotorState::Position);
        } else if (l.constraint->GetSubType() == JPH::EConstraintSubType::Slider) {
            auto& c = static_cast<JPH::SliderConstraint&>(*l.constraint);
            c.GetMotorSettings() = {}, c.GetMotorSettings().mSpringSettings = how;
            c.SetTargetPosition(0), c.SetMotorState(JPH::EMotorState::Position);
        } else if (l.constraint->GetSubType() == JPH::EConstraintSubType::Distance)
            static_cast<JPH::DistanceConstraint&>(*l.constraint).SetLimitsSpringSettings(how);
        data->stir(l);
    }
}
bool Physics::jointDrive(size_t object, int axis, JointAxis::Drive how, float target, float force) {
    if (axis < 0 || axis > 5 || how >= JointAxis::Drive::Count || !std::isfinite(target) || !(force >= 0))
        throw std::invalid_argument("Invalid drive of a joint");
    bool any = false;
    for (auto& l : data->links) {
        if (l.object != object || l.constraint->GetSubType() != JPH::EConstraintSubType::SixDOF)
            continue;
        auto& axes = data->level.objects[object].joints[l.joint].axes;
        auto& a = axes[axis];
        if (a.mode == JointAxis::Mode::Locked)
            continue;
        a.drive = how, a.target = target, a.force = force;
        auto& c = static_cast<JPH::SixDOFConstraint&>(*l.constraint);
        c.GetMotorSettings(JPH::SixDOFConstraintSettings::EAxis(axis)) = {a.bounces, a.damping, force, force};
        setDrives(c, axes), data->stir(l);
        any = true;
    }
    return any;
}
float Physics::strain(size_t object) const {
    float most = 0;
    for (auto& l : data->links) {
        if (l.object != object || !l.constraint->IsActive()) // What sleeps keeps old numbers.
            continue;
        float pull = 0; // Newton seconds.
        switch (l.constraint->GetSubType()) {
        case JPH::EConstraintSubType::Fixed: pull = static_cast<JPH::FixedConstraint&>(*l.constraint).GetTotalLambdaPosition().Length(); break;
        case JPH::EConstraintSubType::Point: pull = static_cast<JPH::PointConstraint&>(*l.constraint).GetTotalLambdaPosition().Length(); break;
        case JPH::EConstraintSubType::Hinge: pull = static_cast<JPH::HingeConstraint&>(*l.constraint).GetTotalLambdaPosition().Length(); break;
        case JPH::EConstraintSubType::Distance: pull = std::abs(static_cast<JPH::DistanceConstraint&>(*l.constraint).GetTotalLambdaPosition()); break;
        case JPH::EConstraintSubType::Pulley: pull = std::abs(static_cast<JPH::PulleyConstraint&>(*l.constraint).GetTotalLambdaPosition()); break;
        case JPH::EConstraintSubType::Slider: {
            auto& c = static_cast<JPH::SliderConstraint&>(*l.constraint);
            auto across = c.GetTotalLambdaPosition();
            pull = std::hypot(across[0], across[1], c.GetTotalLambdaPositionLimits() + c.GetTotalLambdaMotor());
            break;
        }
        case JPH::EConstraintSubType::SixDOF: {
            auto& c = static_cast<JPH::SixDOFConstraint&>(*l.constraint);
            pull = (c.GetTotalLambdaPosition() + c.GetTotalLambdaMotorTranslation()).Length();
            break;
        }
        default: break;
        }
        most = std::max(most, pull / data->last);
    }
    return most;
}
void Physics::unjoin(size_t object) {
    std::erase_if(data->links, [&](auto& l) {
        if (l.object != object)
            return false;
        data->stir(l);
        data->system.RemoveConstraint(l.constraint);
        return true;
    });
}
struct Ragdoll::Data {
    Physics::Data& world;
    JPH::Ref<JPH::Ragdoll> bodies;
    std::vector<JPH::Vec3> at;
};
static JPH::Mat44 rigid(const Matrix& m) {
    auto col = [&](int i) { return JPH::Vec4(m.m[i], m.m[i + 1], m.m[i + 2], 0); };
    auto turn = JPH::Mat44(col(0), col(4), col(8), JPH::Vec4(0, 0, 0, 1)).GetQuaternion().Normalized();
    return JPH::Mat44::sRotationTranslation(turn, {m.m[12], m.m[13], m.m[14]});
}
Ragdoll::Ragdoll(Physics& physics, size_t object, const std::vector<Bone>& bones, const Settings& how) {
    auto& w = *physics.data;
    auto& o = w.level.objects.at(object);
    if (bones.empty() || bones.size() > 64 || !(how.mass > 0) || !(how.bend >= 0 && how.bend <= bx::kPi) || !(how.twist >= 0 && how.twist <= bx::kPi) || !(how.stiffness >= 0))
        throw std::invalid_argument("Invalid ragdoll");
    JPH::Ref<JPH::RagdollSettings> all = new JPH::RagdollSettings;
    all->mSkeleton = new JPH::Skeleton;
    JPH::Array<JPH::Mat44> rest, start;
    std::vector<JPH::Vec3> at;
    float volume = 0;
    for (size_t i = 0; i < bones.size(); i++) {
        auto& b = bones[i];
        if (b.parent >= int(i) || b.points.empty())
            throw std::invalid_argument("Invalid ragdoll");
        const float bend = b.bend < 0 ? how.bend : std::min(b.bend, bx::kPi), twist = b.twist < 0 ? how.twist : std::min(b.twist, bx::kPi);
        all->mSkeleton->AddJoint(std::to_string(i), b.parent);
        at.push_back(j(b.at));
        JPH::Array<JPH::Vec3> points;
        auto lo = JPH::Vec3::sReplicate(FLT_MAX), hi = -lo, middle = JPH::Vec3::sZero();
        for (auto& p : b.points)
            points.push_back(j(p) - at[i]), lo = JPH::Vec3::sMin(lo, points.back()), hi = JPH::Vec3::sMax(hi, points.back()), middle += points.back() / float(b.points.size());
        JPH::RagdollSettings::Part part;
        JPH::RefConst<JPH::Shape> shape;
        if (auto hull = JPH::ConvexHullShapeSettings(points, .01f).Create(); hull.IsValid())
            shape = hull.Get();
        else // Flat.
            shape = new JPH::RotatedTranslatedShape((lo + hi) / 2, JPH::Quat::sIdentity(), new JPH::BoxShape(JPH::Vec3::sMax((hi - lo) / 2, JPH::Vec3::sReplicate(.02f)), .01f));
        part.SetShape(shape);
        volume += shape->GetVolume();
        part.mPosition = at[i];
        part.mMotionType = JPH::EMotionType::Dynamic;
        part.mMotionQuality = JPH::EMotionQuality::LinearCast;
        part.mObjectLayer = JPH::ObjectLayerPairFilterMask::sGetObjectLayer(uint16_t(1u << o.layer), o.collides);
        part.mFriction = o.friction, part.mRestitution = 0;
        part.mAngularDamping = .2f;
        if (b.parent >= 0) {
            auto* s = new JPH::SwingTwistConstraintSettings;
            s->mPosition1 = s->mPosition2 = at[i];
            s->mTwistAxis1 = s->mTwistAxis2 = middle.NormalizedOr(-JPH::Vec3::sAxisY());
            s->mPlaneAxis1 = s->mPlaneAxis2 = s->mTwistAxis1.GetNormalizedPerpendicular();
            s->mNormalHalfConeAngle = s->mPlaneHalfConeAngle = bend;
            s->mTwistMinAngle = -twist, s->mTwistMaxAngle = twist;
            s->mMaxFrictionTorque = how.stiffness;
            part.mToParent = s;
        }
        all->mParts.push_back(part);
        rest.push_back(JPH::Mat44::sTranslation(at[i]));
        start.push_back(rigid(b.now) * rest.back());
    }
    for (auto& p : all->mParts) {
        p.mOverrideMassProperties = JPH::EOverrideMassProperties::CalculateInertia;
        p.mMassPropertiesOverride.mMass = std::max(how.mass * p.GetShape()->GetVolume() / volume, how.mass * .005f);
    }
    all->Stabilize();
    all->DisableParentChildCollisions(rest.data());
    data = std::make_unique<Data>(w, all->CreateRagdoll(w.groups + 1, 0, &w.system), std::move(at));
    if (!data->bodies)
        throw std::runtime_error("Too many bodies for a ragdoll");
    w.groups++;
    auto& d = *data;
    d.bodies->SetPose(JPH::RVec3::sZero(), start.data());
    for (auto& id : d.bodies->GetBodyIDs())
        w.listener.objects[id.GetIndexAndSequenceNumber()] = object;
    d.bodies->AddToPhysicsSystem(JPH::EActivation::Activate);
    for (size_t i = 0; i < bones.size(); i++)
        w.system.GetBodyInterface().SetLinearVelocity(d.bodies->GetBodyID(int(i)), j(how.velocity + bones[i].push)), w.system.GetBodyInterface().SetAngularVelocity(d.bodies->GetBodyID(int(i)), j(bones[i].spin));
}
Ragdoll::~Ragdoll() {
    if (data) // The IDs stay in the list, so that the ends of its contacts are told in the next step.
        data->bodies->RemoveFromPhysicsSystem();
}
std::vector<std::pair<Vec3, Vec3>> Ragdoll::motion() const {
    std::vector<std::pair<Vec3, Vec3>> out;
    for (auto& id : data->bodies->GetBodyIDs()) {
        JPH::Vec3 v, w;
        data->world.system.GetBodyInterface().GetLinearAndAngularVelocity(id, v, w);
        out.push_back({{v.GetX(), v.GetY(), v.GetZ()}, {w.GetX(), w.GetY(), w.GetZ()}});
    }
    return out;
}
std::vector<Matrix> Ragdoll::now() const {
    std::vector<Matrix> out;
    for (size_t i = 0; i < data->at.size(); i++) {
        auto m = data->world.system.GetBodyInterface().GetWorldTransform(data->bodies->GetBodyID(int(i))) * JPH::Mat44::sTranslation(-data->at[i]);
        for (int c = 0; c < 4; c++)
            for (int r = 0; r < 4; r++)
                (c + r ? out.back() : out.emplace_back()).m[4 * c + r] = m.GetColumn4(c)[r];
    }
    return out;
}
struct Character::Data : JPH::CharacterContactListener {
    Physics::Data& world;
    JPH::Ref<JPH::CharacterVirtual> body;
    float radius, height;
    bool box;
    JPH::BodyID through; // Invalid: nothing.
    float dropped = 1e9f; // Floors with OneWay that are not lower than this are not there: it goes down through one.
    JPH::RVec3 from = JPH::RVec3::sZero(); // Its feet before the move.
    Data(Physics::Data& w, JPH::CharacterVirtual* b, float r, float h, bool x) : world(w), body(b), radius(r), height(h), box(x) { body->SetListener(this); }
    // OneWay: only what is below the feet before the move can hold it.
    bool OnContactValidate(const JPH::CharacterVirtual*, const JPH::BodyID& id, const JPH::SubShapeID& part) override {
        auto it = world.listener.objects.find(id.GetIndexAndSequenceNumber());
        if (it == world.listener.objects.end() || !findComponent(world.level.objects[it->second], "OneWay"))
            return true;
        const auto* other = world.system.GetBodyLockInterfaceNoLock().TryGetBody(id);
        if (!other)
            return true;
        JPH::SubShapeID rest;
        const auto leaf = other->GetTransformedShape().GetSubShapeTransformedShape(part, rest);
        const auto bounds = leaf.GetWorldSpaceBounds();
        const auto low = bounds.mMin + JPH::Vec3::sReplicate(.002f), high = bounds.mMax - JPH::Vec3::sReplicate(.002f);
        float top = -1e9f; // The highest place below its feet.
        for (auto [x, z] : {std::pair{0.f, 0.f}, {radius, 0.f}, {-radius, 0.f}, {0.f, radius}, {0.f, -radius}}) {
            const JPH::Vec3 at(std::clamp(float(from.GetX()) + x, low.GetX(), high.GetX()), high.GetY() + 1, std::clamp(float(from.GetZ()) + z, low.GetZ(), high.GetZ()));
            const JPH::RRayCast ray(JPH::RVec3(at), {0, low.GetY() - at.GetY(), 0});
            JPH::RayCastResult hit;
            if (leaf.CastRay(ray, hit))
                top = std::max(top, at.GetY() + hit.mFraction * ray.mDirection.GetY());
        }
        return top < dropped && float(from.GetY()) >= top - .05f;
    }
    struct Solid : JPH::BodyFilter {
        JPH::BodyID without;
        bool ShouldCollideLocked(const JPH::Body& body) const override { return !body.IsSensor() && !body.IsSoftBody() && body.GetID() != without; }
    };
    static JPH::Ref<JPH::Shape> shape(float radius, float height, bool box) {
        return new JPH::RotatedTranslatedShape({0, height / 2, 0}, JPH::Quat::sIdentity(),
                                               box ? static_cast<JPH::Shape*>(new JPH::BoxShape({radius, height / 2, radius}, .02f)) : new JPH::CapsuleShape(height / 2 - radius, radius));
    }
};
Character::Character(Physics& physics, Vec3 feet, float radius, float height, bool box) {
    if (!(radius > .05f && height > (box ? .1f : 2 * radius)))
        throw std::invalid_argument("Invalid character size");
    JPH::CharacterVirtualSettings s;
    s.mShape = Data::shape(radius, height, box);
    s.mEnhancedInternalEdgeRemoval = box;
    s.mMaxSlopeAngle = JPH::DegreesToRadians(50);
    s.mSupportingVolume = JPH::Plane(JPH::Vec3::sAxisY(), -radius); // Only its lower end can stand on something.
    data = std::make_unique<Data>(*physics.data, new JPH::CharacterVirtual(&s, j(feet), JPH::Quat::sIdentity(), &physics.data->system), radius, height, box);
}
Character::~Character() = default;
void Character::move(Vec3 velocity, float dt, bool stick) {
    if (!(dt > 0 && dt <= .05f))
        throw std::invalid_argument("Invalid character step");
    auto& w = data->world;
    auto layer = JPH::ObjectLayerPairFilterMask::sGetObjectLayer(1, 0xffff);
    Data::Solid solid;
    solid.without = data->through;
    JPH::CharacterVirtual::ExtendedUpdateSettings s;
    s.mWalkStairsStepUp = {0, .35f, 0};
    if (!stick)
        s.mStickToFloorStepDown = JPH::Vec3::sZero(), s.mWalkStairsStepUp = JPH::Vec3::sZero();
    data->from = data->body->GetPosition();
    data->body->SetLinearVelocity(j(velocity));
    data->body->ExtendedUpdate(dt, {0, -9.81f, 0}, s, w.system.GetDefaultBroadPhaseLayerFilter(layer),
                               w.system.GetDefaultLayerFilter(layer), solid, {}, w.temp);
    if (grounded() || feet().y < data->dropped - .02f)
        data->dropped = 1e9f;
}
bool Character::drop() {
    const auto on = floor();
    if (!on || !findComponent(data->world.level.objects[*on], "OneWay"))
        return false;
    data->dropped = feet().y - .1f;
    return true;
}
Vec3 Character::feet() const {
    auto p = data->body->GetPosition();
    return {float(p.GetX()), float(p.GetY()), float(p.GetZ())};
}
void Character::place(Vec3 feet) { data->body->SetPosition(j(feet)); }
void Character::through(std::optional<size_t> object) { data->through = object ? data->world.ids.at(*object) : JPH::BodyID(); }
float Character::height() const { return data->height; }
bool Character::height(float meters) {
    if (!(meters > (data->box ? .1f : 2 * data->radius)))
        throw std::invalid_argument("Invalid character size");
    if (meters == data->height)
        return true;
    auto& w = data->world;
    data->from = data->body->GetPosition();
    auto layer = JPH::ObjectLayerPairFilterMask::sGetObjectLayer(1, 0xffff);
    Data::Solid solid;
    solid.without = data->through;
    if (!data->body->SetShape(Data::shape(data->radius, meters, data->box), meters < data->height ? FLT_MAX : .03f, w.system.GetDefaultBroadPhaseLayerFilter(layer),
                              w.system.GetDefaultLayerFilter(layer), solid, {}, w.temp))
        return false;
    data->height = meters;
    return true;
}
bool Character::grounded() const { return data->body->GetGroundState() == JPH::CharacterVirtual::EGroundState::OnGround; }
Vec3 Character::floorNormal() const {
    const auto n = data->body->GetGroundNormal();
    return grounded() && n.GetY() > .01f ? Vec3{n.GetX(), n.GetY(), n.GetZ()} : Vec3{0, 1, 0};
}
Vec3 walk(Character& body, Vec3 velocity, Vec3 wish, bool jump, float dt, const Stride& stride) {
    bool ground = body.grounded() && velocity.y <= 0; // Not when something threw it up.
    auto v = mix(flat(velocity), wish, approach(ground ? 12.f : 2.f, dt));
    v.y = ground ? 0 : velocity.y - stride.gravity * dt;
    if (ground && jump)
        v.y = stride.rise(stride.jump), ground = false;
    float before = body.feet().y;
    body.move(v + (ground ? body.floorVelocity() : Vec3{}), dt, ground);
    if (v.y > 0 && body.feet().y - before < v.y * dt / 2)
        v.y = 0; // The head hit a roof: fall now.
    return v;
}
Vec3 Character::floorVelocity() const {
    auto on = floor();
    if (!on || data->world.level.objects[*on].body == Body::Dynamic) // A ball that rolls under the feet would throw it off.
        return {};
    data->body->UpdateGroundVelocity();
    auto v = data->body->GetGroundVelocity();
    return {v.GetX(), v.GetY(), v.GetZ()};
}
std::vector<size_t> Character::touching() const {
    std::vector<size_t> out;
    for (auto& contact : contactSlots())
        if (out.empty() || out.back() != contact.first)
            out.push_back(contact.first);
    return out;
}
std::vector<std::pair<size_t, size_t>> Character::contactSlots() const {
    auto& w = data->world;
    auto layer = JPH::ObjectLayerPairFilterMask::sGetObjectLayer(1, 0xffff);
    struct Triggers : JPH::BodyFilter {
        bool ShouldCollideLocked(const JPH::Body& body) const override { return body.IsSensor(); }
    } triggers;
    JPH::AllHitCollisionCollector<JPH::CollideShapeCollector> found;
    w.system.GetNarrowPhaseQuery().CollideShape(data->body->GetShape(), JPH::Vec3::sReplicate(1), data->body->GetCenterOfMassTransform(), {},
                                                JPH::RVec3::sZero(), found, w.system.GetDefaultBroadPhaseLayerFilter(layer),
                                                w.system.GetDefaultLayerFilter(layer), triggers);
    std::vector<std::pair<size_t, size_t>> out;
    for (auto& hit : found.mHits)
        out.emplace_back(w.listener.objects.at(hit.mBodyID2.GetIndexAndSequenceNumber()), 0);
    for (auto& s : w.sensors) {
        auto id = w.ids[s.owner];
        auto& api = w.system.GetBodyInterface();
        if (!api.IsAdded(id) || !w.pairs.ShouldCollide(layer, api.GetObjectLayer(id)))
            continue;
        auto pose = s.pose(w);
        JPH::TransformedShape volume(pose.GetTranslation(), pose.GetQuaternion(), s.shape, id);
        JPH::AnyHitCollisionCollector<JPH::CollideShapeCollector> hit;
        volume.CollideShape(data->body->GetShape(), JPH::Vec3::sReplicate(1), data->body->GetCenterOfMassTransform(), {},
                            JPH::RVec3::sZero(), hit);
        if (hit.HadHit())
            out.emplace_back(s.owner, s.slot);
    }
    if (auto on = floor())
        out.emplace_back(*on, 0);
    std::sort(out.begin(), out.end());
    out.erase(std::unique(out.begin(), out.end()), out.end());
    return out;
}
std::optional<size_t> Character::floor() const {
    auto id = data->body->GetGroundBodyID();
    if (!grounded() || id.IsInvalid())
        return std::nullopt;
    auto it = data->world.listener.objects.find(id.GetIndexAndSequenceNumber()); // Not there: removed since the last move.
    return it == data->world.listener.objects.end() ? std::nullopt : std::optional(it->second);
}
struct SoftBody::Data {
    Physics::Data& world;
    JPH::BodyID id;
    JPH::Body& body() const { return *world.system.GetBodyLockInterfaceNoLock().TryGetBody(id); } // Nothing else uses the system between steps.
    auto& vertices() const { return static_cast<JPH::SoftBodyMotionProperties*>(body().GetMotionProperties())->GetVertices(); }
};
SoftBody::SoftBody(Physics& physics, size_t object, const Shape& shape) : data(new Data{*physics.data, {}}) {
    auto& w = data->world;
    const auto count = shape.points.size();
    if (count < 2 || count > 10000 || !(shape.mass > 0) || !(shape.radius > 0))
        throw std::invalid_argument("Invalid cloth");
    JPH::Ref<JPH::SoftBodySharedSettings> settings = new JPH::SoftBodySharedSettings;
    const float light = float(count) / shape.mass;
    const std::set<uint32_t> held(shape.held.begin(), shape.held.end());
    for (uint32_t i = 0; i < count; i++) {
        auto& p = shape.points[i];
        settings->mVertices.push_back({{p.x, p.y, p.z}, {0, 0, 0}, held.contains(i) ? 0.f : light});
    }
    for (auto& f : shape.faces)
        settings->AddFace({f[0], f[1], f[2]});
    for (auto& [a, b, soft] : shape.edges)
        settings->mEdgeConstraints.push_back({a, b, soft});
    settings->CalculateEdgeLengths();
    for (auto& [a, b, most] : shape.tethers)
        settings->mLRAConstraints.push_back({a, b, most});
    settings->mVertexRadius = shape.radius;
    settings->Optimize();
    auto& o = w.level.objects.at(object);
    JPH::SoftBodyCreationSettings make(settings, JPH::RVec3::sZero(), JPH::Quat::sIdentity(), JPH::ObjectLayerPairFilterMask::sGetObjectLayer(uint16_t(1u << o.layer), o.collides));
    make.mNumIterations = 10, make.mLinearDamping = shape.damping, make.mAllowSleeping = false, make.mFriction = o.friction;
    data->id = w.system.GetBodyInterface().CreateAndAddSoftBody(make, JPH::EActivation::Activate);
    if (data->id.IsInvalid())
        throw std::runtime_error("Too many bodies for a cloth");
    if (!shape.through.empty())
        w.listener.through[data->id] = shape.through;
}
SoftBody::~SoftBody() {
    data->world.listener.through.erase(data->id);
    auto& api = data->world.system.GetBodyInterface();
    api.RemoveBody(data->id), api.DestroyBody(data->id);
}
std::vector<SoftBody::Point> SoftBody::points() const {
    std::vector<Point> out;
    const auto middle = data->body().GetCenterOfMassPosition();
    for (auto& v : data->vertices()) {
        const auto p = middle + v.mPosition;
        out.push_back({{float(p.GetX()), float(p.GetY()), float(p.GetZ())}, {v.mVelocity.GetX(), v.mVelocity.GetY(), v.mVelocity.GetZ()}});
    }
    return out;
}
void SoftBody::velocity(size_t point, Vec3 v) { data->vertices().at(point).mVelocity = j(v); }
struct Vehicle::Data {
    Physics::Data& world;
    size_t object;
    JPH::Ref<JPH::VehicleConstraint> constraint;
    float speed;
    auto& controller() const { return static_cast<JPH::WheeledVehicleController&>(*constraint->GetController()); }
    float ahead() const {
        auto& body = *constraint->GetVehicleBody();
        return body.GetLinearVelocity().Dot(body.GetRotation().RotateAxisZ());
    }
};
Vehicle::Vehicle(Physics& physics, size_t object, const std::vector<Wheel>& wheels, const Settings& s) : data(new Data{*physics.data, object, nullptr, s.speed}) {
    auto& w = data->world;
    if (w.level.objects.at(object).body != Body::Dynamic || wheels.size() < 2 || wheels.size() > 20 || w.vehicles.contains(object))
        throw std::invalid_argument("A vehicle needs a dynamic body and 2 to 20 wheels");
    JPH::VehicleConstraintSettings make;
    make.mMaxPitchRollAngle = 70 * pi / 180;
    auto* control = new JPH::WheeledVehicleControllerSettings;
    make.mController = control;
    control->mEngine.mMaxTorque = s.torque;
    std::vector<int> driven;
    float radius = 0;
    for (size_t i = 0; i < wheels.size(); i++) {
        auto& from = wheels[i];
        if (!(from.radius > 0 && from.width > 0 && from.travel > 0))
            throw std::invalid_argument("Invalid wheel");
        JPH::Ref<JPH::WheelSettingsWV> to = new JPH::WheelSettingsWV;
        to->mPosition = j(from.at) + JPH::Vec3(0, from.travel, 0);
        to->mSuspensionMinLength = from.travel / 2, to->mSuspensionMaxLength = from.travel * 1.5f;
        to->mSuspensionSpring = {JPH::ESpringMode::FrequencyAndDamping, s.spring, .6f};
        to->mRadius = from.radius, to->mWidth = from.width;
        to->mMaxSteerAngle = from.steers ? s.steer : 0;
        to->mMaxBrakeTorque = s.brake, to->mMaxHandBrakeTorque = from.steers ? 0 : 2.5f * s.brake;
        for (auto* grip : {&to->mLongitudinalFriction, &to->mLateralFriction})
            for (auto& p : grip->mPoints)
                p.mY *= s.grip;
        make.mWheels.push_back(to.GetPtr());
        if (from.drives)
            driven.push_back(int(i)), radius = from.radius;
    }
    if (driven.empty())
        throw std::invalid_argument("No wheel of the vehicle has a motor");
    for (size_t i = 0; i < driven.size(); i += 2) {
        auto& d = control->mDifferentials.emplace_back();
        d.mLeftWheel = driven[i], d.mRightWheel = i + 1 < driven.size() ? driven[i + 1] : -1;
        d.mEngineTorqueRatio = 1 / float((driven.size() + 1) / 2);
        // The motor is at its fastest a little over the wanted speed, in the last gear.
        d.mDifferentialRatio = control->mEngine.mMaxRPM * 2 * pi / 60 * radius / (s.speed * 1.1f * control->mTransmission.mGearRatios.back());
    }
    for (size_t i = 0; i + 1 < wheels.size(); i += 2) // Pairs that are side by side.
        if (std::abs(wheels[i].at.z - wheels[i + 1].at.z) < wheels[i].radius)
            make.mAntiRollBars.push_back({int(i), int(i + 1), w.level.objects[object].mass});
    auto& body = *w.system.GetBodyLockInterfaceNoLock().TryGetBody(w.ids[object]);
    data->constraint = new JPH::VehicleConstraint(body, make);
    data->constraint->SetVehicleCollisionTester(new JPH::VehicleCollisionTesterCastCylinder(body.GetObjectLayer()));
    w.system.AddConstraint(data->constraint), w.system.AddStepListener(data->constraint);
    w.vehicles[object] = data->constraint;
}
Vehicle::~Vehicle() {
    if (auto it = data->world.vehicles.find(data->object); it != data->world.vehicles.end() && it->second == data->constraint)
        data->world.unwheel(data->object);
}
void Vehicle::drive(float ahead, float right, float brake, float hand) {
    if (ahead != 0 || right != 0 || brake < 1)
        data->world.system.GetBodyInterface().ActivateBody(data->constraint->GetVehicleBody()->GetID());
    if (const float now = data->ahead(); ahead * now > 0 && std::abs(now) > data->speed * (ahead < 0 ? .3f : 1))
        ahead = 0;
    data->controller().SetDriverInput(ahead, -right, brake, hand); // Its right is our left: it has the x axis the other way.
}
float Vehicle::speed() const { return data->ahead(); }
float Vehicle::turns() const { return data->controller().GetEngine().GetCurrentRPM(); }
int Vehicle::gear() const { return data->controller().GetTransmission().GetCurrentGear(); }
std::vector<Matrix> Vehicle::wheels() const {
    std::vector<Matrix> out;
    for (JPH::uint i = 0; i < data->constraint->GetWheels().size(); i++) {
        const auto m = data->constraint->GetWheelLocalTransform(i, JPH::Vec3::sAxisX(), JPH::Vec3::sAxisY());
        auto& to = out.emplace_back();
        for (int c = 0; c < 4; c++)
            for (int r = 0; r < 4; r++)
                to.m[4 * c + r] = m.GetColumn4(JPH::uint(c))[JPH::uint(r)];
    }
    return out;
}
} // namespace engine
