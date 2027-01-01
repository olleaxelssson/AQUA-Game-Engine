// The parts of the engine that need no graphics card. Arguments: the assets, then the names of the tests to run. None: all of them.
#include "check.hpp"
#include "coast.hpp"
#include "spectrum.hpp"
#include <engine/surface.hpp>
#include <engine/course.hpp>
#include "occlusion.hpp"
#include "pictures.hpp"
#include <engine/animation.hpp>
#include <engine/book.hpp>
#include <engine/graph.hpp>
#include <engine/input.hpp>
#include <engine/interface.hpp>
#include <engine/keyframes.hpp>
#include <engine/log.hpp>
#include <engine/simulation.hpp>
#include <engine/states.hpp>
#include <engine/lesson.hpp>
#include <engine/take.hpp>
#include <engine/world.hpp>
#include <engine/package.hpp>
#include <bit>
#include <complex>
#include <cstring>
#include <random>
static fs::path assets;
// As rejects, but another kind of error is a fault.
template <class Error> static bool throws(auto action) {
    try {
        action();
    } catch (const Error&) {
        return true;
    }
    return false;
}
static bool near(float a, float b, float by) { return std::abs(a - b) < by; }
static Vec3 placeOf(const Matrix& m) { return {m.m[12], m.m[13], m.m[14]}; }
static bool same(const Matrix& a, const Matrix& b, float by) {
    return std::equal(a.m, a.m + 16, b.m, [&](float x, float y) { return near(x, y, by); });
}
static Object floorOf(float size) { return thing("Floor", {0, -.5f, 0}, {size, 1, size}, Body::Fixed); }
static size_t running(const Level& level) {
    Physics sim(level);
    return Components(level, sim).running();
}
static void run(Components& parts, int count, Character* who = nullptr) {
    for (int i = 0; i < count; i++) {
        if (who)
            who->move(Vec3{0, who->grounded() ? 0.f : -3.f, 0} + who->floorVelocity(), 1 / 60.f);
        parts.step(1 / 60.f, who);
    }
}
static double since(std::chrono::steady_clock::time_point start) { return std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - start).count(); }
// 1 m large and without a body, with components.
static Object marker(const std::string& name, Vec3 at, std::vector<Component> parts = {}) { return thing(name, at, {1, 1, 1}, Body::None, std::move(parts)); }
struct Hero { // A player, moved as its program does it.
    Components& parts;
    Character who;
    Vec3 velocity{}, wish{}, look{0, 0, 1}, home{};
    std::set<Act> keys = {};
    bool jump = false;                 // In the first step of play().
    float top = 0, yaw = 0, pitch = 0; // The highest place of the feet in the last play(), and how far the view turned.
    Hero(Physics& sim, Components& parts, Vec3 at = {}) : parts(parts), who(sim, at) {}
    void play(int count) {
        top = 0;
        for (int i = 0; i < count; i++) {
            for (size_t k = 0; k < size_t(Act::Count); k++)
                parts.press(Act(k), keys.contains(Act(k)));
            parts.steer(wish, look);
            velocity = walk(who, velocity, wish, jump && !i, 1 / 120.f, parts.stride());
            parts.step(1 / 120.f, &who);
            parts.settle(who, velocity, home);
            const auto [side, up] = parts.turned();
            yaw += side, pitch += up;
            top = std::max(top, who.feet().y);
        }
    }
    void press(Act act, int count) { keys.insert(act), play(count), keys.erase(act); }
    void go(Vec3 to) { who.place(to), velocity = wish = {}, look = {0, 0, 1}; }
    Vec3 feet() const { return who.feet(); }
};
static std::pair<Vec3, Vec3> bounds(const std::vector<LitVertex>& mesh) {
    Vec3 low{INFINITY, INFINITY, INFINITY}, high = -low;
    for (auto& v : mesh) {
        low = {std::min(low.x, v.pos.x), std::min(low.y, v.pos.y), std::min(low.z, v.pos.z)};
        high = {std::max(high.x, v.pos.x), std::max(high.y, v.pos.y), std::max(high.z, v.pos.z)};
    }
    return {low, high};
}
static void course() {
    Level level;
    level.objects.resize(4);
    level.objects[0].role = GameRole::Player, level.objects[0].body = Body::Dynamic;
    level.objects[0].driveSpeed = 12, level.objects[0].response = 17;
    for (size_t i = 1; i < 4; ++i) {
        auto& target = level.objects[i];
        target.role = GameRole(i + 1), target.body = Body::Fixed, target.trigger = true;
    }
    const auto back = saved(level);
    CHECK(back.objects[0].driveSpeed == 12 && back.objects[0].response == 17)
    Course run(back);
    run.contact(back, {0, 3, true, true});
    run.check(0);
    CHECK(!run.over())
    run.contact(back, {0, 3, false, true});
    run.contact(back, {0, 1, true, true});
    run.contact(back, {0, 1, true, true});
    CHECK(run.collected == 1 && run.taken == std::set<size_t>{1})
    run.contact(back, {0, 3, true, true});
    run.check(0);
    CHECK(run.state == Course::State::Finished)
    Course retry(back);
    retry.contact(back, {0, 2, true, true});
    CHECK(retry.state == Course::State::Crashed && retry.collected == 0)
}
static void courseItems() {
    Level level;
    level.objects.resize(7);
    auto& v = level.objects;
    v[0].role = GameRole::Player, v[0].body = Body::Dynamic, v[0].model = "@sphere";
    const GameRole roles[]{GameRole::Pickup, GameRole::Shield, GameRole::Boost, GameRole::Checkpoint, GameRole::Finish, GameRole::Sweeper};
    for (int i = 1; i < 7; i++)
        v[i].role = roles[i - 1], v[i].body = Body::Fixed, v[i].trigger = true, v[i].transform.position.z = float(i) * 10;
    v[6].transform.position = {-2, 0, 0}, v[6].travel = 2, v[6].period = 1;
    const auto back = saved(level);
    CHECK(back.objects[6].travel == 2 && back.objects[6].role == GameRole::Sweeper)
    Physics physics(back);
    Course run(back);
    for (size_t item : {1, 2, 4})
        run.contact(back, {0, item, true, true});
    run.after({0, 1, 40});
    CHECK(run.saves)
    run.contact(back, {0, 3, true, true});
    CHECK(run.boostLeft > 0 && run.shieldLeft > 0)
    run.state = Course::State::Running;
    for (int i = 0; i < 24; i++) {
        run.drive(back, physics, 0, 0, 1.f / 120), physics.step(1.f / 120);
        for (auto& e : physics.contacts())
            run.contact(back, e);
        run.after(physics.position(0));
    }
    CHECK(run.shieldLeft == 0 && !run.over() && physics.position(6).x > -.3f)
    run.check(-10);
    CHECK(run.resume(back, physics) && run.collected == 1 && run.shieldLeft > 0 && run.boostLeft == 0)
    CHECK(run.taken.contains(1) && !run.taken.contains(3) && run.elapsed >= 2)
    CHECK(physics.position(0).z == 40 && level.objects[0].transform.position.z == 0)
}
static void jobs() {
    Jobs jobs(2);
    auto mesh = jobs.run([] { return readModel((assets / "crystal.obj").string()); });
    auto tex = jobs.run([] { return readImage((assets / "grid.ppm").string()); });
    CHECK(mesh.get().size() == 24 && tex.get().pixels.size() == 128 * 128 * 4)
    auto bad = jobs.run([] { return readModel("absent-model.obj"); });
    CHECK(throws<std::runtime_error>([&] { bad.get(); }))
    CHECK(jobs.run([] { return 8; }).get() == 8)
}
static void ballOnFloor() {
    Level level;
    level.objects = {floorOf(10), thing("Ball", {0, 4, 0}, {1, 1, 1}, Body::Dynamic), thing("Child", {0, 1, 0})};
    level.objects[1].model = "@sphere", level.objects[2].parent = 1;
    level.lights.push_back({.type = Light::Type::Spot, .position = {1, 4, 2}, .direction = {0, -1, .2f}, .range = 12, .inner = .2f, .outer = .4f});
    level.shadowDistance = 80;
    auto loaded = saved(level);
    CHECK(loaded.objects.size() == 3 && loaded.objects[1].body == Body::Dynamic && loaded.objects[2].parent == 1)
    CHECK(loaded.lights.size() == 2 && loaded.lights[1].type == Light::Type::Spot && loaded.lights[1].range == 12 &&
          loaded.lights[1].outer == .4f && loaded.lights[1].direction.z == .2f && loaded.shadowDistance == 80)
    for (int bad = 0; bad < 3; bad++) {
        auto broken = level;
        if (bad == 0) broken.lights[1].inner = .5f; // Inner cone wider than outer.
        if (bad == 1) broken.lights[1].direction = {};
        if (bad == 2) broken.lights.resize(129);
        CHECK(throws<std::runtime_error>([&] { broken.validate(); }))
    }
    Physics sim(loaded);
    steps(sim, 360);
    auto poses = sim.matrices();
    CHECK(poses[1].m[13] > .47f && poses[1].m[13] < .52f)
    CHECK(poses[2].m[13] > 1.47f && poses[2].m[13] < 1.52f)
    sim.impulse(1, {0, 5, 0});
    steps(sim, 30);
    CHECK(sim.matrices()[1].m[13] > 1)
    loaded.objects[0].parent = 2;
    CHECK(throws<std::runtime_error>([&] { loaded.validate(); }))
}
static void hierarchy() {
    Level authored;
    authored.objects = {thing("A", {2, 0, 0}), thing("B", {0, 8, 0}, {1, 1, 1}, Body::Fixed), thing("C", {1, 0, 0}), thing("D", {0, 0, 3})};
    authored.objects[2].parent = 0, authored.objects[3].parent = 2;
    auto edit = saved(authored);
    std::vector<Matrix> frame;
    edit.matrices(frame);
    CHECK(frame[3].m[12] == 3 && frame[3].m[14] == 3)
    edit.objects[0].transform.position.x = 6;
    edit.matrices(frame);
    CHECK(frame[3].m[12] == 7)
    auto remap = reparentObjects(edit, {2}, 1);
    CHECK(remap[2] == 2 && remap[3] == 3)
    edit.matrices(frame);
    CHECK(frame[3].m[12] == 7 && frame[3].m[13] == 0)
    edit.objects[1].transform.position.y += 2;
    edit.matrices(frame);
    CHECK(frame[3].m[12] == 7 && frame[3].m[13] == 2)
    for (auto& source : {edit, saved(edit)}) {
        Physics play(source);
        Components scripts(play);
        std::vector<Matrix> running;
        play.matrices(running);
        CHECK(running.size() == frame.size())
        for (size_t i = 0; i < frame.size(); ++i)
            CHECK(same(frame[i], running[i], .0001f))
        play.drive(2, {5, 0, 0}, {}, 1.f / 120);
        CHECK(scripts.object(2).transform.position.x == 5)
        play.place(1, {0, 10, 0});
        CHECK(scripts.object(1).transform.position.y == 10)
        auto storage = running.data();
        scripts.move(2, {4, 0, 0}, {});
        scripts.step(1.f / 120);
        play.matrices(running);
        CHECK(running.data() == storage)
        CHECK(running[3].m[12] == 4 && running[3].m[13] == 10 && running[3].m[14] == 3)
        scripts.show(2, false);
        CHECK(scripts.hidden().contains(3) && source.objects[3].visible)
        scripts.show(3, false);
        scripts.show(2, true);
        CHECK(!scripts.hidden().contains(2) && scripts.hidden().contains(3))
        scripts.show(3, true);
        CHECK(scripts.hidden().empty() && source.matrices()[3].m[12] == 7)
        std::vector<size_t> region{2, 3};
        auto memory = scripts.remove(region);
        CHECK(memory.moved.at(0).position.x == 4 && scripts.object(2).model.empty())
        play.add(region, source);
        scripts.add(region, source, &memory);
        play.matrices(running);
        CHECK(running[3].m[12] == 4 && running[3].m[14] == 3)
    }
}
static void compoundShapes() {
    Level scene;
    scene.objects = {thing("Gate", {}, {1, 1, 1}, Body::Fixed), thing("Ball", {}, {.5f, .5f, .5f}, Body::Dynamic)};
    auto& gate = scene.objects[0];
    gate.collider = Collider::Box;
    gate.customShape = ColliderPart{Collider::Box, {-2, 0, 0}, {}, {1, 4, 1}};
    gate.colliders = {{Collider::Capsule, {2, 0, 0}, {}, {.5f, 4, 1}},
                      {Collider::Sphere, {}, {}, {1, 1, 1}, true},
                      {Collider::Box, {}, {0, 90, 0}, {8, 4, 3}, true}};
    savePrefab(scene, 0, "compound.prefab");
    auto prefab = loadPrefab("compound.prefab");
    fs::remove("compound.prefab");
    CHECK(prefab.size() == 1 && prefab[0].customShape && prefab[0].colliders.size() == 3 && prefab[0].colliders[2].trigger)
    auto loaded = saved(scene);
    auto& root = loaded.objects[0];
    CHECK(root.customShape && root.customShape->center.x == -2 && root.colliders.size() == 3)
    CHECK(root.colliders[2].rotation.y == 90 && root.colliders[1].trigger)
    Physics sim(loaded);
    auto ray = [&](float x) { return sim.raycast({x, 1, -6}, {0, 0, 1}, 12); };
    CHECK(!ray(0) && ray(-2) && ray(2) && near(ray(2)->distance, 5.5f, .02f))
    Character person(sim, {0, 0, 2});
    CHECK(person.touching() == std::vector<size_t>{0})
    CHECK(person.contactSlots().size() == 1 && person.contactSlots().front().second == 3)
    person.place({0, 0, 0});
    CHECK(person.contactSlots().size() == 2 && person.touching().size() == 1)
    auto step = [&] { return sim.step(1.f / 120), sim.contacts(); };
    auto events = step();
    CHECK(events.size() == 2 && events[0].begin && events[0].trigger && events[0].sensorOwner == 0 &&
          events[0].sensorSlot == 2 && events[1].sensorSlot == 3)
    CHECK(step().empty())
    auto pose = sim.pose(1);
    pose.position.z = 3.9f; // Near the end of the box rotated by 90 degrees.
    sim.pose(1, pose);
    events = step();
    CHECK(events.size() == 1 && !events.front().begin && events.front().sensorSlot == 2)
    sim.enable(0, false);
    events = step();
    CHECK(events.size() == 1 && !events.front().begin && events.front().sensorSlot == 3 && person.touching().empty())
    sim.enable(0, true);
    CHECK(step().size() == 1)
    pose.position = {-1.3f, 0, 0};
    sim.pose(1, pose);
    events = step();
    CHECK(std::any_of(events.begin(), events.end(), [](auto& e) { return e.begin && !e.trigger; }))
    // Move the entire compound. Both solids and the two sensors must follow the dynamic root.
    gate.body = Body::Dynamic, scene.objects[1].body = Body::Fixed;
    Physics moving(scene);
    moving.step(1.f / 120);
    CHECK(moving.contacts().size() == 2)
    auto shifted = moving.pose(0);
    shifted.position.x = 10;
    moving.pose(0, shifted);
    moving.step(1.f / 120);
    auto ends = moving.contacts();
    CHECK(ends.size() == 2 && !ends[0].begin && !ends[1].begin)
    CHECK(moving.raycast({8, 1, -6}, {0, 0, 1}, 12) && moving.raycast({12, 1, -6}, {0, 0, 1}, 12))
    root.colliders[0].size.y = .1f;
    CHECK(rejects([&] { loaded.validate(); }))
}
static void colliderShapes() {
    // The arch is 4 m wide and 3 m high, with an opening 2 m wide and 2 m high.
    std::ofstream obj("arch.obj");
    int base = 0;
    for (auto [lo, hi] : {std::pair{Vec3{-2, 0, -.5f}, Vec3{-1, 2, .5f}}, {{1, 0, -.5f}, {2, 2, .5f}}, {{-2, 2, -.5f}, {2, 3, .5f}}}) {
        for (int i = 0; i < 8; i++)
            obj << "v " << (i & 1 ? hi.x : lo.x) << " " << (i & 2 ? hi.y : lo.y) << " " << (i & 4 ? hi.z : lo.z) << "\n";
        for (auto f : {std::array{1, 3, 4, 2}, {5, 6, 8, 7}, {1, 2, 6, 5}, {3, 7, 8, 4}, {1, 5, 7, 3}, {2, 4, 8, 6}})
            obj << "f " << base + f[0] << " " << base + f[1] << " " << base + f[2] << " " << base + f[3] << "\n";
        base += 8;
    }
    obj.close();
    Level world;
    world.objects = {floorOf(20), thing("Arch", {}, {1, 1, 1}, Body::Fixed)};
    world.objects[1].model = fs::absolute("arch.obj").string();
    auto& shape = world.objects[1].collider;
    auto hits = [&](Collider c, Vec3 from, Vec3 way) {
        shape = c;
        auto hit = Physics(world).raycast(from, way, 20);
        return hit && hit->object == 1 ? hit->distance : -1;
    };
    const Vec3 front{0, 1, -5}, ahead{0, 0, 1};
    CHECK(near(hits(Collider::Auto, front, ahead), 4.5f, .02f) && near(hits(Collider::Hull, front, ahead), 4.5f, .02f))
    CHECK(hits(Collider::Mesh, front, ahead) == -1)                                // Through the opening.
    CHECK(near(hits(Collider::Mesh, {1.5f, 1, -5}, ahead), 4.5f, .001f))           // Into a pillar.
    CHECK(near(hits(Collider::Sphere, front + Vec3{0, .5f, 0}, ahead), 3, .02f))   // Radius 2, centre 1.5 m up.
    CHECK(near(hits(Collider::Capsule, {0, 1.5f, -5}, ahead), 3.5f, .02f))         // Lies along X, radius 1.5.
    CHECK(hits(Collider::Box, {-1.95f, 5, 0}, {0, -1, 0}) > 0 && hits(Collider::Capsule, {-1.95f, 5, 0}, {0, -1, 0}) > 2.5f)
    // A person walks through the exact shape and is stopped by the box.
    for (auto c : {Collider::Auto, Collider::Mesh}) {
        shape = c;
        Physics sim(world);
        Character person(sim, {0, 0, -3});
        for (int i = 0; i < 240; i++)
            person.move({0, -1, 3}, 1.f / 120);
        CHECK(c == Collider::Mesh ? person.feet().z > 2.5f : person.feet().z < -.7f)
    }
    { // A ball lands on the exact shape: the outer side of the triangles is solid.
        auto scene = world;
        scene.objects.push_back(thing("Ball", {0, 5, 0}, {1, 1, 1}, Body::Dynamic));
        scene.objects.push_back(thing("Crystal", {6, 3, 0}, {1, 1, 1}, Body::Dynamic));
        scene.objects[2].model = "@sphere";
        scene.objects[3].model = (assets / "crystal.obj").string(), scene.objects[3].collider = Collider::Hull;
        Physics sim(scene);
        steps(sim, 360);
        CHECK(near(sim.position(2).y, 3.5f, .03f) && sim.position(3).y > .1f && sim.position(3).y < 2)
    }
    // Outlines: a box has 12 edges, and flat faces of the hull show no inner edges.
    auto edges = [&](Collider c) { return shape = c, colliderEdges(world.objects[1]); };
    CHECK(edges(Collider::Box).size() == 24 && edges(Collider::Hull).size() == 24 && edges(Collider::Mesh).size() > 48)
    float left = 0, top = 0;
    for (auto p : edges(Collider::Capsule))
        left = std::min(left, p.x), top = std::max(top, p.y);
    CHECK(near(left, -2, .02f) && near(top, 3, .02f))
    // Files keep the shape. A level without special shapes has no extra section.
    shape = Collider::Mesh;
    world.look.fog = .1f;
    world.save("shapes.level");
    auto back = Level::load("shapes.level");
    CHECK(back.objects[1].collider == Collider::Mesh && back.objects[0].collider == Collider::Auto && back.look == world.look)
    std::ofstream("shapes.level", std::ios::app) << "COLLIDERS 1 9 1\n";
    CHECK(rejects([&] { Level::load("shapes.level"); }))
    shape = Collider::Auto;
    world.save("shapes.level");
    CHECK(readText("shapes.level").find("COLLIDERS") == std::string::npos)
    shape = Collider::Mesh, world.objects[1].body = Body::Dynamic;
    CHECK(rejects([&] { world.validate(); }))
    for (auto file : {"shapes.level", "arch.obj", "arch.obj.meta"})
        fs::remove(file);
}
static void joints() {
    using Type = BodyJoint::Type;
    const Object post = thing("Post", {}, {1, 1, 1}, Body::Fixed);
    { // A pendulum keeps its distance to the pivot and swings through to the other side.
        Level l;
        l.objects = {thing("Bob", {2, 5, 0}, {.5f, .5f, .5f}, Body::Dynamic)};
        l.objects[0].joints = {{.type = Type::Ball, .anchor = {-4, 0, 0}}}; // 2 m, in model space.
        Physics sim(l);
        float lowest = 5, farthest = 2;
        for (int i = 0; i < 360; i++) {
            steps(sim, 1);
            auto p = sim.position(0);
            CHECK(near(length(p - Vec3{0, 5, 0}), 2, .02f))
            lowest = std::min(lowest, p.y), farthest = std::min(farthest, p.x);
        }
        auto ends = sim.joints();
        CHECK(lowest < 3.05f && farthest < -1.5f && ends.size() == 1 && near(ends[0].on, {0, 5, 0}) && near(ends[0].other, {0, 5, 0}))
    }
    { // A door opens to its limit on one side only and stays on its hinge.
        Level l;
        l.objects = {thing("Door", {.5f, 1, 0}, {1, 2, .1f}, Body::Dynamic)};
        l.objects[0].joints = {{.type = Type::Hinge, .anchor = {-.5f, 0, 0}, .limited = true, .high = 1.5f}};
        Physics open(l), shut(l);
        open.impulse(0, {0, 0, -3});
        shut.impulse(0, {0, 0, 3});
        float widest = 0;
        for (int i = 0; i < 240; i++) {
            steps(open, 1), steps(shut, 1);
            auto p = open.position(0);
            widest = std::max(widest, std::atan2(-p.z, p.x));
            CHECK(near(p.y, 1, .02f) && near(length(flat(p)), .5f, .02f) && shut.position(0).z < .03f)
        }
        CHECK(widest > 1.45f && widest < 1.55f)
    }
    { // A drawer moves along its axis up to its limit, and gravity does not pull it down.
        Level l;
        l.objects = {thing("Drawer", {0, 1, 0}, {1, 1, 1}, Body::Dynamic)};
        l.objects[0].joints = {{.type = Type::Slider, .axis = {1, 0, 0}, .limited = true, .high = 2}};
        Physics sim(l);
        sim.impulse(0, {5, 0, 0});
        float reach = 0;
        for (int i = 0; i < 240; i++)
            steps(sim, 1), reach = std::max(reach, sim.position(0).x);
        CHECK(reach > 1.95f && reach < 2.05f && near(sim.position(0).y, 1, .02f) && near(sim.position(0).z, 0, .02f))
    }
    { // A rope is slack until its length is used. Its other end follows a lift.
        Level l;
        l.objects = {thing("Lift", {0, 6, 0}, {1, .2f, 1}, Body::Fixed), thing("Lamp", {0, 4, 0}, {.4f, .4f, .4f}, Body::Dynamic)};
        l.objects[1].joints = {{.type = Type::Rope, .to = 0}};
        Physics sim(l);
        steps(sim, 240);
        CHECK(near(sim.position(1), {0, 4, 0}))
        sim.place(0, {0, 7, 0});
        steps(sim, 360);
        CHECK(near(sim.position(1).y, 5, .05f))
        sim.place(0, {0, 6, 0}); // Slack: it falls one meter, then hangs.
        steps(sim, 6);
        CHECK(sim.position(1).y < 4.999f && sim.position(1).y > 4.5f)
        steps(sim, 480);
        CHECK(near(sim.position(1).y, 4, .05f))
        // Without its support it falls. The joint must not act on a body that is out of the world.
        sim.enable(0, false);
        steps(sim, 120);
        CHECK(sim.position(1).y < 1)
        sim.enable(1, false);
        sim.enable(0, true);
        steps(sim, 10);
    }
    { // Welded boxes fall as one, overlap without pushing, and hit the floor together.
        Level l;
        l.objects = {floorOf(20), thing("Left", {0, 3, 0}, {1, 1, 1}, Body::Dynamic), thing("Right", {.8f, 3, 0}, {1, 1, 1}, Body::Dynamic)};
        l.objects[1].joints = {{.type = Type::Weld, .to = 2}}; // To a later object.
        Physics sim(l);
        steps(sim, 30);
        CHECK(sim.position(1).y < 2.9f)
        steps(sim, 330);
        CHECK(near(sim.position(1).y, .5f, .03f) && near(sim.position(2) - sim.position(1), {.8f, 0, 0}, .03f))
        l.objects[1].joints.clear();
        Physics loose(l);
        steps(loose, 360);
        CHECK(length(loose.position(2) - loose.position(1)) > .95f) // Without the joint they push apart.
    }
    // A bridge between two posts: each plank holds the one before, and the last one also the far post.
    Level bridge;
    bridge.objects = {post, post};
    bridge.objects[0].transform.position = {-3, 3, 0}, bridge.objects[1].transform.position = {3, 3, 0};
    for (int i = 0; i < 5; i++) {
        bridge.objects.push_back(thing("Plank", {float(i - 2), 3, 0}, {.9f, .1f, 1}, Body::Dynamic));
        bridge.objects.back().joints = {{.type = Type::Hinge, .to = i ? i + 1 : 0, .anchor = {-.5f / .9f, 0, 0}, .axis = {0, 0, 1}}};
    }
    bridge.objects[6].joints.push_back({.type = Type::Hinge, .to = 1, .anchor = {.5f / .9f, 0, 0}, .axis = {0, 0, 1}});
    Physics sim(bridge);
    steps(sim, 240);
    for (int i = 2; i < 7; i++)
        CHECK(sim.position(i).y > 2.8f)
    CHECK(sim.joints().size() == 6)
    // Copies hold each other. Removing an object removes its joints and renumbers the rest.
    auto copied = bridge;
    auto made = duplicateObjects(copied, {2, 3});
    CHECK(copied.objects[made[0]].joints[0].to == 0 && copied.objects[made[1]].joints[0].to == made[0])
    auto cut = bridge;
    removeObjects(cut, {0, 3});
    CHECK(cut.objects.size() == 5 && cut.objects[1].joints.empty() && cut.objects[2].joints.empty() &&
          cut.objects[3].joints[0].to == 2 && cut.objects[4].joints[0].to == 3 && cut.objects[4].joints[1].to == 0)
    cut.validate();
    // Files keep every value.
    bridge.objects[4].collider = Collider::Hull;
    auto& full = bridge.objects[5].joints[0];
    full.type = Type::Rope, full.limited = true, full.low = -.25f, full.high = .5f, full.rope = {1, 2, 3};
    const auto back = saved(bridge);
    for (size_t i = 0; i < bridge.objects.size(); i++)
        CHECK(back.objects[i].joints == bridge.objects[i].joints)
    CHECK(back.objects[4].collider == Collider::Hull)
    // Bad joints are refused.
    for (int bad = 0; bad < 8; bad++) {
        auto broken = bridge;
        auto& j = broken.objects[2].joints[0];
        if (bad == 0) j.to = 2;
        if (bad == 1) j.to = 99;
        if (bad == 2) j.axis = {};
        if (bad == 3) j.limited = true;
        if (bad == 4) j.high = 4;
        if (bad == 5) j.rope = {};
        if (bad == 6) broken.objects[2].body = Body::Fixed;
        if (bad == 7) broken.objects[0].body = Body::None;
        CHECK(rejects([&] { broken.validate(); }))
        if (bad > 5) {
            CHECK(removeInvalidJoints(broken) == 1)
            broken.validate();
        }
    }
    // A prefab keeps joints to the world only. An instance keeps its own.
    bridge.objects[2].joints.push_back({.type = Type::Ball});
    savePrefab(bridge, 2, "plank.prefab");
    auto parts = loadPrefab("plank.prefab");
    CHECK(parts.size() == 1 && parts[0].joints.size() == 1 && parts[0].joints[0].to == -1)
    bridge.objects[2].prefab = fs::absolute("plank.prefab").string();
    refreshPrefabs(bridge, false);
    CHECK(bridge.objects[2].joints.size() == 2)
    Level still;
    still.objects = {parts[0]};
    still.objects[0].joints.clear();
    still.objects[0].body = Body::Fixed;
    still.save("plank.prefab");
    refreshPrefabs(bridge, false); // The plank is Fixed now, so it cannot have joints.
    CHECK(bridge.objects[2].joints.empty() && bridge.objects[3].joints.size() == 1)
    fs::remove("plank.prefab");
}
static void contacts() { // Collision layers, triggers, contact events and ray casts.
    Level world;
    world.objects = {floorOf(20), thing("Lander", {-3, 2, 0}, {1, 1, 1}, Body::Dynamic), thing("Ghost", {3, 2, 0}, {1, 1, 1}, Body::Dynamic),
                     thing("Faller", {0, 4, 0}, {1, 1, 1}, Body::Dynamic), thing("Gate", {0, 2, 0}, {3, .5f, 3}, Body::Fixed)};
    const size_t floor = 0, lander = 1, ghost = 2, faller = 3, gate = 4;
    world.objects[ghost].layer = 2;
    world.objects[ghost].collides = 0xffff & ~1u; // Ignores layer 0, where the floor is.
    world.objects[gate].trigger = true;
    world.objects[gate].layer = 3;
    auto back = saved(world);
    CHECK(back.objects[ghost].layer == 2 && back.objects[ghost].collides == 0xfffe && back.objects[gate].trigger &&
          !back.objects[lander].trigger)
    Physics sim(back);
    std::vector<Physics::Contact> events;
    for (int i = 0; i < 240; i++) {
        sim.step(1.f / 120);
        for (auto c : sim.contacts())
            events.push_back(c);
    }
    auto poses = sim.matrices();
    CHECK(near(poses[lander].m[13], .5f, .05f)) // Rests on the floor.
    CHECK(poses[ghost].m[13] < -5)              // Fell through it.
    CHECK(near(poses[faller].m[13], .5f, .05f)) // Passed through the trigger, then landed.
    auto has = [&](size_t a, size_t b, bool begin, bool trigger) {
        return std::any_of(events.begin(), events.end(), [&](auto& c) {
            return c.a == std::min(a, b) && c.b == std::max(a, b) && c.begin == begin && c.trigger == trigger;
        });
    };
    CHECK(has(lander, floor, true, false) && has(faller, floor, true, false))
    CHECK(has(faller, gate, true, true) && has(faller, gate, false, true)) // Entered and left the trigger.
    CHECK(!has(ghost, floor, true, false))
    CHECK(sim.contacts().empty()) // Drained.
    // The ray skips the trigger and hits the floor's top face.
    auto down = sim.raycast({0, 3, 5}, {0, -2, 0}, 10);
    CHECK(down && down->object == floor && near(down->point.y, 0, 1e-3f) && down->normal.y > .99f && near(down->distance, 3, 1e-3f))
    CHECK(!sim.raycast({0, 3, 5}, {0, -1, 0}, 10, 0xffff & ~1u)) // Layer 0 filtered out.
    CHECK(!sim.raycast({0, 3, 5}, {0, -1, 0}, 2))                // Too short.
    auto side = sim.raycast({-6, .5f, 0}, {1, 0, 0}, 10);        // Hits the lander's left face.
    CHECK(side && side->object == lander && side->normal.x < -.99f && near(side->point.x, -3.5f, .02f))
    CHECK(throws<std::invalid_argument>([&] { sim.raycast({0, 0, 0}, {0, 0, 0}, 1); }))
    back.objects[gate].body = Body::Dynamic; // A trigger must be Fixed.
    CHECK(throws<std::runtime_error>([&] { back.validate(); }))
}
static void sceneNodes() {
    Scene scene;
    auto root = scene.create(), child = scene.create(), leaf = scene.create();
    scene.get(root).local = {.position = {4, 0, 0}, .scale = {2, 2, 2}};
    scene.get(child).local.position = {1, 0, 0};
    scene.get(leaf).local.position = {0, 3, 0};
    CHECK(scene.reparent(child, root) && scene.reparent(leaf, child))
    CHECK(!scene.reparent(root, leaf) && !scene.reparent(child, child))
    auto model = scene.world(leaf);
    CHECK(model.m[12] == 6 && model.m[13] == 6)
    CHECK(scene.erase(child) && !scene.erase(child))
    CHECK(scene.world(leaf).m[13] == 3)
    auto replacement = scene.create();
    CHECK(replacement.index == child.index && !scene.alive(child))
    CHECK(!scene.reparent(leaf, child))
    CHECK(throws<std::out_of_range>([&] { scene.get(child); }))
}
static void timing() {
    for (int fps : {30, 60, 144, 240}) {
        FixedClock<> clock;
        int ticks = 0;
        for (int i = 0; i < fps; i++)
            clock.advance(1. / fps, [&] { ++ticks; });
        CHECK(ticks == 120)
        clock.advance(10, [&] { ++ticks; });
        CHECK(ticks == 150)
    }
    { // Frames that come unevenly look even, and in the end no time is lost.
        FrameFilter even;
        double real = 0, given = 0, rough = 0, smooth = 0, was = 1 / 60., before = 1 / 60., most = 0;
        for (int i = 0; i < 1200; i++) {
            const double dt = i == 600 ? .1 : i % 2 ? .0187 : .0147, now = even.filter(dt); // 60 frames in a second, and one that is late.
            if (i > 60 && i < 600)
                rough = std::max(rough, std::abs(dt - was)), smooth = std::max(smooth, std::abs(now - before));
            was = dt, before = now, real += dt, given += now, most = std::max(most, std::abs(given - real));
        }
        std::cout << "from one frame to the next: " << rough * 1000 << " ms became " << smooth * 1000 << " ms, behind at most " << most * 1000 << " ms, at the end " << (given - real) * 1000 << " ms\n";
        CHECK(smooth < rough / 5 && most < .11 && std::abs(given - real) < .02)
    }
    CellWindow<int, 16, 1, 2> cells;
    cells.update(-.01);
    CHECK(cells.center == -1 && cells.cells.size() == 4 && cells.cells.contains(-2))
    cells.cells.at(1) = 42;
    cells.update(16);
    CHECK(cells.cells.at(1) == 42 && !cells.cells.contains(-2))
    cells.update(10000);
    CHECK(cells.cells.size() == 4 && cells.cells.contains(625))
}
static void gltf() {
    for (Vec3 r : {Vec3{.3f, -1.1f, 2.4f}, Vec3{0, 0, 0}, Vec3{-2.9f, .7f, -.2f}}) {
        const auto original = Transform{{1, -2, 3}, r, {.5f, 2, 3}}.matrix();
        CHECK(same(decompose(original).matrix(), original, 1e-4f))
    }
    // Triangles that meet share their tangents, also when the file has none. Else every corner is drawn again.
    for (auto [name, most] : {std::pair{"tree", 12188}, {"branch", 714}, {"grass", 2304}, {"stone", 306}})
        CHECK(readModel((assets / name).string() + ".glb#mesh0.0").size() <= size_t(most) * 3)
    const auto smooth = readModel((assets / "tree.glb#mesh0.0").string());
    std::set<std::array<uint32_t, 13>> corners;
    for (auto& v : smooth)
        corners.insert(std::bit_cast<std::array<uint32_t, 13>>(v));
    CHECK(corners.size() < smooth.size() * 2 / 3)
    for (auto name : {"beacon.gltf", "beacon.glb"}) {
        auto parts = importGltf((assets / name).string());
        CHECK(parts.size() == 5 && parts[0].name == "Beacon" && parts[0].model.empty())
        CHECK(parts[1].parent == 0 && parts[2].parent == 0 && parts[3].parent == 0 && parts[4].parent == 0)
        CHECK(parts[3].name == "Lamp" && near(parts[3].transform.scale.y, .4f, 1e-5f) && near(parts[3].transform.position.y, 1.45f, 1e-5f))
        auto beacon = parts[0].transform.matrix(); // +30 degrees about +Y in glTF, mirrored into left-handed space.
        CHECK(near(beacon.m[0], .8660254f, 1e-5f) && near(beacon.m[2], .5f, 1e-5f))
        CHECK(parts[4].model.empty() && near(parts[4].transform.scale.x, .01f, 1e-6f))
        auto& stone = parts[1].material;
        CHECK(!stone.texture.empty() && !stone.normal.empty() && !stone.surface.empty() && stone.emission.empty())
        CHECK(parts[2].material.emissive.r == 1 && parts[3].material.emissive.g > .4f)
        auto body = readModel(parts[1].model);
        CHECK(body.size() == 36 && body[0].tangent[3] != 0)
        auto lamp = readModel(parts[3].model);
        const auto& t = lamp[0].tangent;
        CHECK(lamp.size() == 36 && near(t[0] * t[0] + t[1] * t[1] + t[2] * t[2], 1, 1e-4f))
        auto image = readImage(stone.normal);
        CHECK(image.width == 32 && image.height == 32 && image.pixels.size() == 32 * 32 * 4)
        Level imported;
        imported.objects = parts;
        imported.validate();
        CHECK(near(imported.matrices()[3].m[13], 1.45f, 1e-5f))
        auto reloaded = saved(imported);
        auto sameKey = [](const std::string& a, const std::string& b) {
            auto i = a.rfind('#'), j = b.rfind('#');
            auto norm = [](std::string f) { return fs::absolute(f).lexically_normal(); };
            return a.substr(i) == b.substr(j) && norm(a.substr(0, i)) == norm(b.substr(0, j));
        };
        CHECK(sameKey(reloaded.objects[1].material.normal, stone.normal) &&
              reloaded.objects[2].material.emissive.g == parts[2].material.emissive.g)
        releaseImports();
    }
    CHECK(throws<std::runtime_error>([] { readModel((assets / "beacon.glb").string() + "#mesh9.0"); }))
}
static void gltfLights() { // Lights and a camera, below a node that is turned 90 degrees about +Y.
    auto lampsFrom = [](const char* generator) {
        std::ofstream("lamps.gltf") << R"({"asset":{"version":"2.0","generator":")" << generator << R"("},"extensionsUsed":["KHR_lights_punctual"],"scene":0,
            "extensions":{"KHR_lights_punctual":{"lights":[{"type":"point","color":[1,0.5,0],"intensity":683,"range":9},
            {"type":"spot","intensity":1366,"spot":{"innerConeAngle":0.2,"outerConeAngle":0.4}},{"type":"directional","intensity":1}]}},
            "cameras":[{"type":"perspective","perspective":{"yfov":0.7,"znear":0.1}}],
            "nodes":[{"name":"Group","translation":[0,1,0],"rotation":[0,0.70710678,0,0.70710678],"children":[1,2,3,4]},
            {"name":"Bulb","translation":[2,0,0],"extensions":{"KHR_lights_punctual":{"light":0}}},
            {"name":"Beam","extensions":{"KHR_lights_punctual":{"light":1}}},{"name":"Sun","extensions":{"KHR_lights_punctual":{"light":2}}},
            {"name":"Eye","translation":[0,0,5],"camera":0}],"scenes":[{"nodes":[0]}]})";
        releaseImports();
        return importGltf("lamps.gltf");
    };
    auto close = [](Vec3 a, Vec3 b) { return near(a, b, 1e-4f); };
    Level lit;
    lit.objects = lampsFrom("A program");
    lit.validate();
    auto found = lamps(lit, lit.matrices());
    CHECK(found.size() == 3 && found[0].type == Light::Type::Point && found[1].type == Light::Type::Spot && found[2].type == Light::Type::Directional)
    CHECK(close(found[0].position, {0, 1, 2}) && found[0].range == 9 && found[0].color.g == .5f && close(found[1].direction, {-1, 0, 0}))
    CHECK(found[1].intensity == 1366 && near(found[1].inner, .2f, 1e-4f) && near(found[1].outer, .4f, 1e-4f))
    lit.objects[0].transform.position.x = 7; // They move with their parent, and go out with it.
    CHECK(close(lamps(lit, lit.matrices())[0].position, {7, 1, 2}) && lamps(lit, lit.matrices(), {0}).empty())
    lit.objects[0].transform.position.x = 0;
    lit.objects[1].components[0].values["channel"] = 5;
    auto& eye = lit.objects[4];
    CHECK(eye.components.at(0).type == "Camera" && near(eye.components[0].values.at("angle"), 40.107f, .01f))
    Physics sim(lit);
    Components parts(sim);
    CHECK(parts.lamps(lit.matrices()).size() == 2)
    parts.set(2, "Lamp", "intensity", 4);
    CHECK(parts.lamps(lit.matrices())[0].intensity == 4)
    CHECK(!parts.eye()) // The view of a file waits until something asks for it.
    parts.set(4, "Camera", "on", 1);
    auto seen = parts.view(nullptr, 0, 0, 0);
    CHECK(seen && close(seen->eye, {5, 1, 0}) && close(seen->target, {4, 1, 0}) && near(seen->fov, 40.107f, .01f))
    CHECK(lit.objects.size() == 5 && eye.name == "Eye" && eye.model.empty())
    auto pose = lit.matrices()[4];
    CHECK(close(placeOf(pose), {5, 1, 0}) && close({pose.m[8], pose.m[9], pose.m[10]}, {-1, 0, 0}))
    CHECK(near(lampsFrom("Khronos glTF Blender I/O v5.1")[2].components.at(0).values.at("intensity"), 2, 1e-4f))
    releaseImports();
    fs::remove("lamps.gltf");
}
static void oldLevel() {
    std::ofstream("old.level") << "LEVEL1 1 .5 1 .4 -2 3 -2 1 .5 .3 3.4 22 1\n"
                                  "\"Floor\" \"@box\" \"\" 0 0 0 0 0 0 1 1 1 1 1 1 .1 .45 1 1 .6 .2 1 1 -1\n";
    auto old = Level::load("old.level");
    CHECK(old.objects.size() == 1 && old.objects[0].body == Body::Fixed && old.objects[0].material.normal.empty())
    fs::remove("old.level");
}
static void portableLevel() { // LEVEL3 stores paths relative to the level, so the folder can move.
    const auto root = freshFolder("project");
    fs::remove_all("moved"), fs::create_directory(root / "assets");
    for (auto file : {"crystal.obj", "beacon.glb"})
        fs::copy_file(assets / file, root / "assets" / file);
    Level portable;
    portable.objects.resize(2);
    auto &crystal = portable.objects[0], &part = portable.objects[1];
    crystal.model = (root / "assets/crystal.obj").string(), crystal.material.normal = "@normal";
    part.model = (root / "assets/beacon.glb").string() + "#mesh0.1", part.material.texture = (root / "assets/beacon.glb").string() + "#image0";
    portable.save("project/scene.level");
    const auto text = readText("project/scene.level");
    CHECK(text.find("\"assets/crystal.obj\"") != text.npos && text.find("\"assets/beacon.glb#image0\"") != text.npos &&
          text.find(":/") == text.npos && text.find(":\\\\") == text.npos)
    fs::rename("project", "moved");
    auto moved = Level::load("moved/scene.level");
    CHECK(fs::path(moved.objects[0].model) == fs::absolute("moved/assets/crystal.obj").lexically_normal() &&
          moved.objects[0].material.normal == "@normal")
    CHECK(moved.objects[1].model.ends_with("#mesh0.1") && readModel(moved.objects[1].model).size() == 36)
    CHECK(readImage(moved.objects[1].material.texture).width == 32)
    releaseImports();
    fs::remove_all("moved");
}
static void frameGraph() { // Culling, ordering, aliasing and errors.
    auto build = [](bool bloom, std::vector<std::string>& ran) {
        FrameGraph g;
        TextureDesc full{64, 64, TextureFormat::RGBA16F}, half{32, 32, TextureFormat::RGBA16F};
        auto out = g.import("backbuffer");
        auto hdr = g.create("hdr", full);
        auto depth = g.create("depth", {64, 64, TextureFormat::D32F});
        auto run = [&ran](const char* n) { return [&ran, n](const FrameGraph::Context&) { ran.push_back(n); }; };
        g.pass("scene", {}, {hdr, depth}, run("scene"), 2);
        auto a = g.create("bright", half), b = g.create("down", {16, 16, TextureFormat::RGBA16F}),
             c = g.create("up", half);
        g.pass("bright", {hdr}, {a}, run("bright"));
        g.pass("down", {a}, {b}, run("down"));
        g.pass("up", {b, a}, {c}, run("up"));
        auto ldr = g.create("ldr", full);
        g.pass("tonemap", bloom ? std::vector{hdr, c} : std::vector{hdr}, {ldr}, run("tonemap"));
        auto unused = g.create("debug", full);
        g.pass("debug", {hdr}, {unused}, run("debug"));
        g.pass("fxaa", {ldr}, {out}, run("fxaa"));
        g.output(out);
        auto plan = g.compile();
        for (auto p : plan.passes)
            g.passes()[p].execute({});
        CHECK(g.resources().size() == plan.slot.size() && g.resources()[1].name == "hdr")
        return plan;
    };
    std::vector<std::string> ran;
    auto plan = build(true, ran);
    CHECK(ran == (std::vector<std::string>{"scene", "bright", "down", "up", "tonemap", "fxaa"}))
    CHECK(plan.culled == 1 && plan.views == 7 && plan.slot[0] == -1)
    // hdr is read by tonemap, so ldr (same desc) cannot reuse it. "up" reads "bright", so they cannot
    // share either: hdr, depth, bright, down, up and ldr need 6 textures.
    CHECK(plan.slots.size() == 6 && plan.slot[1] != plan.slot[6])
    ran.clear();
    auto quiet = build(false, ran);
    CHECK(ran == (std::vector<std::string>{"scene", "tonemap", "fxaa"}) && quiet.culled == 4)
    CHECK(quiet.slots.size() == 3)
    FrameGraph chain; // Same-size ping-pong reuses two textures.
    auto r = chain.create("r0", {8, 8});
    chain.pass("p0", {}, {r}, {});
    for (int i = 1; i < 6; i++) {
        auto next = chain.create("r" + std::to_string(i), {8, 8});
        chain.pass("p" + std::to_string(i), {r}, {next}, {});
        r = next;
    }
    chain.output(r);
    CHECK(chain.compile().slots.size() == 2)
    FrameGraph broken;
    auto never = broken.create("never", {8, 8});
    CHECK(throws<std::logic_error>([&] { broken.pass("reader", {never}, {}, {}); }))
    // In-place modify: a prepass writes depth, the scene reads and writes it. A second plain writer throws.
    FrameGraph modify;
    auto depth = modify.create("depth", {8, 8, TextureFormat::D32F});
    auto color = modify.create("color", {8, 8});
    modify.pass("prepass", {}, {depth}, {});
    modify.pass("scene", {depth}, {color, depth}, {});
    modify.output(color);
    auto& mp = modify.compile();
    CHECK(mp.passes.size() == 2 && mp.slots.size() == 2 && mp.slot[depth] != mp.slot[color])
    CHECK(throws<std::logic_error>([&] { modify.pass("overwrite", {}, {depth}, {}); }))
}
static void environment() {
    // The default sky gives more light from above than below, and a full mip chain.
    Level level;
    auto sky = buildEnvironment("", level.zenith, level.horizon, level.ground);
    auto& sh = sky.sh;
    float up = sh[0][2] + sh[1][2] - sh[8][2], down = sh[0][2] - sh[1][2] - sh[8][2]; // n = (0, +-1, 0), blue
    CHECK(sky.mips.size() == 9 && sky.mips[0].width == 256 && sky.mips[8].width == 1 &&
          sky.mips[0].rgba.size() == 256 * 128 * 4 && up > 2 * down && down > 0)
    // With the sun at one side, that side of the sky is brighter, in the light on walls too, and it turns with the sun. Clouds that cover all make it even.
    for (const Vec3 sun : {Vec3{.9f, .3f, 0}, Vec3{0, .3f, .9f}, Vec3{-.9f, .3f, 0}}) {
        const auto one = buildEnvironment("", level.zenith, level.horizon, level.ground, 0, {.sun = sun, .shines = 1}), grey = buildEnvironment("", level.zenith, level.horizon, level.ground, 0, {.sun = sun, .shines = 0, .clouds = 1, .light = {1, 1, 1}});
        auto wall = [&](const Environment& e, float side) { return e.sh[0][1] + side * (sun.x * e.sh[3][1] + sun.z * e.sh[2][1]) / .9f - e.sh[6][1] * (sun.z != 0 ? -2.f : 1.f) + e.sh[8][1] * (sun.x != 0 ? 1.f : 0.f); };
        CHECK(wall(one, 1) > 1.15f * wall(one, -1) && std::abs(wall(grey, 1) / wall(grey, -1) - 1) < .01f)
        // Rough reflections agree with it, the mean of the sky stays near, and no level has the disc of the sun.
        auto seen = [&](const Environment& e, size_t mip, float side) {
            auto& m = e.mips[mip];
            const float turn = std::atan2(sun.z * side, sun.x * side) / (2 * pi) + .5f;
            return m.rgba[(size_t(m.height * 3 / 8) * size_t(m.width) + size_t(turn * float(m.width)) % size_t(m.width)) * 4 + 1];
        };
        CHECK(seen(one, 3, 1) > 1.15f * seen(one, 3, -1) && seen(one, 0, 1) < 8 * seen(one, 0, -1) && one.sh[0][1] > .8f * sh[0][1] && one.sh[0][1] < 1.6f * sh[0][1])
    }
    const auto off = buildEnvironment("", level.zenith, level.horizon, level.ground, 0, {.sun = {1, 1, 0}});
    CHECK(off.mips[3].rgba == sky.mips[3].rgba)
    // A uniform Radiance HDR file of radiance L gives irradiance pi L and radiance L at every level.
    std::string hdr = "#?RADIANCE\nFORMAT=32-bit_rle_rgbe\n\n-Y 2 +X 4\n";
    for (int i = 0; i < 8; i++)
        hdr += "\x80\x80\x80\x83"; // 128 * 2^(131 - 136) = 4
    write("uniform.hdr", hdr);
    auto even = buildEnvironment("uniform.hdr", 0u, 0u, 0u);
    // stb decodes RGBE with half-step rounding, so the stored value is 128.5 / 32.
    CHECK(near(even.sh[0][0], 4.0156f * pi, .05f) && near(even.sh[1][0], 0, .05f) &&
          near(even.mips[0].rgba[0], 4.0156f, .01f) && near(even.mips[4].rgba[0], 4.0156f, .05f))
    // Turned: a white column of the image goes a quarter of the way around.
    std::string strip = "P6\n8 2\n255\n";
    for (int i = 0; i < 16; i++)
        strip.append(3, i % 8 == 1 ? '\xff' : '\0');
    write("strip.ppm", strip);
    for (auto [turn, white, black] : {std::array{0, 1, 3}, {90, 3, 1}, {-90, 7, 1}}) {
        const auto turned = buildEnvironment("strip.ppm", 0u, 0u, 0u, float(turn));
        auto lit = [&](int column) { return turned.mips[0].rgba[size_t(64 * 256 + column * 32 + 16) * 4] > .5f; };
        CHECK(lit(white) && !lit(black))
    }
    fs::remove("uniform.hdr"), fs::remove("strip.ppm");
    CHECK(throws<std::runtime_error>([] { buildEnvironment("absent.hdr", 0u, 0u, 0u); }))
    // LEVEL5 keeps the environment settings, with the file path relative to the level. The look and the turn are stored only when they differ from the defaults.
    level.ambient = .7f, level.zenith = 0x102030;
    level.environment = fs::absolute("sky.hdr").string();
    level.save("env.level");
    const auto text = readText("env.level");
    CHECK(text.starts_with("LEVEL9") && text.substr(0, text.find('\n')).ends_with("\"sky.hdr\"") && text.find("LOOK") == text.npos && text.find("TURN") == text.npos)
    auto back = Level::load("env.level");
    CHECK(back.ambient == .7f && near(back.zenith.b, float(0x30) / 255, 1e-6f) && back.look == PostSettings{} &&
          fs::path(back.environment) == fs::absolute("sky.hdr").lexically_normal())
    level.turn = -42.5f;
    CHECK(saved(level).turn == -42.5f)
    level.look.fog = .02f, level.look.exposure = 1.5f, level.look.antialias = false;
    level.save("env.level");
    CHECK(Level::load("env.level").look == level.look)
    std::ofstream("env.level", std::ios::app) << "more\n";
    CHECK(rejects([] { Level::load("env.level"); }))
    fs::remove("env.level");
    level.look.fogHeight = 0;
    CHECK(rejects([&] { level.validate(); }))
}
static void edits() { // Of several objects: A > B > C hierarchy plus a root D.
    Level g;
    g.objects = {thing("A", {1, 0, 0}), thing("Box", {0, 2, 0}), thing("Box", {1, 0, 0}), thing("D", {0, 0, 3})};
    g.objects[1].parent = 0, g.objects[2].parent = 1;
    const auto a = g.objects[0], b = g.objects[1], c = g.objects[2];
    auto worldOf = [&](int i) { return placeOf(g.matrices()[i]); };
    auto close = [](Vec3 p, Vec3 q) { return near(p, q, 5e-5f); };
    const Matrix shift = Transform{{0, 0, 5}}.matrix(), quarter = Transform{{}, {0, pi / 2, 0}}.matrix();
    transformObjects(g, {1, 0, 0}, shift); // B is skipped: it moves with A.
    CHECK(close(g.objects[0].transform.position, {1, 0, 5}) && close(g.objects[1].transform.position, {0, 2, 0}) && close(worldOf(2), {2, 2, 5}))
    transformObjects(g, {3}, quarter); // World-space quarter turn: D's position turns with the delta.
    CHECK(close(worldOf(3), Vec3{quarter.m[8], quarter.m[9], quarter.m[10]} * 3) && std::abs(quarter.m[8]) > .99f && near(g.objects[3].transform.rotation.y, pi / 2, 1e-4f))
    auto before = worldOf(2);
    removeObjects(g, {1, 1});
    CHECK(g.objects.size() == 3 && g.objects[1].parent == 0 && close(worldOf(1), before) && g.objects[2].parent == -1)
    auto copies = duplicateObjects(g, {1, 0});
    CHECK(copies == std::vector<int>({3, 4}) && g.objects[3].parent == -1 && g.objects[4].parent == 3 &&
          g.objects[4].name == "Box copy" && close(worldOf(4), worldOf(1)))
    // A move keeps small scales and flattened balls. Only a ball with a body must be round.
    g.objects = {a, b, c};
    g.objects[0].model = "", g.objects[0].transform.scale = {.01f, .01f, .01f};
    g.objects[1].parent = -1, g.objects[1].model = "@sphere", g.objects[1].transform.scale = {4, 1, 200};
    g.objects[2].parent = -1, g.objects[2].model = "@sphere", g.objects[2].body = Body::Dynamic;
    transformObjects(g, {0, 1}, shift);
    auto flattened = g.objects[1].transform.scale;
    CHECK(near(g.objects[0].transform.scale.x, .01f, 1e-6f) && near(flattened.x, 4, 1e-4f) && near(flattened.y, 1, 1e-4f) && near(flattened.z, 200, 1e-2f))
    transformObjects(g, {2}, Transform{{}, {}, {2, 1e-3f, 1}}.matrix());
    CHECK(g.objects[2].transform.scale.x == g.objects[2].transform.scale.y && allowedScale(g.objects[2], {1e-3f, 1, 1}).z == .05f)
    g.validate();
}
static int find(const Level& level, const std::string& name) { // -1: not there.
    auto at = std::find_if(level.objects.begin(), level.objects.end(), [&](auto& o) { return o.name == name; });
    return at == level.objects.end() ? -1 : int(at - level.objects.begin());
}
static void parents() { // Another parent, also one that is later in the list. Edit mode, a file and play agree about the places.
    Level t;
    for (auto name : {"Floor", "Cup", "Arm", "Table", "Ball", "Weight"})
        t.objects.push_back(thing(name, {float(t.objects.size() + 1), 2, 1}));
    t.objects[0].body = Body::Fixed;
    t.objects[4].body = t.objects[5].body = Body::Dynamic;
    t.objects[4].joints = {{.to = 5}};
    t.objects[3].model = "", t.objects[3].transform.rotation = {.2f, 1, 0}, t.objects[3].transform.scale = {2, 2, 2};
    t.objects[1].components = {{"Move", {{"x", 3}, {"seconds", 1}}}};
    auto agree = [&](const Level& one, const Level& two, const std::vector<Matrix>& q) {
        const auto p = one.matrices();
        for (size_t i = 0; i < p.size(); i++)
            if (!same(p[i], q.at(find(two, one.objects[i].name)), 1e-3f))
                return false;
        return p.size() == q.size();
    };
    const auto start = t;
    auto index = reparentObjects(t, {1}, 3);
    CHECK(index == std::vector<int>({0, 2, 3, 1, 4, 5}) && t.objects[1].name == "Table" && t.objects[2].parent == 1 && t.objects[4].joints[0].to == 5)
    CHECK(agree(start, t, t.matrices()))
    reparentObjects(t, {find(t, "Arm")}, find(t, "Cup"));
    CHECK(agree(start, t, t.matrices()))
    const auto nested = t;
    CHECK(rejects([&] { reparentObjects(t, {find(t, "Table")}, find(t, "Arm")); }) && rejects([&] { reparentObjects(t, {1}, 1); }) &&
          rejects([&] { reparentObjects(t, {find(t, "Ball")}, 1); }) && agree(nested, t, t.matrices()))
    transformObjects(t, {1}, Transform{{0, 0, 5}}.matrix());
    CHECK(near(flat(placeOf(t.matrices()[find(t, "Arm")])), {3, 0, 6}, 5e-5f))
    auto opened = saved(t);
    CHECK(agree(t, opened, opened.matrices()) && opened.objects[find(opened, "Cup")].components == start.objects[1].components)
    CHECK(agree(opened, opened, Physics(opened).matrices()))
    reparentObjects(opened, {find(opened, "Cup"), find(opened, "Arm")}, -1); // The arm stays on the cup.
    CHECK(opened.objects[find(opened, "Cup")].parent == -1 && opened.objects[find(opened, "Arm")].parent == find(opened, "Cup") &&
          agree(t, opened, opened.matrices()))
    // Objects from another scene refer to each other, not to what was here.
    int first = appendObjects(opened, start.objects);
    CHECK(first == 6 && opened.objects[10].joints[0].to == 11)
    opened.validate();
}
static void thumbnails() {
    // A 4 x 2 image of black and white columns pairs averages to grey at 2 x 1.
    Image src{4, 2, {}};
    for (int i = 0; i < 8; i++)
        for (int c = 0; c < 4; c++)
            src.pixels.push_back(c == 3 || i % 2 ? 255 : 0);
    auto t = thumbnail(src, 2);
    CHECK(t.width == 2 && t.height == 1 && t.pixels.size() == 8 && t.pixels[0] == 127 && t.pixels[3] == 255)
    CHECK(thumbnail(src, 8).width == 4)
    // Six pictures that show the way of each pixel as a color give a round picture that does the same, also at the seams.
    for (auto [w, h] : {std::pair{320, 180}, {120, 200}}) {
        const auto tint = [](Vec3 way, size_t c) { return 127.5f + 100 * (c == 0 ? way.x : c == 1 ? way.y : way.z); };
        std::array<Image, 6> sides;
        for (size_t i = 0; i < 6; i++) {
            const auto cam = roundCamera({1, 2, 3}, .7f, i, float(w) / float(h));
            const auto ahead = cam.target - cam.eye, right = cross(cam.up, ahead);
            const float up = std::tan(cam.fov * pi / 360);
            sides[i] = {w, h, std::vector<uint8_t>(size_t(w * h * 4), 255)};
            for (int y = 0; y < h; y++)
                for (int x = 0; x < w; x++) {
                    const auto way = unit(ahead + right * ((float(x) + .5f) / float(w) * 2 - 1) * (up * float(w) / float(h)) + cam.up * ((1 - (float(y) + .5f) / float(h) * 2) * up));
                    for (size_t c = 0; c < 3; c++)
                        sides[i].pixels[size_t(y * w + x) * 4 + c] = uint8_t(std::lround(tint(way, c)));
                }
        }
        const auto all = roundPicture(sides);
        CHECK(all.width == all.height * 2 && all.height > std::min(w, h))
        float worst = 0;
        for (int y = 0; y < all.height; y++)
            for (int x = 0; x < all.width; x++) {
                const float turn = .7f + (float(x) + .5f) / float(all.width) * 2 * pi - pi, down = (float(y) + .5f) / float(all.height) * pi;
                const auto way = heading(turn) * std::sin(down) + Vec3{0, std::cos(down), 0};
                for (size_t c = 0; c < 3; c++)
                    worst = std::max(worst, std::abs(float(all.pixels[size_t(y * all.width + x) * 4 + c]) - tint(way, c)));
            }
        CHECK(worst < 1.6f)
    }
    auto tall = thumbnail(Image{3, 300, std::vector<uint8_t>(3 * 300 * 4, 9)}, 64);
    CHECK(tall.width == 1 && tall.height == 64 && tall.pixels[0] == 9)
}
static void materials() { // Shared material files: LEVEL6 links, reload from the file, fallback when it is missing.
    const auto root = freshFolder("mat-test");
    const auto file = root / "materials/red.material";
    fs::create_directory(root / "materials");
    Material red;
    red.color = 0xff0000, red.roughness = .8f, red.texture = (root / "grid.png").string();
    saveMaterial(red, file);
    auto back = loadMaterial(file);
    CHECK(back.roughness == .8f && back.color.r == 1 && fs::path(back.texture) == root / "grid.png")
    Level shared;
    shared.objects.resize(2);
    for (auto& o : shared.objects)
        o.materialFile = file.string(), o.material = red;
    shared.save(root / "shared.level");
    red.roughness = .2f;
    saveMaterial(red, file); // Edited elsewhere: the level picks it up.
    auto reloaded = Level::load(root / "shared.level");
    CHECK(reloaded.objects[1].material.roughness == .2f && fs::path(reloaded.objects[0].materialFile) == file)
    fs::remove(file);
    auto fallback = Level::load(root / "shared.level"); // Missing file: the saved copy (.8) is used.
    CHECK(fallback.objects[0].material.roughness == .8f && !fallback.objects[0].materialFile.empty())
    red.uneven = .25f, red.scatter = .75f, red.specular = 0, red.grain = -.5f;
    saveMaterial(red, root / "ice.material");
    CHECK(loadMaterial(root / "ice.material") == red)
    shared.objects[1].material = red, shared.objects[1].materialFile.clear();
    shared.save(root / "ice.level");
    const auto ice = Level::load(root / "ice.level");
    CHECK(ice.objects[0].material.scatter == 0 && ice.objects[1].material == red)
    for (auto bad : {"MATERIAL3 \"\" 1 0 0 .5 .5 \"\" \"\" \"\" \"\" 0 0 0 1 1 1 glitter 1", "MATERIAL1 \"\" 2 0 0 .5 .5"}) {
        write(root / "bad.material", bad);
        CHECK(throws<std::runtime_error>([&] { loadMaterial(root / "bad.material"); }))
    }
    fs::remove_all(root);
}
static Object part(const char* name, int parent, float x) {
    auto o = thing(name, {x, 0, 0});
    o.parent = parent;
    return o;
}
static Object plantedLand() {
    Object land = thing("Land");
    land.model = "@terrain";
    Terrain ground(32, 64);
    ground.kinds = {{2, 4}};
    ground.plant(0, 0, 0, 20, 2, 3);
    CHECK(ground.plants.size() > 5)
    land.terrain = std::make_shared<Terrain>(ground);
    return land;
}
static void prefabs() { // Save a crate (root + lid), place two instances, change the file, reload.
    const auto root = freshFolder("prefab-test"), file = root / "crate.prefab";
    const Object crate = thing("Crate", {5, 0, 5}), other;
    Object lid = thing("Lid", {0, .5f, 0});
    lid.parent = 0;
    auto put = [&](Level& to, int parent) {
        const int at = appendObjects(to, loadPrefab(file));
        to.objects[size_t(at)].parent = parent, to.objects[size_t(at)].prefab = file.string();
    };
    Level source;
    source.objects = {crate, lid, other};
    savePrefab(source, 0, file);
    auto parts = loadPrefab(file);
    CHECK(parts.size() == 2 && parts[0].transform.position.x == 0 && parts[1].parent == 0 && parts[1].name == "Lid")
    Level scene;
    scene.objects = {other};
    put(scene, -1), put(scene, -1);
    scene.objects[1].transform.position.x = -3, scene.objects[3].transform.position.x = 3;
    scene.objects[1].name = "Left crate";
    scene.save(root / "scene.level");
    source.objects[1].transform.position.y = 2; // Raise the lid in the prefab only.
    source.objects[1].name = "High lid";
    savePrefab(source, 0, file);
    auto loaded = Level::load(root / "scene.level");
    int lids = 0;
    for (auto& o : loaded.objects)
        if (o.name == "High lid") {
            ++lids;
            CHECK(o.transform.position.y == 2 && o.parent >= 0 && !loaded.objects[o.parent].prefab.empty())
        }
    CHECK(lids == 2 && loaded.objects.size() == 5 && loaded.objects[1].name == "Left crate" &&
          loaded.objects[1].transform.position.x == -3 && loaded.objects[3].transform.position.x == 3) // Each part keeps its index.
    fs::remove(file);
    auto kept = Level::load(root / "scene.level"); // Missing file: saved parts stay.
    CHECK(kept.objects.size() == 5 && kept.objects[2].name == "Lid")
    CHECK(rejects([&] { refreshPrefabs(kept, false); }))
    Level twoRoots;
    twoRoots.objects = {crate, other};
    twoRoots.save(root / "bad.prefab");
    CHECK(rejects([&] { loadPrefab(root / "bad.prefab"); }))
    // Plants that copy a part of an instance stay, also when the file gets a new part before it.
    savePrefab(source, 0, file);
    Level garden;
    garden.objects = {plantedLand()};
    const auto plants = garden.objects[0].terrain->plants;
    put(garden, -1);
    garden.save(root / "garden.level");
    auto plantsCopy = [&](const char* name) {
        auto l = Level::load(root / "garden.level");
        auto& t = *l.objects[0].terrain;
        return t.plants == plants && t.kinds.size() == 1 && l.objects[t.kinds[0].object].name == name;
    };
    CHECK(plantsCopy("High lid"))
    Object handle = lid;
    handle.name = "Handle";
    source.objects = {crate, handle, source.objects[1]};
    savePrefab(source, 0, file);
    CHECK(plantsCopy("High lid"))
    source.objects[2].name = "Cover"; // A new name: the part in the same place replaces it.
    savePrefab(source, 0, file);
    CHECK(plantsCopy("Handle"))
    // A prefab that no longer fits its levels: they open with their saved parts.
    source.objects = {crate, lid};
    savePrefab(source, 0, file);
    Level full, nested;
    put(full, -1);
    while (full.objects.size() < maxObjects) { // Not from the file each time: that takes long.
        full.objects.push_back(full.objects[0]), full.objects.push_back(full.objects[1]);
        full.objects.back().parent = int(full.objects.size()) - 2;
    }
    full.save(root / "full.level");
    nested.objects = {other};
    put(nested, 0);
    nested.save(root / "nested.level");
    source.objects = {crate, lid, lid};
    source.objects[0].body = Body::Fixed;
    savePrefab(source, 0, file);
    CHECK(Level::load(root / "full.level").objects.size() == maxObjects)
    CHECK(Level::load(root / "nested.level").objects.size() == 3)
    fs::remove_all(root);
}
static void prefabInstances() { // What an instance has of its own stays, and the rest follows the file.
    const auto root = freshFolder("prefab-test"), file = root / "chest.prefab", place = root / "own.level";
    const auto equal = [&](Level a, Level b) {
        for (auto* one : {&a, &b}) // A level gets its ids when it is read.
            for (auto& o : one->objects)
                o.id = 0;
        a.save(root / "a.level"), b.save(root / "b.level");
        return readText(root / "a.level") == readText(root / "b.level");
    };
    using Words = std::vector<std::string>;
    Level chest;
    chest.objects = {part("Chest", -1, 0), part("Lid", 0, 1), part("Lock", 1, 2), part("Foot", 0, 3), part("Foot", 0, 4)};
    savePrefab(chest, 0, file);
    Level l;
    l.objects = {{}, plantedLand()};
    auto ground = *l.objects[1].terrain;
    for (int k = 0; k < 3; k++) {
        auto list = loadPrefab(file);
        list[0].name = "Chest " + std::to_string(k), list[0].transform.position.x = float(k) * 10;
        linkPrefab(l, appendObjects(l, list), file);
    }
    const int first = 2, second = 7, third = 12;
    CHECK(prefabChanges(l, first).empty())
    l.save(place);
    CHECK(readText(place).find("PREFABS") == std::string::npos) // As before, without changes.
    auto& red = l.objects[first + 1];
    red.transform.position.y = 9, red.name = "Red lid", red.material.color = {1, 0, 0};
    l.objects[first + 4].visible = false; // The second of two with one name.
    l.objects[second].components = {{"Move", {{"x", 1}}}};
    ground.kinds[0].object = second + 1; // The land grows copies of the second lid.
    l.objects[1].terrain = std::make_shared<Terrain>(ground);
    l.objects.push_back(part("Sword", first + 1, 5));
    l.objects.back().model = "@sphere";
    removeObjects(l, {third + 1, third + 2}); // The third has no lid.
    const auto changes = prefabChanges(l, first);
    CHECK(prefabPart(l, first + 1)->name == "Lid" && prefabPart(l, first + 1)->transform.position.y != 9 && !prefabPart(l, int(l.objects.size()) - 1) && !prefabPart(l, 0))
    CHECK((changes == Words{"Red lid: name, position, material", "Foot: visible", "Sword: added"}))
    CHECK((prefabChanges(l, third) == Words{"Lid: removed", "Lock: removed"}))
    l.save(place);
    auto again = Level::load(place);
    CHECK(prefabChanges(again, first) == changes && equal(again, l))
    CHECK(equal(Level::load(place, true), l)) // Also a scene that AQUA recovers.
    fs::rename(file, root / "away");
    CHECK(equal(Level::load(place), l)) // Nothing is lost while the file is missing.
    fs::rename(root / "away", file);
    // The file changes: another order, a new part, a moved lid, no first foot, and a hinge on the lid.
    chest.objects = {part("Chest", -1, 0), part("Gem", 0, 6), part("Lid", 0, 7), part("Lock", 2, 8), part("Hinge", 2, 9), part("Foot", 0, 4)};
    chest.objects[2].cast = false, chest.objects[0].material.color = {0, 1, 0};
    savePrefab(chest, 0, file);
    for (auto now : {Level::load(place), l}) {
        refreshPrefabs(now, false);
        auto of = [&](const std::string& name) -> const Object& { return now.objects.at(size_t(find(now, name))); };
        const int lid = find(now, "Red lid"), two = find(now, "Chest 1"), three = find(now, "Chest 2");
        const auto &cover = of("Red lid"), &blade = of("Sword"), &middle = of("Chest 1");
        CHECK(cover.transform.position.x == 1 && cover.transform.position.y == 9 && !cover.cast && cover.material.color.g == 0)
        CHECK(of("Gem").transform.position.x == 6 && blade.parent == lid && blade.model == "@sphere")
        CHECK(of("Lock").transform.position.x == 8 && of("Hinge").parent == lid)
        CHECK(middle.components.size() == 1 && middle.material.color.g == 1 && middle.transform.position.x == 10)
        const auto& land = *now.objects[1].terrain;
        const auto& copied = now.objects.at(size_t(land.kinds[0].object));
        CHECK(land.plants == ground.plants && copied.name == "Lid" && copied.parent == two)
        CHECK((prefabChanges(now, three) == Words{"Lid: removed", "Lock: removed", "Hinge: removed"}))
        CHECK(familyOf(now, three).size() == 3 && familyOf(now, two).size() == 6 && familyOf(now, find(now, "Chest 0")).size() == 7)
        auto twice = now;
        refreshPrefabs(twice, false);
        CHECK(equal(twice, now))
        now.objects[size_t(three)].parts.reset(); // Reset to prefab.
        refreshPrefabs(now, false);
        CHECK(prefabChanges(now, three).empty() && familyOf(now, three).size() == 6)
    }
    // A moved file is no change. The files of an own model and of an added object count as used.
    auto renamed = l;
    renamed.objects[first + 2].model = (assets / "beacon.glb").string();
    renamed.save(place);
    const auto users = findDependents(root, assets / "beacon.glb");
    CHECK(users.size() == 1 && users[0].filename() == "own.level")
    const auto count = prefabChanges(renamed, first).size();
    mapFiles(renamed, [](const fs::path& p) { return p.string() + "x"; });
    CHECK(prefabChanges(renamed, first).size() == count)
    // The instance has the lid in the gem, and then the file has the gem in the lid.
    Level circle;
    linkPrefab(circle, appendObjects(circle, loadPrefab(file)), file);
    circle.objects[2].parent = 1;
    chest.objects = {part("Chest", -1, 0), part("Lid", 0, 7), part("Gem", 1, 6)};
    savePrefab(chest, 0, file);
    refreshPrefabs(circle, false);
    const int lid = find(circle, "Lid"), gem = find(circle, "Gem");
    CHECK(circle.objects.size() == 3 && circle.objects.at(size_t(lid)).parent == 0 && circle.objects.at(size_t(gem)).parent == lid)
    fs::remove_all(root);
}
static void prefabsInPrefabs() { // The inner file changes, and that comes to the outer file and to levels that only know the outer one.
    const auto root = freshFolder("prefab-test"), wheel = root / "wheel.prefab", cart = root / "cart.prefab", yard = root / "yard.level";
    Level small, big, world;
    small.objects = {part("Wheel", -1, 0), part("Hub", 0, 1)};
    savePrefab(small, 0, wheel);
    big.objects = {part("Cart", -1, 0)};
    auto put = [](Level& to, const fs::path& file, float x) {
        const int at = appendObjects(to, loadPrefab(file));
        to.objects[size_t(at)].parent = 0, to.objects[size_t(at)].transform.position.x = x;
        linkPrefab(to, at, file);
    };
    put(big, wheel, -2), put(big, wheel, 2);
    big.objects[4].mass = 9; // The hub of the second wheel has its own.
    savePrefab(big, 0, cart);
    linkPrefab(world, appendObjects(world, loadPrefab(cart)), cart);
    world.save(yard);
    const auto hubs = [&](const Level& l, std::vector<float> places, std::vector<float> masses, size_t count) {
        std::vector<float> x, m;
        for (auto& o : l.objects)
            if (o.name == "Hub")
                x.push_back(o.transform.position.x), m.push_back(o.mass);
        return x == places && m == masses && l.objects.size() == count;
    };
    CHECK(hubs(Level::load(yard), {1, 1}, {1, 9}, 5) && assetDependencies(cart) == std::vector{wheel})
    small.objects[1].transform.position.x = 3, small.objects.push_back(part("Tire", 0, 0));
    savePrefab(small, 0, wheel);
    auto now = Level::load(yard);
    CHECK(hubs(now, {3, 3}, {1, 9}, 7) && prefabChanges(now, 0).empty())
    // Saved again from the level, with a change: the wheels stay linked in the file.
    for (auto& o : now.objects)
        if (o.name == "Hub" && o.mass == 1)
            o.mass = 5;
    savePrefab(now, 0, cart);
    small.objects[1].transform.position.x = 4;
    savePrefab(small, 0, wheel);
    CHECK(hubs(Level::load(yard), {4, 4}, {5, 9}, 7))
    // Not inside itself.
    Level loop;
    loop.objects = {part("Wheel", -1, 0)};
    put(loop, cart, 0);
    CHECK(rejects([&] { savePrefab(loop, 0, wheel); }) && hubs(Level::load(yard), {4, 4}, {5, 9}, 7))
    fs::remove_all(root);
}
static void fullLevel() { // Boxes, edge to edge.
    Level pile;
    pile.objects = {thing("Floor", {5, -.5f, 5}, {40, 1, 40}, Body::Fixed)};
    for (int i = 0; i < 1000; i++)
        pile.objects.push_back(thing("Box", {float(i % 10), i / 100 + .5f, float(i / 10 % 10)}, {1, 1, 1}, Body::Dynamic));
    Physics physics(pile);
    steps(physics, 60);
    CHECK(near(physics.position(1000).y, 9.5f, .1f))
}
static void fileReferences() { // Every kind.
    Level all;
    Object o, land;
    o.model = "a.glb#mesh0.0", o.materialFile = "b", o.prefab = "c", o.sound.file = "d";
    o.material.texture = "e#image1", o.material.surface = "f", o.material.normal = "g", o.material.occlusion = "h", o.material.emission = "i";
    land.model = "@terrain";
    Terrain t(32, 64);
    t.layers[3].texture = "j";
    land.terrain = std::make_shared<Terrain>(t);
    all.objects = {o, land}, all.environment = "k";
    std::string seen;
    mapFiles(all, [&](const fs::path& p) { return seen += p.stem().string(), "new-" + p.string(); });
    std::sort(seen.begin(), seen.end());
    CHECK(seen == "abcdefghijk" && all.objects[0].model == "new-a.glb#mesh0.0" && all.objects[0].sound.file == "new-d" && all.objects[1].model == "@terrain")
}
static void assetIds() { // References survive moves that carry the .meta sidecar.
    const auto root = freshFolder("id-test");
    for (auto d : {"levels", "models", "textures", "materials", "art/props"})
        fs::create_directories(root / d);
    const auto rock = root / "models/rock.obj", boulder = root / "art/props/boulder.obj", level = root / "levels/scene.level";
    fs::copy_file(assets / "crystal.obj", rock);
    fs::copy_file(assets / "grid.ppm", root / "textures/tiles.ppm");
    fs::copy_file(assets / "grid.ppm", root / "textures/loose.ppm");
    Level scene;
    scene.objects.resize(2);
    auto& first = scene.objects[0];
    first.model = rock.string(), first.materialFile = (root / "materials/tiled.material").string(), first.material.texture = (root / "textures/tiles.ppm").string();
    saveMaterial(first.material, first.materialFile);
    scene.objects[1].material.texture = (root / "textures/loose.ppm").string();
    scene.save(level);
    auto id = assetId(rock);
    CHECK(id.size() == 32 && id == assetId(rock) && fs::exists(root / "models/rock.obj.meta"))
    moveAsset(rock, boulder);                                                  // Studio's rename.
    fs::rename(root / "textures", root / "art/textures");                      // A file manager move, with .meta.
    fs::rename(root / "art/textures/loose.ppm.meta", root / "loose.meta.bak"); // This one loses its ID.
    moveAsset(boulder, root / "art/props/Boulder.obj");                        // Only the case changes.
    CHECK(fs::canonical(boulder).filename() == "Boulder.obj")
    CHECK(rejects([&] { moveAsset(root / "art/props/Boulder.obj", level); }))
    moveAsset(root / "art/props/Boulder.obj", boulder);
    auto found = Level::load(level);
    CHECK(fs::path(found.objects[0].model) == boulder)
    CHECK(fs::path(found.objects[0].material.texture) == root / "art/textures/tiles.ppm")
    CHECK(!fs::exists(found.objects[1].material.texture))                          // No .meta: not found, the path stays.
    CHECK(findAssets(root).size() == 3 && findAssets(root).at(id) == boulder) // rock, tiles and the material file
    // Missing files that share only the drive with the level do not start a search of the drive, for each of them.
    Level lost;
    for (int i = 0; i < 5; i++) {
        auto file = root / std::format("gone{}.obj", i);
        fs::copy_file(boulder, file);
        lost.objects.emplace_back().model = file.string();
    }
    lost.save(level);
    auto text = readText(level);
    for (size_t at; (at = text.find("\"../gone")) != text.npos;)
        text.replace(at, 8, "\"" + fs::path(root.root_path() / "not-a-folder/gone").generic_string());
    write(level, text);
    for (int i = 0; i < 5; i++)
        for (auto end : {"", ".meta"})
            fs::remove(root / std::format("gone{}.obj{}", i, end));
    const auto start = std::chrono::steady_clock::now();
    CHECK(!fs::exists(Level::load(level).objects[4].model))
    CHECK(since(start) < 1000)
    write(root / "art/props/boulder.obj.meta", "ASSET1 nothex");
    CHECK(rejects([&] { assetId(boulder); }))
    fs::remove_all(root);
}
static void previews() { // One-asset scenes and a camera that frames them.
    auto rock = previewLevel(assets / "crystal.obj");
    auto cam = previewCamera(rock);
    const float dist = length(cam.eye - cam.target);
    CHECK(rock.objects.size() == 1 && dist > .1f && dist < 50 && cam.nearPlane < dist && cam.farPlane > dist)
    auto ball = previewLevel(assets / "steel.material");
    CHECK(ball.objects[0].model == "@sphere" && ball.objects[0].material.metallic == 1)
    auto target = previewCamera(ball).target; // Unit sphere: radius about 0.87 (half the box diagonal).
    CHECK(near(target.x, 0, 1e-4f) && near(target.y, 0, 1e-4f))
    CHECK(previewLevel(assets / "steel-crate.prefab").objects.size() == 2 && !previewLevel(assets / "beacon.glb").objects.empty())
    CHECK(rejects([] { previewLevel(assets / "grid.ppm"); }))
}
static void dependencies() { // Direct references only, and the reverse lookup.
    using Files = std::vector<fs::path>;
    const auto root = freshFolder("deps-test");
    const auto tiles = root / "tiles.ppm", rock = root / "rock.obj", tiled = root / "tiled.material", prefab = root / "rock.prefab", level = root / "levels/scene.level";
    fs::create_directory(root / "levels");
    fs::copy_file(assets / "grid.ppm", tiles);
    fs::copy_file(assets / "crystal.obj", rock);
    Material material;
    material.texture = tiles.string();
    saveMaterial(material, tiled);
    Level kit, scene;
    kit.objects.resize(1);
    kit.objects[0].model = rock.string(), kit.objects[0].materialFile = tiled.string();
    savePrefab(kit, 0, prefab);
    scene.objects = {{}, kit.objects[0], {}}; // The second one is a stored part of the instance: it belongs to the prefab.
    scene.objects[0].model = "", scene.objects[0].prefab = prefab.string();
    scene.objects[1].parent = 0;
    scene.objects[2].material = material;
    scene.save(level);
    auto same = [](Files a, Files b) { return std::is_permutation(a.begin(), a.end(), b.begin(), b.end()); };
    CHECK(same(assetDependencies(level), {prefab, tiles}))
    CHECK(same(assetDependencies(prefab), {rock, tiled}))
    CHECK(assetDependencies(tiled) == Files{tiles} && assetDependencies(rock).empty())
    CHECK(same(findDependents(root, tiles), {tiled, level}))
    CHECK(findDependents(root, rock) == Files{prefab})
    fs::copy_file(tiled, root / "LOUD.MATERIAL");
    CHECK(assetDependencies(root / "LOUD.MATERIAL").size() == 1 && findDependents(root, tiles).size() == 3)
    // A .gltf uses the files that hold its geometry.
    write(root / "my rock.bin", "data");
    write(root / "model.gltf", R"({"asset":{"version":"2.0"},"buffers":[{"uri":"my%20rock.bin","byteLength":4}]})");
    CHECK(findDependents(root, root / "my rock.bin") == Files{root / "model.gltf"})
    fs::remove_all(root);
}
static void keptImports() { // The next start does not read the models and levels again, but sees each change.
    const auto root = freshFolder("kept-test"), store = root / "kept";
    const auto file = [&](const char* name) { return (root / name).string(); };
    for (auto name : {"beacon.glb", "beacon.gltf", "walker.glb", "face.glb", "crystal.obj"})
        fs::copy_file(assets / name, root / name);
    const auto bytesOf = [](const auto& v) { return std::string(reinterpret_cast<const char*>(v.data()), v.size() * sizeof(v[0])); };
    auto read = [&] { // All that a level takes from them.
        releaseImports();
        std::string all;
        for (auto part : {"beacon.glb#mesh0.0", "beacon.gltf#mesh0.0", "crystal.obj"})
            all += bytesOf(readModel(file(part)));
        for (auto name : {"walker.glb", "face.glb"})
            for (auto& o : importGltf((assets / name).string())) {
                if (o.model.empty())
                    continue;
                const auto key = file(name) + o.model.substr(o.model.rfind('#'));
                all += bytesOf(readModel(key));
                if (!isRigModel(key))
                    continue;
                const auto skin = RigSkin::load(key);
                all += bytesOf(skin.vertices) + bytesOf(skin.joints) + bytesOf(skin.weights) + bytesOf(skin.nodes) + bytesOf(skin.binds) + std::to_string(skin.node);
                for (auto& s : skin.shapes)
                    all += bytesOf(s);
                const auto rig = Rig::load(key);
                all += bytesOf(rig->parents) + bytesOf(rig->order);
                for (auto& n : rig->names)
                    all += n + "/";
                for (auto& s : rig->shapes)
                    for (auto& n : s)
                        all += n + "/";
                all += bytesOf(rig->solve());
                for (auto& c : rig->clips) {
                    all += c.name + std::to_string(c.length) + std::to_string(c.byHand);
                    for (auto& t : c.tracks)
                        all += std::to_string(t.node) + std::to_string(int(t.part) * 4 + t.step * 2 + t.cubic) + std::to_string(t.shape) + bytesOf(t.times) + bytesOf(t.values);
                }
            }
        return all;
    };
    const auto plain = read();
    pictureFolder(store);
    CHECK(read() == plain && !fs::is_empty(store))
    // Other bytes with the same size and time: AQUA does not look into the file, so it cannot see them.
    auto hide = [&](const fs::path& f) {
        const auto time = fs::last_write_time(f);
        write(f, std::string(fs::file_size(f), 'x')), fs::last_write_time(f, time);
    };
    for (auto name : {"beacon.glb", "beacon.gltf", "walker.glb", "face.glb", "crystal.obj"})
        hide(root / name);
    CHECK(read() == plain)
    // Damaged and missing kept files, with the models as they were.
    for (auto name : {"beacon.glb", "beacon.gltf", "walker.glb", "face.glb", "crystal.obj"})
        fs::copy_file(assets / name, root / name, fs::copy_options::overwrite_existing);
    int which = 0;
    for (auto& e : fs::directory_iterator(store)) {
        auto bytes = readFile(e.path());
        which++ % 2 ? bytes.resize(bytes.size() / 2) : void(bytes[bytes.size() / 2] ^= 1);
        write(e.path(), bytes);
    }
    CHECK(read() == plain)
    // A changed file, one that moved, and clips beside a character.
    const auto before = readModel(file("crystal.obj"));
    write(root / "crystal.obj", "v 0 0 0\nv 1 0 0\nv 0 1 0\nf 1 2 3\n");
    CHECK(readModel(file("crystal.obj")).size() == 3 && before.size() > 3)
    fs::rename(root / "beacon.glb", root / "moved.glb"), releaseImports();
    CHECK(!readModel(file("moved.glb#mesh0.0")).empty() && rejects([&] { readModel(file("beacon.glb#mesh0.0")); }))
    const auto clips = Rig::load(file("walker.glb"))->clips.size();
    auto rig = Rig::load(file("walker.glb"));
    keepClip(file("walker.glb"), {"Mine", 1, {{0, rig->rest}}});
    CHECK(Rig::load(file("walker.glb"))->clips.size() == clips + 1)
    // Which files use another one. The level is not read again, but a change of its prefab counts.
    Level scene;
    scene.objects.resize(1), scene.objects[0].model = file("crystal.obj");
    scene.save(root / "a.level");
    using Files = std::vector<fs::path>;
    CHECK(findDependents(root, root / "crystal.obj") == Files{root / "a.level"})
    hide(root / "a.level");
    CHECK(findDependents(root, root / "crystal.obj") == Files{root / "a.level"})
    scene.objects[0].model = file("moved.glb#mesh0.0");
    scene.save(root / "a.level");
    CHECK(findDependents(root, root / "crystal.obj").empty() && findDependents(root, root / "moved.glb") == Files{root / "a.level"})
    pictureFolder({}), releaseImports();
    fs::remove_all(root);
}
static void packedLevel() { // It stands alone: its files move with it, and nothing points at where they came from.
    const auto base = freshFolder("pack-test"), from = base / "from";
    fs::create_directories(from / "one"), fs::create_directories(from / "two");
    write(from / "one/a.ppm", "one");
    write(from / "two/a.ppm", "two"); // The same name as another file.
    const float triangle[9]{0, 0, 0, 1, 0, 0, 0, 1, 0};
    write(from / "geometry.bin", {reinterpret_cast<const char*>(triangle), sizeof(triangle)});
    write(from / "part.gltf", R"({"asset":{"version":"2.0"},"buffers":[{"uri":"geometry.bin","byteLength":36}],"bufferViews":[{"buffer":0,"byteLength":36}],)"
                              R"("accessors":[{"bufferView":0,"componentType":5126,"count":3,"type":"VEC3","min":[0,0,0],"max":[1,1,0]}],)"
                              R"("meshes":[{"primitives":[{"attributes":{"POSITION":0}}]}],"nodes":[{"mesh":0}],"scenes":[{"nodes":[0]}],"scene":0})");
    Level level;
    level.objects.resize(3);
    level.objects[0].material.texture = (from / "one/a.ppm").string();
    auto& shared = level.objects[1];
    shared.material.texture = (from / "two/a.ppm").string(), shared.material.roughness = .25f, shared.materialFile = (from / "shared.material").string();
    saveMaterial(shared.material, shared.materialFile);
    level.objects[2].model = (from / "part.gltf").string() + "#mesh0.0";
    CHECK(packLevel(level, base / "to") == 3)
    fs::remove_all(from);
    fs::rename(base / "to", base / "moved");
    auto back = Level::load(base / "moved/game.level");
    CHECK(readFile(back.objects[0].material.texture) == "one" && readFile(back.objects[1].material.texture) == "two")
    CHECK(back.objects[1].materialFile.empty() && back.objects[1].material.roughness == .25f)
    CHECK(readModel(back.objects[2].model).size() == 3)
    const auto all = readText(base / "moved/game.level");
    CHECK(!all.empty() && all.find("from") == all.npos && all.find(":/") == all.npos && all.find(":\\") == all.npos)
    CHECK(rejects([&] { packLevel(level, base / "again"); })) // Its files are gone.
    releaseImports();
    fs::remove_all(base);
}
namespace engine { // Of internal.hpp.
void sealFile(const fs::path& file);
std::string sumOfBytes(const std::string& bytes);
} // namespace engine
static void packages() { // A prefab with a model, two pictures and a script goes to an empty project, gets a new version, and goes away.
    const auto root = fs::absolute(freshFolder("package-test")), file = root / "Oak Door.aqua-pack";
    const PackagePlaces a{root / "A", root / "A-scripts"}, b{root / "B", root / "B-scripts"};
    for (auto p : {"A/Assets/Models", "A/Assets/Textures", "A/Assets/Prefabs", "A-scripts", "B/Assets/Models", "B-scripts"})
        fs::create_directories(root / p);
    fs::copy_file(assets / "crystal.obj", a.project / "Assets/Models/door.obj");
    auto picture = [&](const PackagePlaces& to, const char* name, uint8_t red) { savePng({1, 1, {red, 0, 0, 255}}, to.project / "Assets/Textures" / name); };
    picture(a, "wood.png", 10), picture(a, "lock.png", 20), picture(a, "unused.png", 30);
    write(a.scripts / "PackageDoor.cpp", "#include \"PackageHelp.hpp\"\n// 1"), write(a.scripts / "PackageHelp.hpp", "// help"), write(a.scripts / "Another.cpp", "// no");
    Level level;
    Object door;
    door.name = "Door", door.model = (a.project / "Assets/Models/door.obj").string();
    door.material.texture = (a.project / "Assets/Textures/wood.png").string(), door.material.normal = (a.project / "Assets/Textures/lock.png").string();
    door.components = {{"PackageDoor", {}}};
    level.objects = {door};
    const auto prefab = a.project / "Assets/Prefabs/Door.prefab";
    savePrefab(level, 0, prefab);
    Package made{"Oak Door", "Maker", "A door"};
    made.files = gather(a, {prefab}, {});
    std::set<std::string> names;
    for (auto& f : made.files)
        names.insert(f.name);
    CHECK((names == std::set<std::string>{"Assets/Prefabs/Door.prefab", "Assets/Models/door.obj", "Assets/Textures/wood.png", "Assets/Textures/lock.png", "PackageDoor.cpp", "PackageHelp.hpp"}))
    exportPackage(a, made, file);
    auto read = readPackage(file);
    CHECK(read.name == "Oak Door" && read.maker == "Maker" && read.version == 1 && read.files.size() == 6 && read.scripts() == 2 && read.id() == "oak-door")
    for (auto& f : read.files)
        if (f.name == "PackageDoor.cpp")
            CHECK(readPackageFile(read, f).ends_with("// 1"))
    auto count = [&](const PackagePlaces& to, PackageChange::What what) {
        return std::ranges::count(comparePackage(readPackage(file), to), what, &PackageChange::what);
    };
    const Discard gone = [](const fs::path& p) { fs::remove(p); };
    CHECK(count(a, PackageChange::Same) == 6 && count(b, PackageChange::New) == 6)
    addPackage(read, b, {}, gone);
    fs::rename(a.project, root / "gone"); // Nothing in B can use the files of A.
    auto there = loadPrefab(b.project / "Assets/Prefabs/Door.prefab");
    CHECK(there.size() == 1 && there[0].components[0].type == "PackageDoor" && readModel(there[0].model).size() > 3)
    CHECK(readImage(there[0].material.texture).pixels[0] == 10 && readImage(there[0].material.normal).pixels[0] == 20)
    CHECK(assetId(b.project / "Assets/Models/door.obj") == assetId(root / "gone/Assets/Models/door.obj") && fs::exists(b.scripts / "PackageHelp.hpp"))
    fs::rename(root / "gone", a.project);

    // A new version: one picture is different. The user changed the other one, and moved the model.
    const auto wood = b.project / "Assets/Textures/wood.png", lock = b.project / "Assets/Textures/lock.png", moved = b.project / "Assets/Models/Doors/oak.obj";
    picture(b, "lock.png", 99), fs::create_directories(moved.parent_path()), moveAsset(b.project / "Assets/Models/door.obj", moved);
    picture(a, "wood.png", 11), picture(a, "lock.png", 21);
    made.version = 2, exportPackage(a, made, file);
    CHECK(count(b, PackageChange::Newer) == 1 && count(b, PackageChange::Changed) == 1 && count(b, PackageChange::Same) == 4)
    addPackage(readPackage(file), b, {}, gone);
    CHECK(readImage(wood.string()).pixels[0] == 11 && readImage(lock.string()).pixels[0] == 99 && fs::exists(moved) && !fs::exists(b.project / "Assets/Models/door.obj"))
    CHECK(packagesIn(b.project).size() == 1 && packagesIn(b.project)[0].version == 2 && count(b, PackageChange::Changed) == 1)
    addPackage(readPackage(file), b, {"Assets/Textures/lock.png"}, gone); // The user wants that of the package after all.
    CHECK(readImage(lock.string()).pixels[0] == 21 && count(b, PackageChange::Same) == 6)

    // A second package has the same script and picture. They stay until it goes too. A third is new, without the lock.
    const auto second = root / "Second.aqua-pack";
    Package other{"Second", "Maker"};
    other.files = gather(a, {a.project / "Assets/Textures/wood.png"}, {"PackageDoor"});
    CHECK(other.files.size() == 3)
    exportPackage(a, other, second), addPackage(readPackage(second), b, {}, gone);
    made.version = 3, std::erase_if(made.files, [](auto& f) { return f.name == "Assets/Textures/lock.png"; });
    const auto whole = readFile(file);
    { // A prefab in it uses that picture, so it cannot come in. Nothing changes.
        exportPackage(a, made, root / "part.aqua-pack");
        CHECK(rejects([&] { addPackage(readPackage(root / "part.aqua-pack"), b, {}, gone); }))
        CHECK(packagesIn(b.project)[0].version == 2 && fs::exists(lock) && !fs::exists(b.project / "Packages/.new"))
    }
    CHECK(removePackage(packagesIn(b.project)[0], b, true, gone).empty() && fs::exists(wood) && fs::exists(b.scripts / "PackageDoor.cpp") && !fs::exists(lock) && !fs::exists(moved))
    CHECK(removePackage(packagesIn(b.project)[0], b, true, gone).empty())
    size_t left = 0;
    for (auto& at : {b.project, b.scripts})
        for (auto& e : fs::recursive_directory_iterator(at))
            left += e.is_regular_file();
    CHECK(left == 0 && !fs::exists(b.project / "Packages") && !fs::exists(moved.parent_path()))

    // What was there before stays, and so does what the user changed.
    write(b.scripts / "PackageDoor.cpp", "// mine"), fs::copy_file(a.project / "Assets/Models/door.obj", b.project / "Assets/Models/door.obj");
    CHECK(count(b, PackageChange::Other) == 1 && count(b, PackageChange::Same) == 1)
    addPackage(readPackage(file), b, {}, gone);
    write(b.scripts / "PackageHelp.hpp", "// changed");
    CHECK((removePackage(packagesIn(b.project)[0], b, true, gone) == std::vector<std::string>{"PackageHelp.hpp"}))
    CHECK(readFile(b.scripts / "PackageDoor.cpp") == "// mine" && fs::exists(b.project / "Assets/Models/door.obj") && !fs::exists(wood))

    // Refused: damage, places outside, programs, and a level that points outside.
    auto broken = whole;
    broken[broken.size() / 2] ^= 1, writeFile(root / "broken.aqua-pack", broken);
    CHECK(rejects([&] { readPackage(root / "broken.aqua-pack"); }))
    writeFile(root / "short.aqua-pack", whole.substr(0, whole.size() - 9));
    CHECK(rejects([&] { readPackage(root / "short.aqua-pack"); }))
    auto forged = [&](const std::string& name, const std::string& bytes, const char* kind = "file") {
        const auto at = root / "forged";
        fs::remove_all(at), fs::create_directories(at / "files"), fs::create_directories(at / "scripts");
        write(at / "package.txt", "PACKAGE1 1\n\"Bad\"\n\"\"\n\"\"\n1\n" + std::string(kind) + " 1 - " + sumOfBytes(bytes) + " \"" + name + "\"\n");
        const auto to = at / (kind == std::string("file") ? "files" : "scripts") / (name.find(':') == name.npos && name[0] != '/' ? name : "in.txt");
        std::error_code none;
        fs::create_directories(to.parent_path(), none);
        if (std::ofstream out(to, std::ios::binary); out)
            out << bytes;
        writePack(at, root / "forged.aqua-pack"), sealFile(root / "forged.aqua-pack");
        const auto p = readPackage(root / "forged.aqua-pack");
        addPackage(p, b, {}, gone);
    };
    forged("Assets/good.txt", "good"); // Else the others would fail for another reason.
    CHECK(fs::exists(b.project / "Assets/good.txt"))
    for (auto name : {"../out.txt", "Assets/../../out.txt", "C:/out.txt", "/out.txt", "Assets/.. /out.txt", "Assets/NUL.txt", "Packages/bad.package", "Assets/a.exe", "Assets/a.cmd", "Assets/a.aqua", "Other.aqua-proj", "Assets/a.cpp"})
        CHECK(rejects([&] { forged(name, "bad"); }))
    CHECK(rejects([&] { forged("Bad.exe", "bad", "script"); }) && rejects([&] { forged("in/Bad.cpp", "bad", "script"); }))
    Level outside;
    outside.objects.resize(1), outside.objects[0].material.texture = (root / "secret.png").string();
    fs::create_directories(root / "B/Levels"), savePng({1, 1, {1, 2, 3, 255}}, root / "secret.png"), outside.save(root / "B/Levels/Out.level");
    CHECK(rejects([&] { forged("Levels/New.level", readFile(root / "B/Levels/Out.level")); }) && !fs::exists(b.project / "Levels/New.level"))
    CHECK(rejects([&] { gather(b, {root / "secret.png"}, {}); }) && rejects([&] { gather(b, {}, {"Missing"}); }))
    releaseImports();
    fs::remove_all(root);
}
static void projects() { // Templates, the project file and the recent list.
    const auto root = freshFolder("project-test"), folder = root / "My Game";
    auto game = createProject(folder, "My Game", true, assets);
    for (auto file : {"My Game.aqua-proj", "Assets/Models/crystal.obj.meta", "Assets/Textures/grid.ppm", "Assets/Materials/steel.material"})
        CHECK(fs::exists(folder / file))
    CHECK(assetId(folder / "Assets/Models/crystal.obj") == assetId(assets / "crystal.obj")) // IDs travel.
    // The copied prefab now points at the copied material in its own folder.
    CHECK(fs::path(loadPrefab(folder / "Assets/Prefabs/steel-crate.prefab")[0].materialFile).lexically_normal() ==
          (game.folder / "Assets/Materials/steel.material").lexically_normal())
    CHECK(assetFolder("a/b.GLB") == "Models" && assetFolder("x.png") == "Textures" && assetFolder("n.txt").empty())
    auto loaded = Project::load(folder);
    CHECK(loaded.name == "My Game" && loaded.folder == game.folder && loaded.level == "Levels/Main.level")
    auto scene = Level::load(loaded.folder / loaded.level);
    CHECK(scene.objects.size() == 10)
    for (auto& o : scene.objects) // Every file the start level uses is inside the project.
        if (!o.model.empty() && o.model[0] != '@')
            CHECK(fs::path(o.model.substr(0, o.model.find('#'))).lexically_normal().string().starts_with(game.folder.string()))
    { // The sizes of images go along, also into a game.
        auto ground = (game.folder / "Assets/Textures/grass-ground.png").string(), stone = (game.folder / "Assets/Models/stone.glb#image0").string();
        auto sizes = imageSizes(stone);
        CHECK(imageSizes(ground).size() == 6 && sizes.size() == 6 && sizes.begin()->first == 64 && sizes.rbegin()->first == 4096)
        CHECK(readImage(sizes.at(128)).width == 128 && imageSizes("").empty() && imageSizes("@normal").empty() && imageSizes(ground + ".none").empty())
        Level one;
        one.objects.resize(1);
        one.objects[0].material.texture = ground;
        packLevels({{"game.level", one}}, root / "sizes");
        writePack(root / "sizes", root / "sizes.pack");
        openPack(root / "sizes.pack", root / "packed");
        for (auto place : {"sizes", "packed"})
            CHECK(imageSizes(Level::load(root / place / "game.level").objects[0].material.texture).size() == 6)
    }
    auto empty = createProject(root / "Blank", "Blank", false, assets);
    CHECK(Level::load(empty.folder / empty.level).objects.empty() && fs::is_empty(empty.folder / "Assets/Models") &&
          fs::is_directory(empty.folder / "Assets/Prefabs"))
    CHECK(rejects([&] { createProject(folder, "Again", false, assets); })) // Folder not empty.
    CHECK(rejects([&] { createProject(root / "Bad", "a/b", false, assets); }))
    CHECK(rejects([&] { Project::load(root); }))
    CHECK(Project::load(game.file).folder == game.folder && loaded.file == game.file)
    { // A save that fails keeps the old file. A folder in the way stands for a full disk.
        const auto part = game.file.string() + ".tmp";
        auto project = loaded;
        fs::create_directory(part);
        project.level = "Levels/Other.level";
        CHECK(rejects([&] { project.save(); }) && Project::load(folder).level == loaded.level)
        fs::remove(part);
        loaded.save();
        CHECK(!fs::exists(part) && Project::load(folder).level == loaded.level)
    }
    { // A project from before .aqua-proj opens, and saving renames its file.
        fs::rename(empty.file, root / "Blank/project.engine");
        auto old = Project::load(root / "Blank");
        CHECK(old.name == "Blank" && old.file.filename() == "project.engine")
        old.save();
        CHECK(!fs::exists(root / "Blank/project.engine") && projectFile(root / "Blank") == empty.file && Project::load(empty.file).name == "Blank")
    }
    { // A template is a copy, and so is a project that begins with it. Each has its own files.
        auto project = loaded;
        project.version = "1.2 \"beta\"", project.mods = true, project.first = {{"full", 1.f}, {"graphics.air", 0.f}};
        project.save();
        write(folder / "Levels/Main.level.autosave", "lost"), write(folder / "Exports/My Game/data.pack", "game"), write(folder / ".git/HEAD", "ref");
        copyProject(Project::load(folder), root / "Template", "Template");
        const auto made = Project::load(copyProject(Project::load(root / "Template"), root / "Made", "Made").folder);
        CHECK(made.name == "Made" && made.version == project.version && made.mods && made.first == project.first && made.file.filename() == "Made.aqua-proj")
        CHECK(!fs::exists(made.folder / "Levels/Main.level.autosave") && !fs::exists(made.folder / "Exports") && !fs::exists(made.folder / ".git") && !fs::exists(made.folder / "Template.aqua-proj"))
        const auto copied = Level::load(made.folder / made.level);
        CHECK(copied.objects.size() == 10)
        for (auto& o : copied.objects)
            if (!o.model.empty() && o.model[0] != '@')
                CHECK(fs::path(o.model.substr(0, o.model.find('#'))).lexically_normal().string().starts_with(made.folder.string()))
        CHECK(rejects([&] { copyProject(made, folder, "Again"); }) && fs::exists(folder / "Levels/Main.level")) // Not over another project,
        CHECK(rejects([&] { copyProject(made, made.folder / "Copy", "Copy"); }) && !fs::exists(made.folder / "Copy")) // nor in itself.
        project.version = std::string(25, '1');
        CHECK(rejects([&] { project.save(); }))
        for (auto wrong : {"first full", "first full x", "version", "colour 1"}) {
            write(root / "Wrong/a.aqua-proj", std::string("PROJECT1 \"a\" \"a.level\" ") + wrong);
            CHECK(rejects([&] { Project::load(root / "Wrong"); }))
        }
    }
    write(empty.file, "PROJECT1 \"Blank\" \"../outside.level\"");
    CHECK(rejects([&] { Project::load(root / "Blank"); }))
    auto launch = [&](const char* text) {
        std::ofstream(root / "a.aqua") << text;
        return Launch::load(root / "a.aqua");
    };
    auto play = launch("AQUA1\nproject \"Sub\\My Game\"\nplay\n");
    CHECK(play.play && play.project == root / "Sub/My Game" && play.game.empty())
    auto level = launch("AQUA1\nopen \"../x.level\"\ncommands \"c.txt\"");
    CHECK(level.open == (root / "../x.level").lexically_normal() && level.commands == root / "c.txt" && !level.play)
    CHECK(launch("AQUA1\ngame \"example-01-cubes\"").game == "example-01-cubes")
    for (auto bad : {"", "AQUA1", "AQUA2\ngame \"A\"", "AQUA1\ngame", "AQUA1\ngame \"../../cmd\"", "AQUA1\ngame \"C:\\cmd\"", "AQUA1\nplay",
                     "AQUA1\nrun \"x\"", "AQUA1\ngame \"A\" open \"x\"", "AQUA1\nopen \"x\" play"})
        CHECK(rejects([&] { launch(bad); }))
    auto list = touchRecent({}, game);
    list = touchRecent(list, empty);
    list = touchRecent(list, game); // Moves to the front, no duplicate.
    writeRecent(root / "hub/Projects.txt", list);
    auto back = readRecent(root / "hub/Projects.txt");
    CHECK(back.size() == 2 && back[0].name == "My Game" && back[0].folder == game.folder && back[1].name == "Blank" &&
          back[0].opened > 1700000000)
    CHECK(readRecent(root / "missing.txt").empty())
    fs::remove_all(root);
}
static void character() { // Falls to the floor, climbs a step, stops at a wall, loses a floor that is switched off.
    Level l;
    l.objects = {floorOf(20), thing("Step", {0, .15f, 4}, {4, .3f, 4}, Body::Fixed), thing("Wall", {0, 2, 8}, {10, 4, 1}, Body::Fixed)};
    Physics physics(l);
    Character c(physics, {0, 1, 0});
    auto ahead = [&](float speed, int ticks) {
        for (int i = 0; i < ticks; i++) {
            c.move({0, c.grounded() ? 0.f : -4, speed}, 1.f / 60);
            physics.step(1.f / 60);
        }
    };
    ahead(0, 60);
    CHECK(c.grounded() && c.floor() == 0u && near(c.feet().y, 0, .05f))
    ahead(3, 60);
    CHECK(c.floor() == 1u && near(c.feet().y, .3f, .05f))
    ahead(3, 180);
    CHECK(c.feet().z > 7 && c.feet().z < 7.25f && c.feet().y < .1f)
    physics.enable(2, false);
    ahead(3, 60);
    CHECK(c.feet().z > 9)
    physics.enable(0, false);
    ahead(0, 60);
    CHECK(!c.grounded() && c.feet().y < -2)
    physics.place(1, {50, 0, 0});
    CHECK(physics.raycast({50, 5, 0}, {0, -1, 0}, 10)->object == 1u)
    // A jump under a low roof falls at once. Without a roof it goes higher.
    for (bool open : {false, true}) {
        Level room;
        room.objects = {floorOf(20), floorOf(20)};
        room.objects[1].transform.position.y = open ? 50.f : 2.5f;
        Physics world(room);
        Character who(world, {0, .02f, 0});
        Vec3 v{};
        int air = 0;
        float top = 0;
        for (int i = 0; i < 90; i++) {
            v = walk(who, v, {}, i == 20, 1 / 60.f);
            world.step(1 / 60.f);
            top = std::max(top, who.feet().y);
            air += i > 20 && who.feet().y > .05f;
        }
        CHECK(open ? air > 30 && top > .9f : air < 15 && top > .15f && top < .3f)
    }
}
static void animation() {
    Skeleton s{{{"hip", -1, {0, 1, 0}}, {"l_knee", 0, {0, -.5f, 0}}, {"l_foot", 1, {0, -.5f, 0}}}};
    auto clips = Clip::parse("clip swing 2 loop\nkey 0\nhip 0 0 0\nkey 1\nhip 90 0 0\nclip once 1\nkey 0\nroot 0 0 0\nkey 1\nroot 0 2 0\n");
    CHECK(clips.size() == 2)
    auto w = solve(s, clips["swing"].sample(s, 1));
    CHECK(near(w.points[2], {0, 1, -1}, 1e-3f)) // A quarter turn swings the leg back.
    CHECK(near(solve(s, clips["swing"].sample(s, 3)).points[2], w.points[2], 1e-3f))
    CHECK(near(clips["once"].sample(s, 9).root.y, 2, 1e-4f) && near(clips["once"].sample(s, .5f).root.y, 1, 1e-3f))
    Pose p = Pose::rest(s);
    const Quat turned = Quat::euler({0, 40, 0});
    reach(s, p, {3, 0, 0}, turned, 2, {3.2f, .4f, .3f}, {0, 0, 1});
    w = solve(s, p, {3, 0, 0}, turned);
    CHECK(near(w.points[2], {3.2f, .4f, .3f}, 2e-3f) && w.points[1].z > .1f)
    Skin skin{{LitVertex{{0, 0, 0}, {0, 0, 1}}}, {{2, 0, 0, 0}}, {{1, 0, 0, 0}}};
    std::vector<LitVertex> out;
    deform(skin, solve(s, Pose::rest(s)), w, out);
    CHECK(near(out[0].pos, w.points[2], 1e-4f))
    auto mirrored = Clip::parse("clip walk 1 loop mirror\nkey 0\nl_knee 40 5 0\n")["walk"];
    CHECK(mirrored.tracks.at("r_knee")[0].time == .5f && mirrored.tracks.at("r_knee")[0].value.y == -5)
    CHECK(rejects([] { Clip::parse("clip a 1\nkey 2\n"); }) && rejects([] { Clip::parse("clip a 1\n"); }))
}
static void morphs() { // Morph targets, in a file without bones. The file has them in full, sparse and empty.
    auto file = (assets / "face.glb").string();
    Level level;
    level.objects = importGltf(file);
    CHECK(level.objects.size() == 5 && level.objects[0].components.size() == 1 && level.objects[4].model.ends_with("face.glb#pose0.2"))
    auto rig = Rig::load(file);
    CHECK(rig->shapes.at(0) == std::vector<std::string>({"smile", "open", "blink"}) && rig->has("blink") && !rig->has("frown") && rig->find("talk")->length == 3)
    std::vector<Rig::Node> now;
    rig->solve({{{"talk", 1, 0, true, 2.45f, 1}}}, &now);
    CHECK(near(now[0].shapes[2], .5f, 1e-4f) && now[0].shapes[0] == 0)
    auto height = [&](int part, std::vector<float> shapes, bool facing = false) { // Between the lowest and the highest corner.
        std::vector<LitVertex> out;
        deform(RigSkin::load(level.objects[part].model), rig->solve(), out, shapes);
        for (auto& v : out)
            CHECK(near(length(v.normal), 1, 1e-4f) && (!facing || std::abs(v.normal.y) > .5f || v.pos.z > -.2f || near(v.pos.y, .365f, .003f)))
        const auto [low, high] = bounds(out);
        return high.y - low.y;
    };
    CHECK(near(height(3, {0, 0, 0}), .068f, 1e-4f) && near(height(3, {0, 0, 1}, true), .00816f, 1e-4f) && near(height(3, {1, 1, 0}), .068f, 1e-4f))
    CHECK(near(height(4, {0, 0, 0}), .024f, 1e-4f) && near(height(4, {0, 1, 0}), .078f, 1e-4f) && height(4, {1, 0, 0}) > .05f)
    CHECK(near(height(2, {0, 0, 0}), .6f, 1e-4f) && near(height(2, {0, 1, 0}), .63f, 1e-4f) && near(height(2, {0, .5f, 0}), .615f, 1e-4f))
    // The component goes over the clip and comes back.
    level.objects[0].components = {{"Animate", {}}, {"Shape", {{"channel", 3}, {"fade", .5f}}, "", "smile"}, {"Shape", {{"value", .3f}}, "", "blink"}, {"Shape", {}, "", "frown"}};
    Physics physics(level);
    Components parts(level, physics);
    CHECK(parts.running() == 3) // There is no frown.
    run(parts, 1);
    auto& shapes = parts.motions().at(0).shapes;
    CHECK(!shapes.contains("smile") && shapes.at("blink").value == .3f && shapes.at("blink").weight == 1 && parts.motions().at(0).moves())
    parts.send(3, true);
    run(parts, 15);
    CHECK(near(shapes.at("smile").weight, .5f, .01f))
    run(parts, 20);
    CHECK(shapes.at("smile").weight == 1)
    parts.send(3, false);
    run(parts, 40);
    CHECK(!shapes.contains("smile") && rejects([&] { parts.shape(0, "frown", 1); }))
}
static Level walker(std::vector<Component> parts) { // The character of walker.glb with these components, on a floor.
    Level l;
    l.objects = importGltf((assets / "walker.glb").string());
    l.objects[0].transform = {}, l.objects[0].components = std::move(parts);
    l.objects.push_back(floorOf(60));
    return l;
}
static Vec3 nearest(Vec3 p, Vec3 a, Vec3 b, Vec3 c) { // On a triangle. Ericson: closest point.
    const Vec3 ab = b - a, ac = c - a, ap = p - a, bp = p - b, cp = p - c;
    const float d1 = dot(ab, ap), d2 = dot(ac, ap), d3 = dot(ab, bp), d4 = dot(ac, bp), d5 = dot(ab, cp), d6 = dot(ac, cp);
    const float vc = d1 * d4 - d3 * d2, vb = d5 * d2 - d1 * d6, va = d3 * d6 - d5 * d4;
    if (d1 <= 0 && d2 <= 0) return a;
    if (d3 >= 0 && d4 <= d3) return b;
    if (vc <= 0 && d1 >= 0 && d3 <= 0) return a + ab * (d1 / (d1 - d3));
    if (d6 >= 0 && d5 <= d6) return c;
    if (vb <= 0 && d2 >= 0 && d6 <= 0) return a + ac * (d2 / (d2 - d6));
    if (va <= 0 && d4 - d3 >= 0 && d5 - d6 >= 0) return b + (c - b) * ((d4 - d3) / ((d4 - d3) + (d5 - d6)));
    const float n = 1 / (va + vb + vc);
    return a + ab * (vb * n) + ac * (vc * n);
}
static void effects(const std::filesystem::path& assets) {
    using Born = Effect::Born;
    constexpr Matrix still{{1, 0, 0, 0, 0, 1, 0, 0, 0, 0, 1, 0, 0, 0, 0, 1}};
    auto close = [](float a, float b) { return near(a, b, 1e-3f); };
    using Kind = Effect::Kind;
    const float slope = 2;
    const Curve curve{{{0, 0}, {.5f, 1, slope}, {1, 0}}}; // Straight at its ends, with a handle in the middle.
    CHECK(curve.at(-1) == 0 && curve.at(0) == 0 && curve.at(.5f) == 1 && curve.at(1) == 0 && curve.at(2) == 0 && close(curve.at(.25f), .5f))
    CHECK(close(curve.at(.75f), .5f + .5f * (slope - -2) / 8)) // Hermite: the slopes at both sides move the middle.
    const Curve line{{{0, 2}, {1, 4}}}, flat{{{.5f, 3}}};
    CHECK(close(line.at(.25f), 2.5f) && flat.at(0) == 3)
    Effect e;
    e.seconds = 1;
    auto add = [&](const char* name, Born born, int parent) -> Effect::Part& {
        auto& p = e.parts.emplace_back();
        p.name = name, p.born = born, p.parent = parent, p.rate = 0, p.vary = 0;
        return p;
    };
    auto& balls = add("Balls", Born::Effect, -1);
    balls.burst = 10, balls.life = 1, balls.speed = 0, balls.gravity = 10, balls.solid = 1, balls.bounce = 0, balls.start = Effect::Start::Box, balls.wide = 4, balls.high = 0, balls.deep = 4;
    balls.size = 2, balls.sizes = curve, balls.colors = {{0, {1, 0, 0}}, {1, {0, 0, 1}}};
    auto& late = add("Late", Born::Effect, -1);
    late.delay = .5f, late.rate = 20, late.seconds = .25f, late.life = .3f;
    auto& tail = add("Tail", Born::Way, 0);
    tail.rate = 10, tail.life = .2f, tail.speed = 0;
    auto& dust = add("Dust", Born::Hit, 0);
    dust.burst = 3, dust.life = .1f, dust.cone = 0, dust.speed = 1;
    auto& last = add("Last", Born::End, 0);
    last.burst = 2, last.life = .3f;
    auto& more = add("More", Born::Birth, 4);
    more.burst = 2, more.life = .1f;
    auto& lamp = add("Lamp", Born::Effect, -1);
    lamp.kind = Kind::Light, lamp.burst = 1, lamp.life = .5f, lamp.speed = 0, lamp.bright = 8, lamp.opacities = {{{0, 1}, {1, 0}}};
    auto& bang = add("Bang", Born::Hit, 0);
    bang.kind = Kind::Sound, bang.burst = 1, bang.file = "@Click", bang.reach = 20;
    CHECK(Effect::parse(e.text(), "again") == e && close(e.length(), 1.4f))
    const Emitter::Wall ground = [](Vec3 from, Vec3 way, float far) -> std::optional<std::pair<Vec3, Vec3>> { // 45 cm below: hit after .3 s.
        const float down = way.y < 0 ? (-.45f - from.y) * length(way) / way.y : -1;
        return down >= -.05f && down <= far ? std::optional(std::pair{Vec3{from.x, -.45f, from.z}, Vec3{0, 1, 0}}) : std::nullopt;
    };
    const auto shared = std::make_shared<const Effect>(e);
    auto play = [&](unsigned seed, float until, size_t* sounds = nullptr) {
        EffectPlayer player(shared, seed);
        for (int k = 0; k < int(std::lround(until * 120)); k++) {
            player.step(1 / 120.f, still, true, ground);
            if (sounds)
                *sounds += player.noises.size();
        }
        return player;
    };
    auto counts = [&](float until) {
        auto player = play(1, until);
        std::vector<size_t> out;
        for (size_t k = 0; k < e.parts.size() - 1; k++)
            out.push_back(player.count(k));
        return out;
    };
    using Counts = std::vector<size_t>;
    CHECK(counts(.05f) == Counts({10, 0, 0, 0, 0, 0, 1}))
    CHECK(counts(.27f) == Counts({10, 0, 20, 0, 0, 0, 1})) // Two tails of each: at .1 and .2 s.
    CHECK(counts(.35f) == Counts({10, 0, 20, 30, 0, 0, 1}))
    CHECK(counts(.68f)[1] == 3 && counts(.68f)[6] == 0 && counts(.78f)[1] == 5 && counts(.88f)[1] == 4)
    CHECK(counts(1.05f) == Counts({0, 0, 10, 0, 20, 40, 0})) // Those of the end make more when they are born.
    CHECK(counts(1.25f) == Counts({0, 0, 0, 0, 20, 0, 0}) && !play(1, 1.25f).done() && play(1, 1.4f).done())
    size_t clicks = 0;
    play(1, 1, &clicks);
    CHECK(clicks == 10)
    auto drawn = [&](unsigned seed) {
        std::vector<Particles> out;
        auto player = play(seed, .25f);
        player.particles(out);
        std::vector<Light> lights;
        player.lights(lights);
        const float t = (30 - 1) / 120.f; // They were born at the end of the first step.
        CHECK(lights.size() == 1 && close(lights[0].intensity, 8 * (1 - t * 2)))
        CHECK(close(out.at(0).all.at(0).size, 2 * curve.at(t)) && close(out[0].all[0].color.r, 1 - t) && close(out[0].all[0].color.b, t))
        return out[0].all[0].position;
    };
    CHECK(drawn(1) == drawn(1) && !(drawn(1) == drawn(2)))
    auto refused = [&](auto change) {
        auto other = e;
        change(other);
        try {
            other.check();
        } catch (const std::exception&) {
            return true;
        }
        return false;
    };
    CHECK(refused([](auto& e) { e.parts[2].parent = 2; }) && refused([](auto& e) { e.parts[0].parent = 4, e.parts[0].born = Born::End; }) && refused([](auto& e) { e.parts[0].rate = 1e9f; }))
    CHECK(refused([](auto& e) { e.parts[0].sizes.points = {}; }) && refused([](auto& e) { e.parts[0].sizes.points[1].at = 0; }) && !refused([](auto&) {}))
    auto less = e;
    less.remove(0);
    CHECK(less.parts.size() == 2 && less.parts[0].name == "Late" && less.parts[1].name == "Lamp")
    auto fast = e; // It must not run away.
    fast.parts = {fast.parts[0], fast.parts[2], fast.parts[2]};
    fast.parts[0].burst = 5000, fast.parts[0].most = 5000, fast.parts[1].parent = 0, fast.parts[1].rate = 5000, fast.parts[1].life = 2, fast.parts[2].parent = 1, fast.parts[2].rate = 5000;
    EffectPlayer full(std::make_shared<const Effect>(fast));
    for (int k = 0; k < 10; k++)
        full.step(1 / 120.f, still);
    CHECK(full.count(0) == 5000 && full.count(1) == 500 && full.count(2) == 500)
    // The surface of a cube, twice as high as wide.
    Effect skin;
    skin.parts = {{.start = Effect::Start::Model, .rate = 0, .burst = 400, .cone = 0, .vary = 0}};
    EffectPlayer cube(std::make_shared<const Effect>(skin), 3, 1, "@box");
    auto tall = still;
    tall.m[5] = 2;
    cube.step(1 / 120.f, tall);
    std::vector<Particles> out;
    cube.particles(out);
    for (auto& p : out.at(0).all) {
        const float x = std::abs(p.position.x), y = std::abs(p.position.y), z = std::abs(p.position.z);
        CHECK(close(std::max({x * 2, y, z * 2}), 1) && close(length(p.velocity), 1) && dot(p.velocity, p.position) > 0)
    }
    // The files stay with it when it is saved, and go along into a game.
    namespace fs = std::filesystem;
    const auto folder = fs::absolute("effects");
    fs::remove_all(folder);
    fs::create_directories(folder / "Sounds");
    fs::copy_file(assets / "knock.wav", folder / "Sounds/knock.wav");
    savePng(puffs(), folder / "puff.png");
    e.parts[0].file = (folder / "puff.png").string(), e.parts.back().file = (folder / "Sounds" / "knock.wav").string();
    e.save(folder / "Bang.effect");
    CHECK(readFile(folder / "Bang.effect").find("\"Sounds/knock.wav\"") != std::string::npos && Effect::load(folder / "Bang.effect") == e)
    CHECK(assetDependencies(folder / "Bang.effect").size() == 2)
    moveAsset(folder / "puff.png", folder / "Sounds/puff.png");
    CHECK(fs::path(Effect::load(folder / "Bang.effect").parts[0].file) == folder / "Sounds" / "puff.png")
    Level level;
    level.objects = {{.name = "Spot", .model = "", .components = {{"Effect", {{"start", 0}}, {}}}}, {.name = "Fire", .model = "", .components = {{"Effect", {}, {}}}}};
    level.objects[0].components[0].file = (folder / "Bang.effect").string(), level.objects[1].components[0].file = "@Fire";
    packLevel(level, folder / "Out");
    const auto game = Level::load(folder / "Out/game.level");
    const auto packed = Effect::load(game.objects[0].components[0].file);
    CHECK(fs::exists(packed.parts[0].file) && fs::path(packed.parts[0].file).generic_string().find("/Out/") != std::string::npos && fs::exists(packed.parts.back().file))
    // A book is a text, and names its pictures.
    std::ofstream(folder / "Papers.book") << "paper Map\npicture Sounds/puff.png\nwords A map\nspot Plot = 10 10 20 20\n";
    CHECK(assetDependencies(folder / "Papers.book") == std::vector<fs::path>{folder / "Sounds" / "puff.png"})
    Level reading;
    reading.objects = {{.name = "Book", .model = "", .components = {{"NotebookComponent", {}, {}}}}};
    reading.objects[0].components[0].file = (folder / "Papers.book").string();
    packLevel(reading, folder / "Read");
    const auto book = Book::load(Level::load(folder / "Read/game.level").objects[0].components[0].file);
    CHECK(fs::exists(book.items.at(0).picture) && book.items[0].picture.find("/Read/") != std::string::npos && book.items[0].words == "A map" && book.items[0].spots.size() == 1)
    CHECK(game.objects[1].components[0].file == "@Fire" && loadSounds(game).contains(packed.parts.back().file))
    // In a level: by its component, and from a script.
    auto playing = game;
    Physics physics(playing);
    Components parts(playing, physics);
    auto steps = [&](float seconds) {
        for (int k = 0; k < int(std::lround(seconds * 120)); k++)
            parts.step(1 / 120.f);
    };
    steps(.5f);
    CHECK(parts.particles().size() == 3 && !parts.lamps(playing.matrices()).empty()) // The fire. The other one waits for a script.
    parts.show(1, false);
    CHECK(parts.particles().empty() && parts.lamps(playing.matrices()).empty())
    parts.sounds();
    parts.effect("Boom", {0, 5, 0});
    parts.effect("Bang", {0, 9, 0});
    steps(.05f);
    CHECK(parts.particles().size() >= 6 && parts.lamps(playing.matrices()).size() == 2)
    const auto heard = parts.sounds();
    CHECK(heard.size() == 1 && heard[0].file == "@Explosion" && heard[0].at == Vec3(0, 5, 0) && heard[0].reach == 80)
    steps(8);
    CHECK(parts.particles().empty())
    bool said = false;
    try {
        parts.effect("Nothing", {});
    } catch (const std::invalid_argument&) {
        said = true;
    }
    CHECK(said)
    for (auto& name : Effect::ready()) {
        const auto ready = std::make_shared<const Effect>(Effect::of("@" + name));
        EffectPlayer player(ready);
        size_t most = 0;
        for (int k = 0; k < 240; k++) {
            player.step(1 / 120.f, still, true, ground);
            size_t all = 0;
            for (size_t i = 0; i < ready->parts.size(); i++)
                all += player.count(i);
            most = std::max(most, all);
        }
        CHECK(most > 20 && most < 2500)
    }
    fs::remove_all(folder);
}
static void clipsByHand() { // Poses for a character, pulled at its hand, and clips from them.
    const auto root = freshFolder("poses-test");
    const auto file = (root / "walker.glb").string();
    fs::copy_file(assets / "walker.glb", file);
    const auto rig = Rig::load(file);
    auto node = [&](const std::string& name) { return size_t(std::ranges::find(rig->names, name) - rig->names.begin()); };
    auto place = [](const Matrix& m) { return Vec3{m.m[12], m.m[13], m.m[14]}; };
    auto apart = [&](const std::vector<Rig::Node>& a, const std::vector<Rig::Node>& b) {
        const auto x = rig->place(a), y = rig->place(b);
        float most = 0;
        for (size_t i = 0; i < x.size(); i++)
            for (int k = 0; k < 16; k++)
                most = std::max(most, std::abs(x[i].m[k] - y[i].m[k]));
        return most;
    };
    CHECK(apart(rig->back(rig->place(rig->rest), rig->rest), rig->rest) < 1e-4f)
    const auto pairs = rig->pairs();
    CHECK(pairs[node("l_arm")] == node("r_arm") && pairs[node("r_foot")] == node("l_foot") && pairs[node("spine")] == node("spine"))
    auto strange = *rig;
    for (size_t i = 0; i < strange.names.size(); i++)
        strange.names[i] = "thing" + std::to_string(i);
    CHECK(strange.pairs() == pairs) // By their places.
    CHECK(pullOf(*rig, pairs, node("hips")) == Pull::Move && pullOf(*rig, pairs, node("l_foot")) == Pull::Bend && pullOf(*rig, pairs, node("l_shin")) == Pull::Turn && pullOf(*rig, pairs, node("spine")) == Pull::None)
    // The end of the arm at a point, and only the arm goes there.
    const auto ends = boneEnds(*rig, {RigSkin::load(file + "#pose1.0"), RigSkin::load(file + "#pose1.1")});
    const auto end = ends.at(node("r_fore"));
    auto tip = [&](const std::vector<Matrix>& m) { return place(m[node("r_fore")]) + Vec3{end.x * m[node("r_fore")].m[0] + end.y * m[node("r_fore")].m[4] + end.z * m[node("r_fore")].m[8], end.x * m[node("r_fore")].m[1] + end.y * m[node("r_fore")].m[5] + end.z * m[node("r_fore")].m[9], end.x * m[node("r_fore")].m[2] + end.y * m[node("r_fore")].m[6] + end.z * m[node("r_fore")].m[10]}; };
    const auto still = rig->place(rig->rest);
    CHECK(near(length(tip(still) - place(still[node("r_fore")])), .34f, .03f))
    const auto shoulder = place(still[node("r_arm")]);
    for (Vec3 to : {Vec3{.1f, .3f, -.2f}, Vec3{-.2f, .1f, -.3f}, Vec3{0, -.35f, .1f}}) {
        auto posed = still;
        pullBone(*rig, pairs, posed, node("r_fore"), shoulder + to, &end);
        CHECK(length(tip(posed) - shoulder - to) < .01f && length(place(posed[node("l_fore")]) - place(still[node("l_fore")])) < 1e-5f)
        const auto again = rig->place(rig->back(posed, rig->rest)); // As the file keeps it.
        CHECK(length(tip(again) - shoulder - to) < .01f)
    }
    { // The hips go down and the feet stay. A foot goes to its point and keeps its direction.
        auto posed = still;
        pullBone(*rig, pairs, posed, node("hips"), place(still[node("hips")]) + Vec3{0, -.2f, 0});
        CHECK(near(place(posed[node("head")]).y, place(still[node("head")]).y - .2f, .001f) && length(place(posed[node("l_foot")]) - place(still[node("l_foot")])) < .005f)
        pullBone(*rig, pairs, posed, node("l_foot"), place(still[node("l_foot")]) + Vec3{0, .2f, -.1f});
        CHECK(length(place(posed[node("l_foot")]) - place(still[node("l_foot")]) - Vec3{0, .2f, -.1f}) < .01f && near(posed[node("l_foot")].m[5], still[node("l_foot")].m[5], .001f))
    }
    // Three poses. The mirror of the mirror is the pose, and the hand is on the other side.
    auto raised = still;
    pullBone(*rig, pairs, raised, node("r_fore"), shoulder + Vec3{-.1f, .4f, 0}, &end);
    swing(*rig, raised, node("spine"), Quat::axis({0, 0, 1}, .2f));
    const auto up = rig->back(raised, rig->rest), other = rig->mirrored(up);
    CHECK(apart(rig->mirrored(other), up) < 2e-4f)
    for (auto name : {"r_fore", "l_fore", "head", "l_foot"}) {
        const auto a = place(rig->place(up)[node(name)]), b = place(rig->place(other)[pairs[node(name)]]);
        CHECK(length(Vec3{-a.x, a.y, a.z} - b) < .002f)
    }
    PoseClip hello{"hello", 1.5f, {{0, rig->rest}}};
    CHECK(hello.set(1.5f, rig->rest) == 1 && hello.set(.5f, other) == 1 && hello.set(.502f, up) == 1 && hello.set(1, up) == 2 && hello.keys.size() == 4)
    CHECK(apart(hello.at(*rig, .5f), up) < 1e-4f && apart(hello.at(*rig, .75f), up) < 1e-4f && apart(hello.at(*rig, 0), rig->rest) < 1e-4f) // Between equal poses nothing moves.
    keepClip(file, hello);
    auto loaded = Rig::load(file);
    CHECK(loaded->clips.size() == 5 && loaded->find("hello")->byHand && !loaded->find("walk")->byHand)
    const auto again = PoseClip::of(*loaded, *loaded->find("hello"));
    CHECK(again.keys.size() == 4 && again.length == 1.5f)
    for (float t : {0.f, .3f, .5f, .8f, 1.2f, 1.5f})
        CHECK(apart(again.at(*rig, t), hello.at(*rig, t)) < 1e-4f)
    // The same pose in play. Another name, a name of the model, and gone again.
    CHECK(apart(rig->back(loaded->solve({{{"hello", 1, 0, true, .3f, 1}}}), rig->rest), hello.at(*rig, .3f)) < 1e-3f)
    hello.name = "salute";
    keepClip(file, hello, "hello");
    CHECK(Rig::load(file)->clips.size() == 5 && Rig::load(file)->find("salute"))
    hello.name = "walk";
    CHECK(rejects([&] { keepClip(file, hello, "salute"); }) && rejects([&] { dropClip(file, "walk"); }))
    hello.name = "still", hello.keys = {{0, rig->rest}, {1, rig->rest}};
    keepClip(file, hello);
    CHECK(PoseClip::of(*rig, *Rig::load(file)->find("still")).keys.size() == 2)
    // A clip of the model with fewer keys: each bone and the end of the arm within 1 cm, also between the keys.
    for (auto name : {"walk", "wave", "idle"}) {
        const auto& from = *rig->find(name);
        auto made = PoseClip::of(*rig, from);
        size_t most = 0;
        for (auto& t : from.tracks)
            most = std::max(most, t.times.size());
        made.name = std::string(name) + "_hand";
        keepClip(file, made);
        const auto kept = Rig::load(file);
        float off = 0;
        for (int k = 0; k <= 200; k++) {
            const float t = from.length * float(k) / 200;
            const auto a = rig->solve({{{name, 1, 0, false, t, 1}}}), b = kept->solve({{{made.name, 1, 0, false, t, 1}}});
            for (size_t i = 0; i < a.size(); i++)
                off = std::max(off, length(place(a[i]) - place(b[i])));
            off = std::max(off, length(tip(a) - tip(b)));
        }
        std::cout << name << ": " << most << " keys to " << made.keys.size() << ", " << off * 100 << " cm off\n";
        CHECK(off < .01f && made.keys.size() <= most)
    }
    dropClip(file, "salute"), dropClip(file, "still"), dropClip(file, "walk_hand"), dropClip(file, "wave_hand"), dropClip(file, "idle_hand");
    CHECK(!fs::exists(Rig::borrowedFile(file)))
    fs::remove_all(root);
}
static void rigs() { // A character from a glTF file.
    auto file = (assets / "walker.glb").string();
    Level level;
    level.objects = importGltf(file);
    CHECK(level.objects.size() == 4 && level.objects[0].name == "walker" && level.objects[0].components.size() == 1 && level.objects[0].model.empty())
    CHECK(level.objects[2].model.ends_with("walker.glb#pose1.0") && level.objects[3].model.ends_with("#pose1.1") && level.objects[3].material.color.r == .75f)
    auto rig = Rig::load(file);
    CHECK(rig->clips.size() == 4 && rig->clips[0].name == "idle" && rig->find("walk") && rig->find("walk")->length == 1 && !rig->find("run"))
    RigSkin skins[]{RigSkin::load(level.objects[2].model), RigSkin::load(level.objects[3].model)};
    auto posed = [&](const Motion& m) {
        std::vector<LitVertex> all, one;
        for (auto& s : skins)
            deform(s, rig->solve(m), one), all.insert(all.end(), one.begin(), one.end());
        return all;
    };
    // Lowest corner, highest corner and mean from Blender 5.1's import of the same file, in glTF's space.
    struct {
        const char* clip;
        float time;
        Vec3 low, high, mean;
    } blender[]{{"idle", 0, {-.275f, -.004f, -.12f}, {.275f, 1.756f, .17f}, {.00276f, .94415f, .01306f}},
                {"idle", .6f, {-.275f, -.00024f, -.12f}, {.275f, 1.76128f, .17f}, {.00357f, .94769f, .01523f}},
                {"walk", .3f, {-.27495f, .00133f, -.64618f}, {.27495f, 1.71414f, .41927f}, {-.00019f, .93633f, -.00793f}},
                {"walk", 2.6f, {-.27498f, -.00485f, -.59916f}, {.27499f, 1.736f, .40616f}, {.00448f, .95077f, -.00614f}}};
    for (auto& b : blender) {
        auto v = posed({{{b.clip, 1, 0, true, b.time, 1}}});
        CHECK(v.size() == 2748)
        Vec3 sum{};
        for (auto& p : v) {
            p.pos.z *= -1;
            sum += p.pos;
            CHECK(near(length(p.normal), 1, 1e-4f))
        }
        const auto [low, high] = bounds(v);
        CHECK(near(low, b.low, 1e-4f) && near(high, b.high, 1e-4f) && near(sum * (1.f / float(v.size())), b.mean, 1e-4f))
    }
    { // The same bones as a Skeleton, moved by the other skinning code.
        auto rest = rig->solve();
        auto now = rig->solve({{{"walk", 1, 0, true, .25f, 1}}});
        auto at = [](const Matrix& m) { return Vec3{m.m[12], m.m[13], -m.m[14]}; }; // Back to the space of the file.
        Skeleton s;
        auto& nodes = skins[0].nodes;
        for (auto n : nodes) {
            auto parent = std::find(nodes.begin(), nodes.end(), size_t(rig->parents[n]));
            bool root = parent == nodes.end();
            s.joints.push_back({"", root ? -1 : int(parent - nodes.begin()), root ? at(rest[n]) : at(rest[n]) - at(rest[*parent])});
        }
        auto pose = Pose::rest(s);
        pose.root = at(now[nodes[0]]) - at(rest[nodes[0]]);
        for (auto& t : rig->find("walk")->tracks)
            if (t.part == Rig::Part::Turn) {
                size_t j = size_t(std::find(nodes.begin(), nodes.end(), t.node) - nodes.begin());
                pose.turns[j] = j ? t.values[6] : Quat::axis({1, 0, 0}, -pi / 2) * t.values[6];
            }
        Skin skin{skins[0].vertices, {}, skins[0].weights};
        for (auto& v : skin.vertices)
            v.pos.z *= -1, v.normal.z *= -1;
        for (auto& j : skins[0].joints)
            skin.joints.push_back({uint8_t(j[0]), uint8_t(j[1]), uint8_t(j[2]), uint8_t(j[3])});
        std::vector<LitVertex> a, b;
        for (bool moving : {false, true}) {
            deform(skins[0], moving ? now : rest, a);
            deform(skin, solve(s, Pose::rest(s)), solve(s, moving ? pose : Pose::rest(s)), b);
            for (size_t i = 0; i < a.size(); i++)
                CHECK(near(a[i].pos, {b[i].pos.x, b[i].pos.y, -b[i].pos.z}, 1e-4f) && (moving || near(a[i].pos, skins[0].vertices[i].pos, 1e-4f)))
        }
    }
    // Fewer triangles still follow the bones: the error of a bent mesh stays below three times that of a mesh at rest.
    for (auto& s : skins) {
        auto less = withDetail(s.vertices, boneCenters(s));
        CHECK(less.levels.size() > 2 && less.from.size() == less.vertices.size() - s.vertices.size())
        std::vector<LitVertex> v;
        for (size_t l = 1; l < less.levels.size(); l++) {
            float worst = 0;
            for (auto clip : {"walk", "wave"})
                for (float t = 0; t < 1; t += .25f) {
                    deform(s, rig->solve({{{clip, 1, 0, true, t, 1}}}), v);
                    auto at = [&](uint32_t corner) { return v[less.from[less.levels[l].first - v.size() + corner]].pos; };
                    for (auto& p : v) { // From each point of the full mesh to the nearest triangle.
                        float best = INFINITY;
                        for (uint32_t k = 0; k < less.levels[l].count; k += 3)
                            best = std::min(best, length(p.pos - nearest(p.pos, at(k), at(k + 1), at(k + 2))));
                        worst = std::max(worst, best);
                    }
                }
            CHECK(worst < 3 * less.levels[l].error)
        }
    }
    Rig small;
    small.rest.resize(1), small.parents = {-1}, small.order = {0};
    small.clips = {{"curve", 2, {{0, Rig::Part::Move, false, true, {0, 2}, {{}, {0}, {1}, {-1}, {4}, {}}}}}, {"step", 2, {{0, Rig::Part::Move, true, false, {0, 1, 2}, {{0}, {5}, {9}}}}}};
    auto x = [&](const char* clip, float time, bool loop) { return small.solve({{{clip, 1, 0, loop, time, 1}}})[0].m[12]; };
    CHECK(near(x("curve", 1, true), 2.5f, 1e-4f) && x("curve", 9, false) == 4 && x("step", .9f, true) == 0 && x("step", 1.5f, true) == 5 && x("step", 3.5f, true) == 5)
    // Components blend without a jump, also when a clip starts in the middle of a blend.
    level.objects.push_back(thing("Button", {}, {1, 1, 1}, Body::Fixed));
    level.objects[0].components[0].values = {{"other", 1.f}, {"channel", 3.f}, {"fade", .5f}};
    auto loaded = saved(level);
    std::set<std::string> files;
    mapFiles(loaded, [&](const fs::path& f) { files.insert(f.filename().string()); return f.string(); });
    CHECK(files == std::set<std::string>{"walker.glb"})
    CHECK(isRigModel(loaded.objects[2].model) && loaded.objects[0].components == level.objects[0].components)
    Physics physics(loaded);
    Components parts(loaded, physics);
    CHECK(parts.running() == 1 && parts.clips(0) == std::vector<std::string>({"idle", "walk", "wave", "stride"}) && parts.clips(4).empty())
    auto before = posed(parts.motions().at(0));
    for (int i = 0; i < 360; i++) {
        if (i == 60 || i == 90)
            parts.send(3, i == 60);
        parts.step(1.f / 120);
        auto now = posed(parts.motions().at(0));
        for (size_t k = 0; k < now.size(); k++)
            CHECK(near(now[k].pos, before[k].pos, .04f))
        before = now;
        auto& layers = parts.motions().at(0).layers;
        for (auto [at, count] : {std::pair{59, 1u}, {75, 2u}, {100, 3u}, {135, 2u}, {155, 1u}}) // The covered ones go away.
            CHECK(i != at || layers.size() == count)
    }
    CHECK(parts.motions().at(0).layers[0].clip == "idle")
    CHECK(rejects([&] { parts.animate(0, "run"); }) && rejects([&] { parts.animate(4, "idle"); }))
    CHECK(rejects([&] { RigSkin::load(file + "#pose0.0"); }) && rejects([&] { RigSkin::load(file + "#pose99.0"); }))
}
static void walks() { // The clip and its speed follow the object, which turns to where it goes.
    {
        const auto l = walker({{"Move", {{"x", 6}, {"y", 0}, {"seconds", 4}, {"wait", 2}}}, {"Walk", {}}});
        Physics sim(l);
        Components act(l, sim);
        std::string story;
        for (int i = 0; i < 120 * 11; i++) {
            act.step(1 / 120.f);
            auto& top = act.motions().at(0).layers.back();
            const float yaw = act.object(0).transform.rotation.y;
            if (story.empty() || !story.ends_with(top.clip + " "))
                story += top.clip + " ";
            if (i == 240) // Halfway it is fastest.
                CHECK(top.clip == "walk" && top.speed > 1.2f && near(yaw, -pi / 2, .05f))
            CHECK(i != 120 * 8 || near(yaw, pi / 2, .05f))
        }
        CHECK(story == "idle walk idle walk idle " && near(act.object(0).transform.position.y, 0, 1e-4f))
    }
    {
        const auto l = walker({{"Move", {{"x", 0}, {"y", 0}, {"z", 12}, {"seconds", 4}}}, {"Walk", {{"stand", 1}, {"walk", 1}, {"run", 0}, {"pace", 1}, {"sprint", 3}, {"face", 0}}}});
        Physics sim(l);
        Components act(l, sim);
        bool ran = false;
        for (int i = 0; i < 480; i++) {
            act.step(1 / 120.f);
            ran |= act.motions().at(0).layers.back().clip == "idle";
        }
        CHECK(ran && act.motions().at(0).layers.back().clip == "walk" && act.object(0).transform.rotation.y == 0)
    }
    for (auto wrong : {std::map<std::string, float>{{"walk", 9}}, {{"run", 1}, {"pace", 5}, {"sprint", 4}}})
        CHECK(running(walker({{"Move", {}}, {"Walk", wrong}})) == 1)
    { // A body that rolls takes its character along.
        auto l = walker({{"Walk", {}}});
        l.objects[0].model = "@sphere", l.objects[0].body = Body::Dynamic, l.objects[0].transform.position.y = .5f;
        Physics sim(l);
        Components act(l, sim);
        steps(act, 90); // Asleep by then.
        CHECK(act.motions().at(0).layers.back().clip == "idle")
        sim.impulse(0, {2 * l.objects[0].mass, 0, 0});
        steps(act, 60);
        CHECK(act.motions().at(0).layers.back().clip == "walk")
    }
    { // The player's character: a clip in the air, once, and back on the ground.
        const auto l = walker({{"Avatar", {}}, {"Walk", {{"walk", 0}, {"jump", 1}}}});
        Physics sim(l);
        Components act(l, sim);
        Hero me(sim, act, {5, 0, 5});
        auto after = [&](int count) { return me.play(count), me.jump = false, act.motions().at(0).layers.back(); };
        CHECK(after(60).clip == "idle")
        me.jump = true;
        auto high = after(40);
        CHECK(high.clip == "walk" && !high.loop && act.object(0).transform.position.y > .3f && after(240).clip == "idle")
    }
}
static void keys() { // Only near, while down or until the next press, and not one that was down before.
    auto lever = marker("Lever", {0, 1, 0}, {{"Press", {{"channel", 4}}}, {"Press", {{"channel", 5}, {"stay", 1}}}, {"Press", {{"channel", 6}, {"key", 1}, {"near", 0}}}});
    Level l;
    l.objects = {floorOf(60), lever};
    Physics sim(l);
    Components act(l, sim);
    Character close(sim, {1, 0, 0}), away(sim, {9, 0, 0});
    auto now = [&](const Character* who, bool use, bool attack) {
        act.press(Act::Use, use), act.press(Act::Attack, attack);
        steps(act, 2, who);
        return std::array{act.on(4), act.on(5), act.on(6)};
    };
    using On = std::array<bool, 3>;
    CHECK(now(&close, true, true) == On({false, false, false}) && now(&close, false, false) == On({false, false, false}))
    CHECK(now(&close, true, false) == On({true, true, false}) && now(&away, true, false) == On({true, true, false}))
    CHECK(now(&away, false, false) == On({false, true, false}) && now(&away, true, true) == On({false, true, true}))
    CHECK(now(nullptr, true, true) == On({false, true, false}) && now(&close, false, false) == On({false, true, false}))
    CHECK(now(&close, true, false) == On({true, false, false}))
    // The hint: with the key, only near, of the nearest one, and one for everywhere last.
    lever.components.resize(1), lever.components[0].text = "Open";
    l.objects[0].components = {{"Press", {{"channel", 8}, {"key", 1}, {"near", 0}}, "", "Wave"}};
    l.objects = {l.objects[0], lever, marker("Letter", {2.5f, 1, 0}, {{"Press", {{"channel", 7}}, "", "Read"}})};
    Physics again(l);
    Components hints(l, again);
    auto words = [&](const Character* who) {
        hints.press(Act::Use, false, "E"), hints.press(Act::Attack, false);
        hints.step(1 / 120.f, who);
        auto all = hints.controls();
        return all.size() == 3 && all[0].first == 3 ? all[2].second->settings.text : std::to_string(all.size());
    };
    Character left(again, {1, 0, 0}), right(again, {2.2f, 0, 0}), none(again, {9, 0, 0});
    CHECK(words(&left) == "E: Open" && words(&right) == "E: Read" && words(&none) == "Wave" && words(nullptr) == "0")
}
static void rumble() { // From the moment the channel goes on, weaker with time and distance, and only for a player.
    Level l;
    l.objects = {floorOf(60), marker("Box", {}, {{"Rumble", {{"strong", 1}, {"weak", .5f}, {"seconds", .5f}, {"channel", 3}}}, {"Rumble", {{"strong", 0}, {"weak", 1}, {"seconds", 0}, {"near", 4}, {"channel", 4}}}})};
    Physics sim(l);
    Components act(l, sim);
    Character close(sim, {2, 0, 0}), away(sim, {9, 0, 0});
    auto after = [&](int count, const Character* who) {
        steps(act, count, who);
        return std::array{act.rumble().strong, act.rumble().weak};
    };
    using Both = std::array<float, 2>;
    CHECK(after(1, &close) == Both{})
    act.send(3, true);
    CHECK(after(1, &close) == Both({1, .5f}))
    auto half = after(30, &close);
    CHECK(near(half[0], .5f, .01f) && near(half[1], .25f, .01f) && after(40, &close) == Both{})
    act.send(4, true);
    auto kept = after(300, &close);
    CHECK(kept[0] == 0 && near(kept[1], .5f, .02f) && after(1, &away) == Both{} && after(1, nullptr) == Both{})
    act.send(4, false);
    CHECK(after(1, &close) == Both{})
    const auto memory = act.memory({0, 1});
    Physics later(l);
    Components back(later, {}, &memory); // The channel is still on, and nothing starts again.
    Character same(later, {2, 0, 0});
    back.send(3, true), back.step(1 / 120.f, &same);
    CHECK(back.on(3) && back.rumble().strong == 0)
}
static void rings() { // One push: how fast the ring goes, a wall, rest at last, long steps, a map that goes along, and the cost.
    auto splash = [](Ripples& r) {
        for (int i = 0; i < 6; i++)
            r.push({0, 0, 0}, .5f, {0, -4, 0}, 1 / 60.f);
    };
    auto arrives = [](Ripples& r, float x) { // Seconds until the top of the ring is there.
        float best = 0, when = 0;
        for (int i = 1; i <= 240; i++) {
            r.step(1 / 60.f);
            if (const float h = std::abs(r.at(x, 0)); h > best)
                best = h, when = float(i) / 60;
        }
        return when;
    };
    Ripples near_(0, {}), far(0, {});
    splash(near_), splash(far);
    float sum = 0, peak = 0;
    for (float h : near_.height)
        sum += h, peak = std::max(peak, std::abs(h));
    CHECK(peak > .05f && std::abs(sum) < peak) // As much goes up as down.
    const float speed = 4 / (arrives(far, 7) - arrives(near_, 3));
    std::cout << "a ring goes " << speed << " m/s\n";
    CHECK(std::abs(speed - Ripples::speed) < .3f)
    auto behind = [&](bool wall, float x) { // The most that is at x between 2 and 4 s.
        Ripples r(0, {});
        r.look(Ripples::cells * Ripples::cells, [&](float at, float) { return wall && at > 4 && at < 5; });
        splash(r);
        float most = 0;
        for (int i = 0; i < 240; i++)
            if (r.step(1 / 60.f); i > 120)
                most = std::max(most, std::abs(r.at(x, 0)));
        return most;
    };
    const float open = behind(false, 6), closed = behind(true, 6), before = behind(false, 2.5f), back = behind(true, 2.5f);
    std::cout << "behind a wall " << closed << " of " << open << ", before it " << back << " and without " << before << "\n";
    CHECK(closed < open / 3 && back > before * 1.5f)
    for (float dt : {1 / 240.f, 1 / 30.f, .1f}) { // Calm again at each length of a step.
        Ripples r(0, {});
        splash(r);
        float most = 0;
        for (float t = 0; t < 30; t += dt)
            r.step(dt), most = std::max(most, std::ranges::max(r.height));
        const auto version = r.version;
        r.step(dt);
        CHECK(most < .5f && std::ranges::all_of(r.height, [](float h) { return h == 0; }) && r.version == version)
    }
    Ripples r(0, {});
    splash(r);
    const float here = r.at(.6f, .2f);
    r.center({10, 0, -10});
    CHECK(here != 0 && r.at(.6f, .2f) == here && r.middleX() == 10 && r.middleZ() == -10 && r.at(-20, 0) == 0)
    r.center({500, 0, 0}), r.center({});
    CHECK(r.at(.6f, .2f) == 0)
    splash(r);
    const auto began = std::chrono::steady_clock::now();
    for (int i = 0; i < 100; i++)
        r.step(1 / 60.f);
    const double spent = since(began) / 100;
    std::cout << "a step of the rings " << spent << " ms\n";
    CHECK(spent < .5)
}
static void waterAnswers() { // A box falls into a lake 3 m from a cork. A wall, a bank of land and settings of 0 hold the rings back.
    auto& sea=coast::ocean(4.0);
    float mean=0, power=0;
    for(const auto& pixel:sea.map){
        mean+=pixel.height;
        power+=pixel.height*pixel.height;
        CHECK(std::isfinite(pixel.dx) && std::isfinite(pixel.dz))
    }
    CHECK(std::abs(mean)<.01f && power>1)
    CHECK(std::abs(sea.at(-2,1)-sea.at(46,49))<.0001f)
    const float earlier=sea.at(3,8);
    CHECK(std::abs(coast::ocean(5.0).at(3,8)-earlier)>.0001f)
    CHECK(coast::ocean(4.0).at(3,8)==earlier)
    coast::Field beach;
    CHECK(beach.advance(3,14,15,1.15f,19,1))
    CHECK(!beach.advance(3,14,15,1.15f,19,1))
    bool trail=false, drying=false;
    for(int frame=1; frame<=120; frame++){
        const double time=3+frame/30.;
        beach.advance(time,14,15,1.15f,19,1);
        const coast::Train swell(1.15f,19,time);
        for(int i=115;i<178;i++){
            const auto p=beach.pixels[128*192+i];
            const float d=40-(i+.5f)*.25f;
            CHECK(std::abs(p.height-swell.at(d,15.125f).height)<.0001f)
            trail |= d>3 && p.crest==0 && p.foam>.1f;
            drying |= d<0 && p.height+d*.125f<-.05f && p.wet>.1f && p.wet<1;
        }
    }
    CHECK(trail && drying)
    const Component creek{"River", {{"width", 1}, {"speed", 2}}};
    const std::vector<Vec3> path{{0, 1, 0}, {0, 1, 10}};
    const auto sample = riverAt(creek, riverWay(creek, path), {0, 1, 5});
    CHECK(sample && sample->height == 1 && sample->flow.z == 2)
    const auto mesh = roadMesh(path, 1, false, [](float, float) { return std::optional<float>{}; }, false, 0);
    CHECK(!mesh.empty() && mesh.front().pos.y == 1)
    const Waves calm(Component{"Water", {{"height", 0}, {"detail", 1}}});
    CHECK(calm.at(1, 2, 4096) == 0)
    auto run = [](std::vector<Object> more, float rings, float splash, auto each) {
        Level l;
        l.objects = {thing("Lake", {0, -2, 0}, {40, 4, 40}, Body::None, {{"Water", {{"height", 0}, {"rings", rings}, {"splash", splash}}}}),
                     thing("Cork", {3, 0, 0}, {.3f, .3f, .3f}, Body::Dynamic), thing("Box", {0, 12, 0}, {1, 1, 1}, Body::Dynamic)};
        std::ranges::move(more, std::back_inserter(l.objects));
        Physics sim(l);
        Components act(l, sim);
        for (int i = 0; i < 480; i++)
            act.step(1 / 60.f), each(sim, act, i);
        return act.air().ripples;
    };
    auto moves = [&](std::vector<Object> more, float rings) { // How far the cork goes up and down once the box is in.
        float low = 9, high = -9;
        run(std::move(more), rings, 1, [&](Physics& sim, Components&, int i) {
            if (i > 90)
                low = std::min(low, sim.position(1).y), high = std::max(high, sim.position(1).y);
        });
        return high - low;
    };
    const float free = moves({}, 1), without = moves({}, 0), walled = moves({thing("Wall", {1.5f, 0, 0}, {.5f, 3, 40}, Body::Fixed)}, 1);
    std::cout << "the cork moves " << free << " m, without rings " << without << ", behind a wall " << walled << "\n";
    CHECK(free > .04f && without < free / 4 && walled < free / 4)
    size_t drops = 0, left = 0, none = 0;
    float over = 0;
    const auto rings = run({}, 1, 1, [&](Physics&, Components& act, int) {
        const auto all = act.particles();
        left = all.empty() ? 0 : all[0].all.size(), drops = std::max(drops, left);
        over = std::max(over, std::abs(act.water({3, 0, 1}).value()));
    });
    run({}, 1, 0, [&](Physics&, Components& act, int) { none += act.particles().size(); });
    std::cout << drops << " drops, the water itself moves " << over << " m\n";
    CHECK(rings.size() == 1 && drops > 10 && left == 0 && none == 0 && over > .02f)
    { // Who walks through leaves waves, also with a bank of land over the water beside them.
        Level l;
        l.objects = {thing("Pond", {0, -.1f, 0}, {30, 1, 30}, Body::None, {{"Water", {{"height", 0}}}}), floorOf(60), thing("Bank", {0, 1, 5}, {30, 4, 2}, Body::Fixed)};
        Physics sim(l);
        Components act(l, sim);
        Character who(sim, {-3, .1f, 0});
        auto began = std::chrono::steady_clock::now();
        act.step(1 / 120.f, &who);
        const double first = since(began);
        began = std::chrono::steady_clock::now();
        for (int i = 1; i < 240; i++)
            walk(who, {i > 60 ? 2.f : 0, 0, 0}, {1, 0, 0}, false, 1 / 120.f), act.step(1 / 120.f, &who);
        std::cout << "a step with a pond " << since(began) / 239 << " ms, the first one " << first << "\n";
        const auto& r = *act.air().ripples.at(0);
        float near_ = 0, inBank = 0;
        for (float x = -14; x < 14; x += .25f)
            near_ = std::max(near_, std::abs(r.at(x, 1))), inBank = std::max(inBank, std::abs(r.at(x, 5)));
        std::cout << "waves of a walker " << near_ << " m\n";
        CHECK(near_ > .005f && inBank == 0)
    }
}
static void snowTracks() { // Depth, height, new snow, and a map that goes along.
    Tracks t;
    t.press({1, 0, 1}, {2, 0, 1}, .2f);
    CHECK(t.depth({1.5f, 0, 1}) == 1 && t.depth({1.5f, .2f, 1}) == 1 && t.depth({1.5f, 1, 1}) == 0 && t.depth({1.5f, 0, 1.4f}) == 0)
    const auto before = t.changed;
    t.press({1, 0, 1}, {2, 0, 1}, .2f);
    CHECK(t.changed == before)
    t.press({1.5f, 3, 1}, {1.5f, 3, 1}, .1f); // On a bridge over it.
    CHECK(t.depth({1.5f, 3, 1}) == 1 && t.depth({1.5f, 0, 1}) == 0 && t.depth({1.1f, 0, 1}) == 1)
    t.center({-20, 0, 30});
    CHECK(t.depth({1.1f, 0, 1}) == 1 && t.middleX() == -20 && t.middleZ() == 32)
    t.press({-51.9f, 0, 1}, {-51.9f, 0, 1}, .5f), t.press({-60, 0, 1}, {-60, 0, 1}, .5f); // The second one is outside.
    CHECK(t.depth({-51.7f, 0, 1}) == 1 && t.depth({12.1f, 0, 1}) == 0 && t.depth({4, 0, 1}) == 0)
    for (int i = 0; i < 100; i++)
        t.fill(.005f);
    CHECK(near(t.depth({1.1f, 0, 1}), .5f, .03f))
    t.center({200, 0, 0}), t.center({0, 0, 0});
    CHECK(t.depth({1.1f, 0, 1}) == 0)
    // In a level: steps with room between them, one line of a box that slides, and nothing without snow.
    Level l;
    l.objects = {floorOf(60), thing("Sky"), thing("Box", {5, .5f, 0}, {1, 1, 1}, Body::Dynamic), thing("Lift", {-5, 2, 0}, {1, 1, 1}, Body::Fixed, {{"Move", {{"x", 0}, {"y", 0}, {"z", 3}, {"seconds", 1}}}})};
    l.objects[2].friction = 0;
    for (bool snowy : {false, true}) {
        if (snowy)
            l.objects[1].components = {{"Weather", {{"rain", 0}, {"snow", 1}}}};
        Physics sim(l);
        Components act(l, sim);
        Character who(sim, {0, 0, 0});
        sim.impulse(2, {0, 0, 4 * l.objects[2].mass});
        for (int i = 0; i < 120; i++)
            walk(who, {0, 0, 3}, {0, 0, 3}, false, 1 / 120.f), act.step(1 / 120.f, &who);
        auto now = l;
        auto air = act.light(now);
        CHECK(bool(air && air->tracks) == snowy)
        if (!snowy)
            continue;
        int left = 0, right = 0, middle = 0, slid = 0, under = 0;
        for (float z = .5f; z < 2.4f; z += .05f) {
            left += air->tracks->depth({-.11f, 0, z}) > .5f, right += air->tracks->depth({.11f, 0, z}) > .5f;
            middle += air->tracks->depth({0, 0, z}) > .5f, slid += air->tracks->depth({5, 0, z}) > .5f, under += air->tracks->depth({-5, 0, z}) > 0;
        }
        CHECK(left > 2 && left < 20 && right > 2 && right < 20 && middle == 0 && slid > 36 && under == 0)
    }
    // Soft ground keeps marks without snow, also when nothing else uses the air. Rain washes them away.
    Terrain mud(32, 64);
    mud.layers[0].soft = true;
    for (bool rains : {false, true}) {
        l.objects[1].components.clear();
        if (rains)
            l.objects[1].components = {{"Weather", {{"rain", 1}, {"fade", 0}}}};
        l.objects[0] = thing("Mud"), l.objects[0].model = "@terrain", l.objects[0].body = Body::Fixed, l.objects[0].terrain = std::make_shared<Terrain>(mud);
        Physics sim(l);
        Components act(l, sim);
        Character who(sim, {0, .1f, 0});
        for (int i = 0; i < 120; i++)
            walk(who, {0, 0, 3}, {0, 0, 3}, false, 1 / 120.f), act.step(1 / 120.f, &who);
        auto now = l;
        auto deepest = [&] {
            float most = 0;
            auto air = act.light(now);
            CHECK(air && air->tracks)
            for (float z = .5f; z < 2.4f; z += .05f)
                most = std::max(most, air->tracks->depth({-.11f, 0, z}));
            return most;
        };
        CHECK(deepest() > .9f)
        for (int i = 0; i < 60 * 150; i++)
            act.step(1 / 60.f, nullptr);
        CHECK(near(deepest(), rains ? .5f : 1.f, .1f))
    }
}
static void stateGraphs() { // The speed, a channel from any state, the end of a clip, a kept number, and more ways in one step.
    using When = StateGraph::When;
    StateGraph g;
    g.add("idle", 0, 0), g.add("walk", 200, 0).pace = 1.5f, g.add("walk", 0, 100).loop = false, g.add("idle", 5, 5), g.add("walk", 9, 9);
    g.ways = {{1, 2, 0, false, {{When::Faster, .5f}, {When::Ground}}}, {2, 1, 0, false, {{When::Slower, .3f}}}, {0, 3, 0, false, {{When::On, 5}}}, {3, 1, 0, true}, {1, 4, 0, false, {{When::Least, 3, "coins"}}}, {4, 5, 0}, {5, 4, 0}};
    const auto text = g.text();
    CHECK(StateGraph::parse(text).text() == text && StateGraph::parse(text).ways[4].conditions[0].name == "coins")
    { // Swim has two states of its own. A way to it goes to the first, one from it leaves both, and its own ways come last.
        const auto root = freshFolder("graph-test"), hero = root / "Hero.states", swim = root / "water/Swim.states";
        fs::create_directory(root / "water");
        StateGraph inner, outer;
        inner.add("float", 0, 0), inner.add("crawl", 0, 0);
        inner.ways = {{1, 2, .1f, false, {{When::Faster, 1, ""}}}, {0, 1, .3f, false, {{When::Slower, 1, ""}}}};
        inner.save(swim);
        outer.add("idle", 0, 0), outer.add("water/Swim.states", 0, 0), outer.add("fall", 0, 0);
        outer.ways = {{1, 2, .2f, false, {{When::On, 1, ""}}}, {2, 1, .4f, false, {{When::Off, 1, ""}}}, {0, 3, .5f, false, {{When::Air, 1, ""}}}};
        outer.save(hero);
        const auto all = StateGraph::load(hero).flat(hero);
        CHECK(all.states.size() == 4 && all.states[1].clip == "float" && all.states[2].clip == "crawl" && all.states[2].top == 2 && all.states[3].top == 3)
        const int floats = all.states[1].id, crawls = all.states[2].id;
        auto goes = [&](int from, std::set<When> true_) {
            auto* w = all.next(from, 9, [&](auto& c) { return true_.contains(c.when); });
            return w ? w->to : 0;
        };
        CHECK(goes(1, {When::On}) == floats && goes(floats, {When::Faster}) == crawls && goes(crawls, {When::Slower}) == floats && goes(floats, {When::Slower}) == 0)
        CHECK(goes(crawls, {When::Off, When::Slower}) == 1 && goes(crawls, {When::Off, When::Air}) == 3 && goes(3, {When::Air, When::Faster}) == 0)
        CHECK(assetDependencies(hero).size() == 1)
        Level game;
        game.objects = {marker("Hero", {}, {{"StateGraph", {}, hero.string()}})};
        packLevels({{"Game.level", game}}, root / "out");
        const auto shipped = Level::load(root / "out/Game.level").objects[0].components[0].file;
        CHECK(StateGraph::load(shipped).text() == all.text() && shipped.find("out") != shipped.npos)
        inner.states[0].clip = "Swim.states";
        inner.save(swim);
        CHECK(rejects([&] { outer.flat(hero); }))
        fs::remove_all(root);
    }
    const std::string one = "states 1 state 1 0 0 \"A\" \"a\" 1 1 0";
    for (auto wrong : {std::string(), std::string("states 2"), std::string("states 1"), one.substr(0, one.size() - 2), std::string("states 1 state 1 0 0 \"A\" \"a\" 0 1 0"),
                       one + " way 1 2 0 0", one + " way 1 1 0 0", one + " when on 1 \"\"", one + " way 0 1 0 0 when on 65 \"\"", one + " way 0 1 0 0 when moon 1 \"\"",
                       std::string("states 1 mix 1 \"a\""), one + " mix -1 \"a\"", one + " mix 1"})
        CHECK(rejects([&] { StateGraph::parse(wrong); }))
    const auto path = fs::absolute("graph-test.states").string();
    g.save(path);
    auto l = walker({{"Avatar", {}}, {"StateGraph", {}, path}});
    Physics sim(l);
    Components act(l, sim);
    CHECK(act.running() == 2)
    Hero me(sim, act, {5, 0, 5});
    auto after = [&](int count) { return me.play(count), act.motions().at(0).layers.back(); };
    CHECK(after(60).clip == "idle")
    me.wish = {2, 0, 0};
    const auto on = after(120);
    me.wish = {};
    CHECK(on.clip == "walk" && on.loop && on.speed > 1.1f && on.speed < 1.5f && after(120).clip == "idle")
    act.send(5, true), after(2), act.send(5, false);
    const int whole = int(std::lround(Rig::load((assets / "walker.glb").string())->find("walk")->length * 120));
    CHECK(after(whole - 10).clip == "walk" && !after(1).loop && after(20).clip == "idle")
    act.send(5, true), after(2), act.send(5, false);
    const auto memory = act.memory({0, 1});
    {
        Physics later(l);
        Components again(l, later, {}, &memory);
        Character other(later, {5, 0, 5});
        again.step(1 / 120.f, &other);
        CHECK(again.motions().at(0).layers.back().clip == "walk")
    }
    after(whole + 20);
    act.keep("coins", 3); // 4 and 5 go round for ever, but not in one step.
    CHECK(after(3).loop && act.running() == 2)
    // It does not run with a clip that is not there, or next to Walk.
    l.objects[0].components.push_back({"Walk", {}});
    CHECK(running(l) == 2)
    l.objects[0].components.pop_back();
    g.states[1].clip = "swim", g.save(path);
    CHECK(running(l) == 1)
    fs::remove(path);
}
static void speedMix() { // One state with a clip for each speed: between two speeds both play, at the same part of their round, and the feet follow the ground.
    StateGraph g;
    auto& go = g.add("walk", 0, 0); // The order in the file does not count.
    go.pace = 1.5f, go.mixes = {{0, "idle"}, {4, "wave"}};
    g.add("idle", 200, 0);
    g.ways = {{1, 2, .2f, false, {{StateGraph::When::On, 5}}}};
    const auto text = g.text();
    CHECK(StateGraph::parse(text).text() == text && StateGraph::parse(text).states[0].mixes[1].clip == "wave")
    const auto path = fs::absolute("mix-test.states").string();
    g.save(path);
    const auto l = walker({{"StateGraph", {}, path}});
    Physics sim(l);
    Components act(l, sim);
    CHECK(act.running() == 1)
    float x = 0;
    auto at = [&](float speed, int count) {
        for (int i = 0; i < count; i++)
            act.move(0, {x += speed / 120, 0, 0}, {}), act.step(1 / 120.f);
        return act.motions().at(0).layers.back();
    };
    const auto rig = Rig::load((assets / "walker.glb").string());
    const float idle = rig->find("idle")->length, stride = rig->find("walk")->length, wave = rig->find("wave")->length;
    auto about = [](float a, float b) { return near(a, b, .02f * std::max(1.f, std::abs(b))); };
    auto one = at(0, 60);
    CHECK(one.clip == "idle" && one.also.size() == 2 && one.also[0].clip == "walk" && one.also[0].part == 0 && one.also[1].part == 0 && one.speed == 1)
    one = at(.75f, 240);
    CHECK(about(one.also[0].part, .5f) && one.also[1].part == 0 && about(one.speed, idle / ((idle + stride) / 2)))
    one = at(2.75f, 240);
    CHECK(one.also[0].part == 1 && about(one.also[1].part, .5f) && about(one.speed, idle * 2.75f / ((1.5f * stride + 4 * wave) / 2)))
    one = at(8, 240);
    CHECK(one.also[1].part == 1 && about(one.speed, idle * 2 / wave) && act.motions().at(0).layers.size() == 1)
    // The pose: at a point only its clip, between two of them the bones are half way.
    auto hand = [&](const Motion::Layer& layer) {
        std::vector<Rig::Node> nodes;
        rig->solve({{layer}}, &nodes);
        return nodes[size_t(std::find(rig->names.begin(), rig->names.end(), "r_arm") - rig->names.begin())].turn;
    };
    auto mixed = [&](float walks, float waves) { return hand({"idle", 1, 0, true, idle * 2.3f, 1, {{"walk", walks}, {"wave", waves}}}); };
    auto apart = [](Quat a, Quat b) { return 1 - std::abs(a.x * b.x + a.y * b.y + a.z * b.z + a.w * b.w); };
    const auto walks = hand({"walk", 1, 0, true, stride * 1.3f}), waves = hand({"wave", 1, 0, true, wave * .3f});
    CHECK(apart(walks, waves) > .001f)
    CHECK(apart(mixed(1, 0), walks) < 1e-5f && apart(mixed(1, 1), waves) < 1e-5f)
    CHECK(apart(mixed(1, .5f), slerp(walks, waves, .5f)) < 1e-5f)
    // The idle of another state blends in, although the first clip is the same.
    act.send(5, true), at(8, 2);
    CHECK(act.motions().at(0).layers.size() == 2 && act.motions().at(0).layers.back().also.empty())
    // Without its clip it does not run.
    g.states[0].mixes[0].clip = "swim", g.save(path);
    CHECK(running(l) == 0)
    fs::remove(path);
}
static void directions() { // Clips around the way that an object goes, while it looks another way.
    auto about = [](float a, float b, float by = 1e-4f) { return std::abs(a - b) < by; };
    // The weights: 1 at a point, their mean place is the place asked for, and outside it is the nearest of the rim.
    std::mt19937 random(5);
    std::uniform_real_distribution<float> any(-3, 3);
    std::vector<std::vector<std::array<float, 2>>> sets{{{0, 0}, {0, 2}, {2, 0}, {0, -2}, {-2, 0}, {2, 2}, {-2, 2}, {2, -2}, {-2, -2}}, {{0, 0}, {0, 2}, {2, 0}, {0, -2}, {-2, 0}, {0, 5}}};
    for (int i = 0; i < 40; i++)
        for (auto& set = sets.emplace_back(); set.size() < 3 + size_t(i) % 7;)
            set.push_back({any(random), any(random)});
    for (auto& set : sets) {
        const Around around(set);
        for (size_t i = 0; i < set.size(); i++)
            CHECK(around.at(set[i][0], set[i][1])[i] > .99f)
        for (int k = 0; k < 50; k++) { // A place that is surely inside: a mean of the points.
            float x = 0, y = 0, all = 0;
            for (auto& p : set) {
                const float w = any(random) + 3;
                x += p[0] * w, y += p[1] * w, all += w;
            }
            x /= all, y /= all;
            const auto w = around.at(x, y);
            float px = 0, py = 0, sum = 0;
            for (size_t i = 0; i < set.size(); i++)
                px += set[i][0] * w[i], py += set[i][1] * w[i], sum += w[i];
            CHECK(about(px, x, .01f) && about(py, y, .01f) && about(sum, 1, 1e-4f) && std::ranges::min(w) >= 0 && std::ranges::count_if(w, [](float v) { return v > 0; }) <= 3)
        }
    }
    const Around line({{-2, 0}, {0, 0}, {2, 0}}), cross(sets[1]);
    CHECK(about(line.at(1, 5)[1], .5f) && about(line.at(1, 5)[2], .5f) && line.at(-9, 0)[0] == 1 && Around({{1, 1}}).at(4, 4)[0] == 1)
    CHECK(cross.at(30, 0)[2] == 1 && about(cross.at(9, 9)[2] + cross.at(9, 9)[5], 1) && Around({{0, 0}, {0, 0}}).at(1, 1)[0] == 1)

    StateGraph g;
    auto& go = g.add("idle", 0, 0);
    go.mixes = {{2, "walk"}, {0, "wave", 2}, {-2, "walk"}, {0, "wave", -2}};
    const auto text = g.text();
    CHECK(StateGraph::parse(text).text() == text && StateGraph::parse(text).states[0].mixes[3].side == -2 && StateGraph::parse(text).states[0].sideways())
    CHECK(throws<std::runtime_error>([] { StateGraph::parse("states 1\nstate 1 0 0 \"a\" \"b\" 1 1 0\ngo 0 101 \"c\"\n"); }))
    const auto path = fs::absolute("way-test.states").string();
    g.save(path);
    auto l = walker({{"StateGraph", {}, path}});
    for (float yaw : {0.f, -pi / 2, 1.f}) { // The same clips, whichever way it looks.
        l.objects[0].transform.rotation.y = yaw;
        Physics sim(l);
        Components act(l, sim);
        Vec3 place{};
        auto after = [&](float right, float ahead) {
            for (int i = 0; i < 240; i++) {
                place = place + (Vec3{std::cos(yaw), 0, std::sin(yaw)} * right + Vec3{-std::sin(yaw), 0, std::cos(yaw)} * ahead) * (1 / 120.f);
                act.move(0, place, {0, yaw, 0}), act.step(1 / 120.f);
            }
            std::map<std::string, float> out; // How much of each clip shows.
            auto layer = act.motions().at(0).layers.back();
            out[layer.clip] = 1;
            for (auto& a : layer.also) {
                for (auto& [_, w] : out)
                    w *= 1 - a.part;
                out[a.clip] += a.part;
            }
            CHECK(about(act.object(0).transform.rotation.y, yaw, .001f)) // It does not turn to its way.
            return out;
        };
        CHECK(about(after(0, 0)["idle"], 1, .02f) && about(after(0, 2)["walk"], 1, .02f) && about(after(2, 0)["wave"], 1, .02f) && about(after(-2, 0)["wave"], 1, .02f))
        auto half = after(1, 1);
        CHECK(about(half["walk"], .5f, .02f) && about(half["wave"], .5f, .02f) && about(after(0, -1)["walk"], .5f, .02f))
    }
    fs::remove(path);
    // The player's character turns to where the player looks, also when it goes to the side.
    for (float look : {0.f, 1.f}) {
        auto own = walker({{"Avatar", {{"look", look}}}, {"Walk", {{"walk", 0}}}});
        Physics sim(own);
        Components act(own, sim);
        Hero me(sim, act, {5, 0, 5});
        me.wish = {1, 0, 0}, me.look = heading(2);
        me.play(120);
        const float yaw = act.object(0).transform.rotation.y;
        CHECK(about(yaw, look > 0 ? -2.f : -pi / 2, .05f))
    }
}
static void clipsOverWalk() { // Clips cover those of Walk, the lowest one wins, and Walk continues.
    auto l = walker({{"Clip", {{"clip", 1}, {"channel", 5}, {"loop", 0}, {"fade", 0}}}, {"Clip", {{"clip", 1}, {"when", 2}, {"fade", 0}}}, {"Avatar", {}}, {"Walk", {{"walk", 0}}}});
    // Counts the steps that show "walk", which only a Clip plays here.
    auto count = [&](int all, int jump, int on, int off) {
        Physics sim(l);
        Components act(l, sim);
        CHECK(act.running() == l.objects[0].components.size())
        Hero me(sim, act, {5, 0, 5});
        int shown = 0;
        for (int i = 0; i < all; i++) {
            if (i == on || i == off)
                act.send(5, i == on);
            me.jump = i == jump, me.play(1);
            shown += act.motions().at(0).layers.back().clip == "walk";
        }
        CHECK(act.motions().at(0).layers.back().clip == "idle")
        return shown;
    };
    const int whole = int(std::lround(Rig::load((assets / "walker.glb").string())->find("walk")->length * 120));
    CHECK(count(60, -1, -1, -1) == 0)
    CHECK(std::abs(count(whole * 2 + 60, -1, 10, 20) - whole) <= 2)        // One time to its end, also when the channel went off
    CHECK(std::abs(count(whole * 2 + 60, -1, 10, whole * 3) - whole) <= 2) // and when it stays on.
    auto& parts = l.objects[0].components;
    const int fall = count(400, 30, -1, -1);
    parts[1].values["when"] = 1;
    const int rise = count(400, 30, -1, -1);
    CHECK(fall > 10 && rise > 10 && std::abs(fall - rise) < 30)
    parts[1].values["when"] = 3;
    CHECK(std::abs(count(400 + whole, 30, -1, -1) - whole) <= 2)
    parts = {{"Clip", {{"clip", 1}, {"channel", 5}, {"fade", 0}}}, {"Animate", {}}};
    CHECK(count(60, -1, 10, 30) == 20)
    parts.insert(parts.begin() + 1, {"Clip", {{"clip", 0}, {"channel", 5}}});
    CHECK(count(60, -1, 10, 30) == 0)
    for (auto wrong : {std::map<std::string, float>{{"clip", 9}, {"channel", 1}}, {}, {{"when", 3}}})
        CHECK(running(walker({{"Animate", {}}, {"Clip", wrong}})) == 1)
}
static void clipForOneBone() { // It moves that arm and nothing else. It blends in and out, and the walk goes on.
    const auto l = walker({{"Animate", {{"clip", 1}}}, {"Clip", {{"clip", 2}, {"channel", 5}, {"fade", .5f}}, "", "r_arm"}, {"Clip", {{"clip", 2}, {"channel", 5}}, "", "tail"}});
    Physics sim(l);
    Components act(l, sim);
    CHECK(act.running() == 2) // There is no tail.
    const auto rig = Rig::load((assets / "walker.glb").string());
    auto node = [&](const char* name) { return size_t(std::find(rig->names.begin(), rig->names.end(), name) - rig->names.begin()); };
    auto hand = [&](const Motion& m) { return rig->solve(m)[node("r_fore")].m[13]; };
    float last = 0;
    for (int i = 0; i < 240; i++) {
        if (i == 10 || i == 130)
            act.send(5, i == 10);
        act.step(1 / 60.f);
        auto& m = act.motions().at(0);
        Motion only{m.layers};
        CHECK(m.layers.size() == 1 && m.layers[0].clip == "walk")
        CHECK(m.parts.size() == (i >= 10 && i < 159 ? 1u : 0u) || i == 159)
        std::vector<Rig::Node> a, b;
        rig->solve(m, &a), rig->solve(only, &b);
        for (size_t n = 0; n < a.size(); n++)
            if (n != node("r_arm") && n != node("r_fore"))
                CHECK(length(a[n].move - b[n].move) == 0 && a[n].turn.x == b[n].turn.x && a[n].turn.w == b[n].turn.w)
        const float up = hand(m) - hand(only);
        CHECK(i == 0 || near(up, last, .05f))
        CHECK((i != 9 && i != 200) || up == 0)
        CHECK(i != 100 || up > .4f)
        last = up;
    }
}
static void sequences() {
    auto q = Sequence::parse("length 10\nfade 0 1\nfade 2 0\nshot 0 eye 0 0 0 look 0 0 1 fov 40\nmove 4 eye 8 0 0 look 0 0 1 fov 60\n"
                             "shot 5 eye 0 9 0 look 0 0 1 fov 30\nmark 0 a at 0 0 0 face 0 play idle\nmark 4 a at 4 0 0 face 90 play walk\n"
                             "mark 6 a at 4 0 0 face 90 play idle\nsay 1 2 Ann Hello there\nevent 0 begin\nevent 3 bang\n");
    CHECK(q.length() == 10 && q.sample(0).black == 1 && near(q.sample(1).black, .5f, 1e-4f) && q.sample(3).black == 0)
    CHECK(near(q.sample(2).camera->eye.x, 4, 1e-3f) && near(q.sample(4.9f).camera->eye.x, 8, 1e-3f))
    CHECK(q.sample(5).camera->eye.y == 9 && q.sample(5).shot == 1 && q.sample(2).shot == 0)
    auto a = q.sample(2).actors.at("a");
    CHECK(near(a.position.x, 2, 1e-4f) && a.clip == "walk" && a.before == "idle" && near(a.yaw, pi / 2, 1e-3f))
    CHECK(q.sample(7).actors.at("a").clip == "idle")
    CHECK(q.sample(1.5f).line && q.sample(1.5f).line->text == "Hello there" && !q.sample(3.5f).line)
    CHECK(q.events(-1, 0).size() == 1 && q.events(0, 3).size() == 1 && q.events(3, 10).empty())
    CHECK(rejects([] { Sequence::parse("length 5\nevent 9 late\n"); }) && rejects([] { Sequence::parse("shot 0 eye 0 0 0\n"); }))
    // Editing: the text form loads back to the same timeline and keeps comments.
    auto file = Sequence::parse("# Opening\n" + q.text() + "# The end\n");
    auto again = Sequence::parse(file.text());
    CHECK(again.text() == file.text() && again.views.size() == file.views.size() && again.notes.size() == file.notes.size() && !file.notes.empty())
    for (float t = 0; t < file.length(); t += .37f) {
        auto x = file.sample(t), y = again.sample(t);
        CHECK(near(x.camera->eye, y.camera->eye, 1e-3f) && x.black == y.black && (x.line ? x.line->text : "") == (y.line ? y.line->text : "") &&
              x.actors.size() == y.actors.size())
    }
    again.views.push_back({3, true, {1, 2, 3}, {0, 0, 0}, 50});
    again.sort();
    CHECK(again.sample(3).camera->eye.z == 3)
    again.save("test.sequence");
    CHECK(Sequence::load("test.sequence").text() == again.text())
    again.views[0].cut = false; // Not loadable: the file must keep its old content.
    CHECK(rejects([&] { again.save("test.sequence"); }) && Sequence::load("test.sequence").views[0].cut)
    again.views[0].cut = true;
    again.lines[0].speaker.clear(); // The first word would become the speaker.
    CHECK(rejects([&] { again.save("test.sequence"); }) && Sequence::load("test.sequence").lines[0].text == "Hello there")
    fs::remove("test.sequence");
}
// The files of the lessons in AQUA, and how a step knows that it is done.
static void lessons() {
    auto read = [](const std::string& more) { return Lesson::parse("lesson Test\nlevel a.level\nstep One\n" + more); };
    const auto l = read("text Click\ntext here.\ndo tools|+ Box|type:a b\ncheck has \"Red box\" Spin\ncheck is selected Red box\n");
    CHECK(l.steps.size() == 1 && l.steps[0].text == "Click here." && l.steps[0].acts == std::vector<std::string>({"tools", "+ Box", "type:a b"}))
    for (auto* wrong : {"check has\n", "check value \"A\" Move y = 1\n", "check value \"A\" Move y >\n", "check hops \"A\"\n", "check changed \"A\" x\n", "text\n", "jump a\n"})
        CHECK(rejects([&] { read(wrong); }))
    CHECK(rejects([] { Lesson::parse("lesson A\nlevel b\n"); }))
    Level level;
    Object box;
    box.name = "Red box", box.model = "@box", box.components = {{"Move", {}}};
    level.objects = {box};
    LessonState state{&level, placesIn(level), {"playing"}};
    auto is = [&](const std::string& what) { return holds(read("check " + what + "\n").steps[0].checks[0], state); };
    CHECK(is("has \"Red box\"") && is("has \"Red box\" Move") && !is("has \"Red box\" Spin") && !is("has \"Red\""))
    CHECK(is("value \"Red box\" Move y > 1.9") && !is("value \"Red box\" Move y < 1.9") && !is("value \"Red box\" Move nothing < 9"))
    level.objects[0].components[0].values["y"] = 5;
    level.objects[0].transform.scale.z = 7;
    CHECK(is("value \"Red box\" Move y > 4") && is("value \"Red box\" scale z > 6") && !is("value \"Red box\" body is > 0"))
    CHECK(is("back \"Red box\"") && !is("changed \"Red box\""))
    level.objects[0].transform.position.x = 1;
    CHECK(!is("back \"Red box\"") && is("changed \"Red box\"") && !is("changed \"Other\"") && !is("back \"Other\""))
    CHECK(is("is playing") && is("not saved") && !is("not playing") && !is("is saved"))
    int files = 0;
    for (auto& e : std::filesystem::directory_iterator(assets.parent_path() / "lessons")) {
        const auto lesson = Lesson::load(e.path());
        files++;
        for (auto& s : lesson.steps)
            CHECK(!s.text.empty() && s.acts.empty() == s.checks.empty())
    }
    CHECK(files == 6)
}
// A film of recorded play: its time, cameras that hold on to a thing, and the play between two steps.
static void films() {
    const auto f = Sequence::parse("length 10\n# The jump\nplay 3 \"Playtests/My play.play\"\nfigure \"The man\"\nspeed 2 0.25\nspeed 6 0\nspeed 8 2\n"
                                   "shot 0 eye 0 1 -4 look 0 1 0 fov 50 blur 0.5 follow \"Red car\"\nshot 3 eye 9 9 9 look 0 0 1 fov 40 watch \"Red car\"\n"
                                   "shot 5 eye 0 2 0 look 0 2 5 fov 40 ride \"Red car\"\nmove 7 eye 4 2 0 look 4 2 5 fov 40 blur 1 ride \"Red car\"\n");
    CHECK(near(float(f.played(0)), 3, 1e-5f) && near(float(f.played(2)), 5, 1e-5f) && near(float(f.played(4)), 5.5f, 1e-5f) && near(float(f.played(7)), 6, 1e-5f) && near(float(f.played(9)), 8, 1e-5f))
    CHECK(f.play == "Playtests/My play.play" && f.figure == "The man" && Sequence::parse(f.text()).text() == f.text() && f.notes.size() == 1)
    const auto car = pose({10, 0, 0}, Quat::axis({0, 1, 0}, pi / 2), {3, 3, 3}); // It looks to +X.
    const Sequence::Place place = [&](const std::string& name) { return name == "Red car" ? std::optional(car) : std::nullopt; };
    auto at = [&](float time) { return *f.sample(time, place).camera; };
    CHECK(near(at(1).eye, {10, 1, -4}, 1e-4f) && near(at(1).target, {10, 1, 0}, 1e-4f) && f.sample(1, place).blur == .5f)
    CHECK(near(at(4).eye, {9, 9, 9}, 1e-4f) && near(at(4).target, {10, 0, 1}, 1e-4f) && f.sample(4, place).blur == 0)
    CHECK(near(at(5).eye, {10, 2, 0}, 1e-4f) && near(at(5).target, {15, 2, 0}, 1e-4f) && near(at(6).eye, {10, 2, -2}, 1e-4f) && near(f.sample(6, place).blur, .5f, 1e-4f))
    for (auto v : f.views) { // To the world and back.
        const auto was = v;
        v.place(car), v.unplace(car);
        CHECK(near(v.eye, was.eye, 1e-4f) && near(v.look, was.look, 1e-4f))
    }
    for (auto bad : {"length 5\nspeed 1 .5\n", "length 5\nplay 0 \"a\"\nevent 1 5\n", "length 5\nplay 0 \"a\"\nspeed 1 9\n", "length 5\nplay 0\n", "length 5\nplay -1 \"a\"\n",
                     "length 5\nshot 0 eye 0 0 0 look 0 0 1 fov 50 follow\n", "length 5\nshot 0 eye 0 0 0 look 0 0 1 fov 50 blur 2\n", "length 5\nshot 0 eye 0 0 0 look 0 0 1 fov 50 near \"a\"\n"})
        CHECK(rejects([&] { Sequence::parse(bad); }))

    TakeStep a{.poses = {pose({0, 0, 0}, {}, {2, 2, 2}), pose({0, 1, 0}), pose({0, 0, 0})}}, b = a;
    b.poses[0] = pose({1, 0, 0}, Quat::axis({0, 1, 0}, pi / 3), {2, 2, 2}), b.poses[2] = pose({90, 0, 0});
    a.motions[1].layers = {{.clip = "walk", .time = 1}}, b.motions[1].layers = {{.clip = "walk", .time = 2}};
    b.walk = a.walk.next({.05f, 0, 0}, 0, .01f);
    const auto half = between(a, b, .5f);
    const auto row = [](const Matrix& m, int k) { return Vec3{m.m[k * 4], m.m[k * 4 + 1], m.m[k * 4 + 2]}; };
    CHECK(near(row(half.poses[0], 3), {.5f, 0, 0}, 1e-5f) && near(row(half.poses[0], 2), heading(pi / 6) * 2, 1e-4f))
    CHECK(near(row(half.poses[2], 3), {90, 0, 0}, 1e-5f) && half.motions.at(1).layers[0].time == 1.5f) // The last thing went to another place at once.
    CHECK(!std::memcmp(between(a, b, 1).poses.data(), b.poses.data(), sizeof(Matrix) * 3) && b.walk.way == TakeWalk::Runs)
    // The figure stands at the feet, with what is below it, and shows itself.
    Level l{.objects = {thing("Man", {5, 0, 0}, {1, 1, 1}, Body::None, {}), thing("Hat", {0, 2, 0}, {1, 1, 1}, Body::None, {})}};
    l.objects[1].parent = 0, l.objects[0].model.clear(), l.objects[1].model.clear(), l.objects[0].visible = false;
    TakeStep s{.poses = l.matrices()};
    s.walk = {.feet = {0, 3, 0}, .yaw = pi / 2, .way = TakeWalk::Walks};
    const TakeFigure man(l, "Man", [](size_t) { return std::vector<std::string>{"Idle", "Man_Walk"}; });
    man.put(l, s, 4);
    CHECK(l.objects[0].visible && near(row(s.poses[0], 3), {0, 3, 0}, 1e-4f) && near(row(s.poses[0], 2), {1, 0, 0}, 1e-4f) && near(row(s.poses[1], 3), {0, 5, 0}, 1e-4f))
    CHECK(s.motions.at(0).layers.size() == 1 && s.motions.at(0).layers[0].clip == "Man_Walk" && s.motions.at(0).layers[0].time == 4)
    CHECK(rejects([&] { TakeFigure(l, "Nobody", {}); }))
}
static void switches() { // A ball on a plate lifts a box that sleeps on a platform. Without the ball the platform comes back.
    Level l;
    l.objects = {floorOf(40), thing("Lift", {0, .5f, 0}, {2, .2f, 2}, Body::Fixed, {{"Move", {{"x", 1}, {"y", 3}, {"seconds", 2}, {"channel", 4}}}}),
                 thing("Box", {0, 1.1f, 0}, {1, 1, 1}, Body::Dynamic),
                 thing("Plate", {8, .5f, 0}, {1, 1, 1}, Body::Fixed, {{"Switch", {{"channel", 4}}}}),
                 thing("Ball", {8, 12, 0}, {.5f, .5f, .5f}, Body::Dynamic)};
    l.objects[3].trigger = true;
    l.objects[4].model = "@sphere";
    Physics sim(l);
    Components parts(l, sim);
    auto lift = [&] { return placeOf(sim.matrices()[1]); };
    CHECK(parts.running() == 2)
    run(parts, 60);
    CHECK(!parts.on(4) && near(lift(), {0, .5f, 0}))
    run(parts, 400); // The ball sleeps by then and still holds the plate down.
    CHECK(parts.on(4) && near(lift(), {1, 3.5f, 0}) && near(sim.position(2), {1, 4.1f, 0}, .1f))
    sim.impulse(4, {5000, 0, 0});
    run(parts, 200);
    CHECK(!parts.on(4) && near(lift(), {0, .5f, 0}) && near(sim.position(2), {0, 1.1f, 0}, .15f))
    // The same with a solid plate.
    l.objects[3].trigger = false;
    l.objects[3].transform.scale.y = .2f;
    l.objects[4].model = "@box";
    Physics solid(l);
    Components again(l, solid);
    run(again, 500);
    CHECK(again.on(4) && near(solid.position(2), {1, 4.1f, 0}, .1f))
}
static void platforms() { // The player works a switch, rides, and falls through a platform that vanishes and comes back.
    Level l;
    l.objects = {thing("Ride", {}, {2, .2f, 2}, Body::Fixed, {{"Move", {{"x", 4}, {"y", 0}, {"seconds", 2}, {"wait", 30}}}}),
                 thing("Zone", {4, 1, 0}, {.5f, 1, .5f}, Body::Fixed, {{"Switch", {{"channel", 1}, {"stay", 1}}}}),
                 thing("Trap", {20, 0, 0}, {2, .2f, 2}, Body::Fixed, {{"Vanish", {{"delay", .5f}, {"back", 1}}}}), marker("Flag", {0, 1, 0})};
    l.objects[1].trigger = true;
    l.objects[3].parent = 2;
    Physics sim(l);
    Components parts(l, sim);
    Character who(sim, {0, .1f, 0});
    run(parts, 60, &who);
    CHECK(!parts.on(1) && who.feet().x > .5f && who.floor() == 0u)
    run(parts, 120, &who);
    CHECK(parts.on(1) && near(who.feet(), {4, .1f, 0}, .15f))
    who.place({20, .15f, 0});
    run(parts, 20, &who);
    CHECK(parts.on(1) && parts.hidden().empty() && who.floor() == 2u)
    run(parts, 25, &who);
    CHECK(parts.hidden() == std::set<size_t>({2, 3}) && who.feet().y < 0)
    run(parts, 60, &who);
    CHECK(parts.hidden().empty() && sim.raycast({20, 5, 0}, {0, -1, 0}, 10)->object == 2)
}
static void spinAndPush() { // Spin turns a group with its child. Push throws a ball to a height of v^2 / 2g.
    Level l;
    l.objects = {marker("Hub", {0, 5, 0}, {{"Spin", {{"y", 90}}}}), marker("Arm", {2, 0, 0}),
                 thing("Pad", {}, {2, .2f, 2}, Body::Fixed, {{"Push", {{"y", 7}}}}), thing("Ball", {0, 2, 0}, {.5f, .5f, .5f}, Body::Dynamic),
                 thing("Mixer", {9, 1, 0}, {4, .5f, .5f}, Body::Fixed, {{"Spin", {}}}), thing("Hit", {9, 1, 2}, {.5f, .5f, .5f}, Body::Dynamic),
                 thing("Shelf", {9, .25f, 2}, {1, 1, 1}, Body::Fixed)};
    l.objects[0].model.clear();
    l.objects[1].parent = 0;
    l.objects[3].bounce = l.objects[2].bounce = 0;
    l.objects[3].mass = 5;
    Physics sim(l);
    Components parts(l, sim);
    float top = 0;
    for (int i = 0; i < 120; i++) {
        run(parts, 1), top = i > 40 ? std::max(top, sim.position(3).y) : 0;
        const auto arm = placeOf(sim.matrices()[1]);
        CHECK(i != 59 || near(arm, {0, 5, -2}) || near(arm, {0, 5, 2}))
    }
    CHECK(top > 2.6f && top < 3)                  // .35 + 2.5
    CHECK(!near(sim.position(5), {9, 1, 2}, .2f)) // The arm hit it.
}
static void ownComponent() { // A program's own type: the order of its callbacks, an error, and what the registry refuses.
    static std::string story;
    struct Diary : Behaviour {
        float limit;
        explicit Diary(const Component& c) : limit(c.values.at("limit")) { story += "made "; }
        ~Diary() override { story += "gone "; }
        void start() override { story += world->object(self).name + " "; }
        void update(float) override {
            if (--limit < 0)
                throw std::runtime_error("limit");
            story += "u ";
        }
        void touch(size_t other, bool begin) override { story += (begin ? "+" : "-") + world->object(other).name + " "; }
    };
    ComponentType type{"Diary", "", {{"limit", 100, 0, 100, true}}, ComponentType::Needs::Nothing, makeBehaviour<Diary>};
    registerComponent(type);
    CHECK(rejects([&] { registerComponent(type); }))
    type.name = "two words";
    CHECK(rejects([&] { registerComponent(type); }))
    type.name = "Other", type.fields[0].value = 101;
    CHECK(rejects([&] { registerComponent(type); }))
    size_t faults = scriptProblems().size();
    type.name = "Spin", type.fields[0].value = 1;
    Script taken(type); // Must not throw: scripts register before main.
    CHECK(scriptProblems().size() == faults + 1 && scriptProblems().back().find("Spin") != std::string::npos)
    type.name = "FromFile";
    Script good(type);
    CHECK(scriptProblems().size() == faults + 1 && findComponent("FromFile"))
    CHECK(scriptTemplate("Bounce").find("scriptOf<Code>(\"Bounce\",") != std::string::npos && rejects([] { scriptTemplate("two words"); }))
    { // script.cpp is compiled into this program, so a new script compiles and runs.
        CHECK(readFile(assets / "../tests/script.cpp", true) == scriptTemplate("Sample"))
        Level l;
        l.objects = {thing("Lift", {0, 3, 0}, {1, 1, 1}, Body::Fixed, {{"Sample", {{"height", 1}}}})};
        Physics sim(l);
        Components parts(l, sim);
        steps(parts, 60); // A quarter of a round.
        CHECK(parts.running() == 1 && near(sim.position(0).y, 4, .05f))
    }
    Level l;
    l.objects = {floorOf(9), thing("Box", {0, .5f, 0}, {1, 1, 1}, Body::Dynamic, {{"Spin", {}}})};
    l.objects[0].components = {{"Diary", {{"limit", 2.4f}}}, {"Nowhere", {{"a", 1}}}};
    {
        Physics sim(l);
        Components parts(l, sim);
        CHECK(parts.running() == 1 && !componentProblem(l.objects[1], l.objects[1].components[0]).empty())
        run(parts, 5);
        CHECK(parts.running() == 0)
    }
    CHECK(story == "made Floor u +Box u gone ")
    // Files keep a type that this program does not have.
    l.save("parts.level");
    auto back = Level::load("parts.level");
    CHECK(back.objects[0].components == l.objects[0].components && back.objects[1].components == l.objects[1].components)
    savePrefab(l, 0, "part.prefab");
    CHECK(loadPrefab("part.prefab")[0].components == l.objects[0].components)
    std::ofstream("parts.level", std::ios::app) << "COMPONENTS 1 7 Spin 0\n";
    CHECK(rejects([] { Level::load("parts.level"); }))
    fs::remove("parts.level"), fs::remove("part.prefab");
    for (auto bad : {std::vector<Component>{{"a b", {}}}, {{"Spin", {{"y", NAN}}}}, {{"Spin", {{"", 1}}}}, std::vector<Component>(9, {"Spin", {}})}) {
        l.objects[0].components = bad;
        CHECK(rejects([&] { l.validate(); }))
    }
}
static void motors() { // Motors, springs and breaking joints. The axis of a hinge or slider is Y.
    using Type = BodyJoint::Type;
    auto held = [](Type type, std::vector<Component> with) {
        Level l;
        l.objects = {thing("Arm", {0, 5, 0}, {2, .2f, .2f}, Body::Dynamic, std::move(with)), thing("Plate", {50, 0, 0}, {1, 1, 1}, Body::Fixed, {{"Switch", {{"channel", 4}}}}),
                     thing("Key", {50, 8, 0}, {.5f, .5f, .5f}, Body::Dynamic)};
        l.objects[1].trigger = true, l.objects[0].mass = 2;
        l.objects[0].joints = {{.type = type}};
        return l;
    };
    auto angle = [](Physics& sim) { auto m = sim.matrices()[0]; return std::atan2(-m.m[2], m.m[0]); };
    {
        auto l = held(Type::Hinge, {{"Motor", {{"turn", 90}, {"channel", 4}, {"back", 1}}}});
        l.objects[0].joints[0].limited = true, l.objects[0].joints[0].low = -.5f, l.objects[0].joints[0].high = 1;
        l = saved(l);
        Physics sim(l);
        Components parts(l, sim);
        CHECK(parts.running() == 2)
        run(parts, 12); // 0.2 s. The channel is off: back.
        CHECK(near(std::abs(angle(sim)), .314f, .03f))
        const float sign = angle(sim) < 0 ? 1.f : -1.f; // Of the picture's angle against the joint's.
        run(parts, 60);
        CHECK(near(angle(sim) * sign, -.5f, .03f))
        l.objects[0].components[0].values["channel"] = 0;
        Physics other(l);
        Components on(l, other);
        run(on, 30);
        CHECK(near(angle(other) * sign, .785f, .04f))
        run(on, 600); // Against the limit, until it sleeps.
        CHECK(near(angle(other) * sign, 1, .03f))
    }
    {
        auto l = held(Type::Slider, {{"Motor", {{"slide", 2}, {"force", 200}}}});
        Physics sim(l);
        Components parts(l, sim);
        run(parts, 60);
        CHECK(near(sim.position(0).y, 7, .1f))
        l.objects[0].mass = 50; // 490 N of weight, more than the motor's 200.
        Physics heavy(l);
        Components weak(l, heavy);
        run(weak, 60);
        CHECK(heavy.position(0).y < 4.5f)
    }
    {
        auto l = held(Type::Hinge, {{"Spring", {{"bounces", 1}, {"damping", 1}}}});
        Physics sim(l);
        Components parts(l, sim);
        auto pushed = sim.pose(0);
        pushed.spin = {0, 6, 0};
        sim.pose(0, pushed), sim.impulse(0, {}), run(parts, 10); // v / (e 2 pi f) = .35
        CHECK(std::abs(angle(sim)) > .3f)
        run(parts, 360);
        CHECK(near(angle(sim), 0, .03f))
        l.objects[0].joints[0].type = Type::Rope;
        Physics elastic(l);
        Components hung(l, elastic);
        run(hung, 600);
        CHECK(near(5 - elastic.position(0).y, 9.81f / (4 * pi * pi), .03f)) // g / (2 pi f)^2
    }
    // It hangs with 20 N. A jerk breaks it, and it stays broken after a load.
    auto l = held(Type::Rope, {{"Break", {{"force", 60}}}});
    Physics sim(l);
    Components parts(l, sim);
    run(parts, 15); // Before it sleeps.
    CHECK(near(sim.strain(0), 2 * 9.81f, 1) && sim.joints().size() == 1 && near(sim.position(0).y, 5, .02f))
    sim.impulse(0, {0, -4, 0}), run(parts, 60);
    CHECK(sim.joints().empty() && sim.position(0).y < 4 && sim.strain(0) == 0)
    auto memory = parts.memory({0, 1, 2});
    Physics later(l);
    Components again(l, later, {}, &memory);
    CHECK(later.joints().empty())
    l.objects[0].mass = 7; // Too heavy from the start: 69 N.
    for (auto type : {Type::Weld, Type::Ball, Type::Hinge, Type::Slider, Type::Rope}) {
        l.objects[0].joints[0].type = type, l.objects[0].joints[0].axis = {1, 0, 0};
        for (float force : {60.f, 80.f}) {
            l.objects[0].components[0].values["force"] = force;
            Physics s(l);
            Components p(l, s);
            run(p, 60);
            CHECK(s.joints().empty() == (force == 60))
        }
    }
    l.objects[0].joints.clear();
    CHECK(running(l) == 1) // Only the switch.
}
static void surfaceNumber() { // A number of an own surface, once there and once back.
    Level l;
    l.objects = {marker("Ghost", {}, {{"SurfaceNumberComponent", {{"number", 2}, {"from", 2}, {"to", 6}, {"back", 1}}}})};
    Physics sim(l);
    Components parts(l, sim);
    CHECK(parts.running() == 1)
    auto number = [&] { return parts.tints().at(0).dials[1].value(); };
    run(parts, 30);
    CHECK(near(number(), 4, .15f) && !parts.tints().at(0).dials[0] && !parts.tints().at(0).paints)
    run(parts, 30);
    CHECK(number() > 5.8f)
    run(parts, 30);
    CHECK(near(number(), 4, .3f))
}
static void exits() { // An exit and what goes along with the player: a remembered channel and a script's own value.
    const auto root = freshFolder("exit-test"), game = root / "game", away = root / "away", file = root / "main.level";
    const auto cavePath = root / "sub" / "cave.level";
    fs::create_directory(root / "sub");
    Level cave;
    cave.objects = {floorOf(9), thing("Player start", {1, 0, 0}, {1, 1, 1}, Body::Fixed),
                    thing("Player start 2", {2, 0, 3}, {1, 1, 1}, Body::Fixed, {{"Remember", {}}}), marker("Memory", {}, {{"Remember", {{"channel", 3}}}})};
    cave.objects[2].transform.rotation.y = 1;
    cave.save(cavePath);
    Level l;
    l.objects = {floorOf(9), thing("Gate", {0, 1, 4}, {2, 2, 2}, Body::Fixed, {{"Exit", {{"start", 2}, {"stay", 1}}, "exit-test/sub/cave.level"}}),
                 thing("Plate", {0, .1f, 0}, {2, .2f, 2}, Body::Fixed, {{"Switch", {{"channel", 3}}}, {"Remember", {{"channel", 3}}}}),
                 thing("Lost", {0, 1, -4}, {1, 1, 1}, Body::Fixed, {{"Exit", {}}})};
    l.objects[1].trigger = l.objects[2].trigger = true;
    l.save(file);
    l = Level::load(file);
    CHECK(l.objects[1].components[0].file == cavePath.string() && l.objects[2].components[1].file.empty())
    CHECK(assetDependencies(file).size() == 1)
    Physics sim(l);
    Components parts(l, sim, {{"coins", 7.f}});
    CHECK(parts.running() == 3) // An exit without a level does not run.
    Character who(sim, {0, .1f, 0});
    run(parts, 30, &who);
    CHECK(!parts.leaving() && parts.kept().size() == 2 && parts.kept("coins") == 7 && parts.kept("lives", 3) == 3)
    who.place({0, .1f, 4});
    run(parts, 5, &who);
    CHECK(parts.leaving() && parts.leaving()->start == 2 && parts.leaving()->stay)
    auto next = Level::load(parts.leaving()->level);
    CHECK(!playerStart(next, 5))
    auto start = playerStart(next, 2);
    CHECK(start && near(start->position, {2, 0, 3}) && near(start->yaw, -1, .01f) && near(playerStart(next)->position, {1, 0, 0}))
    CHECK(next.objects[1].body == Body::None && !next.objects[2].visible && next.objects[2].components.empty())
    Physics after(next);
    Components arrived(next, after, parts.kept());
    CHECK(arrived.on(3) && arrived.kept("coins") == 7)
    Physics again(l); // A player who arrives inside an exit stays.
    Components back(l, again);
    Character inside(again, {0, .1f, 4});
    run(back, 60, &inside);
    CHECK(!back.leaving())
    l.objects[1].components[0].file = (game / "level1.level").string();
    l.objects.pop_back();
    CHECK(packLevels({{"game.level", l}, {"level1.level", cave}}, game) == 0)
    // One file with a folder in it. The folder does not have to be there, and other files stay as they are.
    fs::create_directories(game / "Sub");
    fs::copy_file(assets / "beacon.gltf", game / "Sub/Beacon.gltf");
    fs::copy_file(assets / "chime.mp3", game / "chime.mp3");
    write(game / "empty.txt", "");
    const auto pack = root / "all.pack";
    writePack(game, pack);
    openPack(pack, away);
    CHECK(Level::load(away / "game.level").objects.size() == Level::load(game / "game.level").objects.size())
    CHECK(loadSound(away / "chime.mp3").samples.size() == loadSound(assets / "chime.mp3").samples.size())
    CHECK(readModel((away / "sub/BEACON.gltf#mesh0.0").string()).size() == readModel((assets / "beacon.gltf#mesh0.0").string()).size())
    CHECK(readFile(away / "x/../empty.txt").empty() && rejects([&] { readFile(away / "none.txt"); }))
    CHECK(readFile(game / "game.level") == readFile(away / "game.level"))
    uintmax_t loose = 0;
    for (auto& e : fs::recursive_directory_iterator(game))
        loose += e.is_regular_file() ? e.file_size() : 0;
    const auto whole = readFile(pack);
    std::cout << "Packed " << loose << " bytes into " << whole.size() << "\n";
    CHECK(whole.size() < loose * 9 / 10)
    // The bytes of a damaged file do not come out.
    auto bad = whole;
    std::fill(bad.begin() + bad.size() / 20, bad.end(), '\xff');
    write(root / "bad.pack", bad);
    openPack(root / "bad.pack", away);
    CHECK(rejects([&] { readFile(away / "game.level"); }))
    openPack(pack, away);
    for (size_t size : {size_t(0), size_t(7), size_t(20), whole.size() - 1}) {
        write(root / "cut.pack", whole.substr(0, size));
        CHECK(rejects([&] { openPack(root / "cut.pack", away); }))
    }
    fs::rename(game, root / "moved");
    CHECK(fs::exists(Level::load(root / "moved/game.level").objects[1].components[0].file))
    std::ofstream(file, std::ios::app) << "FILES 1\n1 4 \"x\"\n";
    CHECK(rejects([&] { Level::load(file); }))
    fs::remove_all(root);
}
static void regions() { // A region comes, is changed, goes, and is the same when it comes back. Another object that stands in it waits.
    const auto root = freshFolder("world-test");
    Level r;
    r.objects = {floorOf(20), thing("Crate", {0, .5f, 0}, {1, 1, 1}, Body::Dynamic),
                 thing("Plate", {5, .5f, 5}, {1, 1, 1}, Body::Fixed, {{"Switch", {{"channel", 9}, {"stay", 1}}}}),
                 thing("Coin", {-5, .5f, 5}, {1, 1, 1}, Body::Fixed, {{"Vanish", {}}}), thing("Shine", {0, 1, 0}, {.2f, .2f, .2f}),
                 thing("Lift", {-5, .2f, -5}, {1, .2f, 1}, Body::Fixed, {{"Move", {{"y", 4}, {"seconds", 1}, {"channel", 9}}}}),
                 thing("Lamp", {5, 6, -5}, {.5f, .5f, .5f}, Body::Dynamic), thing("Pad", {8, .5f, 8}, {1, 1, 1}, Body::Fixed, {{"Switch", {{"channel", 11}}}}),
                 thing("Weight", {8, .25f, 8}, {.5f, .5f, .5f}, Body::Dynamic), marker("Fan", {0, 4, 0}, {{"Spin", {}}})};
    for (int i : {2, 3, 7})
        r.objects[i].trigger = true;
    r.objects[4].parent = 3;
    r.objects[6].joints = {{.type = BodyJoint::Type::Rope, .rope = {0, 2, 0}}};
    r.save(root / "r.level");
    Level l;
    l.objects = {floorOf(20), marker("A", {100, 0, 0}, {{"Region", {{"distance", 40}}, "world-test/r.level"}}),
                 thing("Guest", {92, 3, 0}, {1, 1, 1}, Body::Dynamic), marker("B", {-100, 0, 0}, {{"Region", {{"distance", 40}}, "world-test/r.level"}}),
                 marker("Bad", {0, 0, 900}, {{"Region", {{"distance", 9}}, "world-test/none.level"}})};
    l.objects[1].model = l.objects[3].model = l.objects[4].model = "";
    l.validate();
    Jobs jobs;
    Physics sim(l);
    Components parts(l, sim);
    Sounds sounds(l, false);
    Regions world(l, sim, parts, sounds, jobs);
    CHECK(hasRegions(l) && !world.update({}, true) && world.loaded() == 0 && l.objects.size() == 5)
    // A speculative load must not publish the region or allocate live slots.
    CHECK(!world.update({56, 0, 0}) && world.loaded() == 0)
    CHECK(!world.update({56, 0, 0}, true) && l.objects.size() == 5)
    CHECK(world.update({70, 0, 0}, true) && world.loaded() == 1 && l.objects.size() == 15 && l.objects[9].parent == 8)
    const size_t crate = 6, coin = 8, lift = 10, lamp = 11, fan = 14;
    CHECK(near(sim.position(crate), {100, .5f, 0}))
    {
        Character who(sim, {100, .1f, 5});
        run(parts, 60, &who);
        who.place({105, .1f, 5}), run(parts, 5, &who);
        CHECK(parts.on(9))
        who.place({95, .1f, 5}), run(parts, 5, &who);
        CHECK(parts.hidden() == std::set<size_t>({coin, coin + 1}))
        sim.impulse(crate, {3, 0, 0}), sim.impulse(lamp, {1, 0, 0});
        run(parts, 200, &who);
        CHECK(parts.on(11) && sim.position(lift).y > 4)
    }
    auto crateAt = sim.position(crate), guestAt = sim.position(2);
    auto fanAt = sim.matrices()[fan];
    CHECK(crateAt.x > 100.5f && guestAt.y < 1)
    CHECK(!world.update({145, 0, 0}) && world.update({160, 0, 0}) && world.loaded() == 0) // It goes later than it comes.
    CHECK(sim.position(2).y < 1 && l.objects[crate].body == Body::None && parts.hidden().empty() && parts.on(9) && parts.on(11) && parts.running() == 3)
    run(parts, 200);
    CHECK(near(sim.position(2), guestAt)) // It did not fall.
    CHECK(!sim.raycast({100, 9, 0}, {0, -1, 0}, 50))
    // Another region takes the same places. Both have the same file, but not the same changes.
    CHECK(world.update({-100, 0, 0}, true) && l.objects.size() == 15 && near(sim.position(crate), {-100, .5f, 0}) && parts.hidden().empty())
    CHECK(world.update({160, 0, 0}) && world.update({100, 0, 0}, true) && world.loaded() == 1 && l.objects.size() == 15)
    CHECK(near(sim.position(crate), crateAt) && parts.hidden() == std::set<size_t>({coin, coin + 1}) && sim.position(lift).y > 4)
    CHECK(same(sim.matrices()[fan], fanAt, .01f))
    for (int i = 0; i < 60; i++) {
        run(parts, 1);
        CHECK(parts.on(9) && parts.on(11) && sim.position(lift).y > 4)
    }
    auto rope = sim.joints();
    CHECK(rope.size() == 1 && near(rope[0].other, {105, 8, -5}, .05f) && near(rope[0].on, rope[0].other, 2.05f)) // It hangs where it hung.
    CHECK(sim.raycast({100, 9, 5}, {0, -1, 0}, 50) && near(sim.position(2), guestAt, .1f))
    { // The player stops in region B, while A with its changes and the guest is away, and goes on in a new program.
        sim.impulse(2, {0, .1f, 0}), run(parts, 60);
        crateAt = sim.position(crate), guestAt = sim.position(2);
        world.update({160, 0, 0}), world.update({-100, 0, 0}, true);
        run(parts, 30);
        Progress p{.game = "1", .level = "a \"b\".level", .feet = {1, 2, 3}, .home = {4, 5, 6}, .yaw = .5f, .kept = {{"gold coins", 7.f}}};
        std::vector<size_t> own{0, 1, 2, 3, 4};
        for (auto i : own)
            p.own.poses.push_back(sim.pose(i));
        p.own.memory = parts.memory(own), p.regions = world.remember();
        p.left = {progressOf("b.level", 5, sim, parts, &world), {.level = "empty.level"}}; // Levels that wait for the player.
        p.left[0].copies = {3};
        p.own.memory.clips[2] = {"walk \"fast\"", 1.5f, .25f, false, 3.5f, 1, {{"run", .5f}}};
        const size_t had = parts.running();
        const auto file = root / "new/p.txt";
        p.save(file);
        CHECK(parts.running() == had && !fs::exists(root / "new/p.txt.new"))
        auto back = Progress::load(file);
        CHECK(back.game == "1" && back.level == p.level && near(back.feet, {1, 2, 3}) && near(back.home, {4, 5, 6}) && back.yaw == .5f && back.kept == p.kept && back.regions.size() == 3)
        const auto &left = back.left, &sent = p.left;
        CHECK(left.size() == 2 && left[0].level == "b.level" && left[0].own.poses.size() == 5 && left[0].regions.size() == 3 && left[0].copies == sent[0].copies)
        CHECK(left[0].own.memory.saved == p.own.memory.saved && left[0].own.memory.clips.empty() && left[1].level == "empty.level" && back.copies.empty())
        const auto& clip = back.own.memory.clips.at(2);
        CHECK(back.own.memory.clips.size() == 1 && clip.clip == "walk \"fast\"" && clip.time == 3.5f && !clip.loop && clip.also.at(0).part == .5f)
        Level l2;
        l2.objects.assign(l.objects.begin(), l.objects.begin() + 5);
        Physics sim2(l2);
        placeBodies(sim2, l2, own, back.own.poses);
        Components parts2(l2, sim2, back.kept, &back.own.memory);
        Sounds sounds2(l2, false);
        Regions world2(l2, sim2, parts2, sounds2, jobs);
        world2.restore(back.regions);
        CHECK(parts2.on(9) && parts2.on(11) && parts2.kept("gold coins") == 7) // Channels of a region that is away.
        run(parts2, 200);
        CHECK(near(sim2.position(2), guestAt)) // Its floor is not there, and it did not fall.
        CHECK(world2.update({100, 0, 0}, true) && near(sim2.position(crate), crateAt) && sim2.position(lift).y > 4)
        CHECK(parts2.hidden() == std::set<size_t>({coin, coin + 1})) // Vanished for ever, which is endless in the file.
        run(parts2, 60);
        CHECK(parts2.on(9) && parts2.on(11) && near(sim2.position(2), guestAt, .1f))
        back.regions.pop_back();
        for (auto& part : back.regions) // As a file of an older version.
            part.rows.clear();
        CHECK(rejects([&] { world2.restore(back.regions); }))
        auto text = readText(file);
        for (size_t cut : {size_t(0), size_t(5), text.size() / 3, text.size() / 2, text.size() - 5}) {
            write(file, text.substr(0, cut));
            CHECK(rejects([&] { Progress::load(file); }))
        }
        CHECK(world.update({160, 0, 0}) && world.update({100, 0, 0}, true))
    }
    sim.impulse(2, {0, 4, 0}), run(parts, 5);
    CHECK(sim.position(2).y > guestAt.y + .1f) // The guest is awake again.
    world.update({0, 0, 900}, true);
    CHECK(world.loaded() == 0 && !world.update({0, 0, 900}, true)) // A missing file is reported once, and the game goes on.
    releaseImports();
    fs::remove_all(root);
}
static void days() { // A day of 24 seconds: the sun rises at +X, the moon follows, the night channel turns on a lamp, and rain comes with a channel.
    Level l;
    l.objects = {marker("Sky", {}, {{"Day", {{"hour", 12}, {"minutes", .4f}, {"channel", 7}}}, {"Weather", {{"channel", 7}, {"fade", 1}, {"rain", .5f}}}})};
    l.lights = {{.intensity = 9, .shadows = true, .channel = 7}, {.intensity = 5}};
    l.sunColor = 0xfff0e0;
    auto back = saved(l);
    CHECK(back.lights[0].shadows && back.lights[0].channel == 7 && !back.lights[1].shadows && near(back.sunColor.b, 224 / 255.f, 1e-5f))
    back.lights[0].channel = 65;
    CHECK(rejects([&] { back.validate(); }))
    Physics sim(l);
    Components parts(l, sim);
    auto now = l;
    auto air = parts.light(now);
    now.validate();
    CHECK(air && air->hour == 12 && air->rain == 0 && air->wet == 0 && now.sun.y > .9f && now.sunlight == l.sunlight && now.lights[0].intensity == 0 && now.lights[1].intensity == 5)
    run(parts, 60 * 5); // 17:00
    parts.light(now);
    CHECK(now.sun.x < -.9f && now.sunlight <= l.sunlight && now.sunColor.b < .8f && now.lights[0].intensity == 0)
    run(parts, 60 * 7); // 24:00
    air = parts.light(now);
    now.validate();
    CHECK(now.sun.y > .9f && now.sunlight < .3f && now.zenith.b < .3f && now.lights[0].intensity == 9 && parts.on(7) && near(air->rain, .5f, 1e-4f) && now.look.fog > 0)
    run(parts, 60 * 8); // 8:00
    air = parts.light(now);
    CHECK(air->wet > .2f && air->wet < .5f && now.sun.x > 0 && now.lights[0].intensity == 0 && air->rain == 0 && now.look.fog == l.look.fog && near(air->hour, 8, .05f))
    CHECK(startAir(l).hour == 12 && startAir(l).rain == 0)
    auto& weather = l.objects[0].components[1].values;
    weather["channel"] = 0;
    CHECK(startAir(l).rain == .5f && startAir(l).wet == .5f && startAir(l).clouds == 0)
    weather = {{"channel", 7}, {"fade", 1}, {"rain", 0}, {"snow", 1}};
    Physics winter(l);
    Components snowy(l, winter);
    run(snowy, 60 * 19); // 7:00, after 12 seconds of snow
    const float most = snowy.light(now)->white;
    run(snowy, 60 * 5); // 12:00
    CHECK(most > .13f && most < .23f && snowy.light(now)->white < most - .03f && snowy.light(now)->wet == 0)
    weather = {{"rain", 0}, {"snow", 1}};
    CHECK(startAir(l).white == 1 && startAir(l).wet == 0)
    weather = {{"rain", 0}, {"clouds", 1}};
    CHECK(startAir(l).clouds == 1 && startAir(l).rain == 0 && startAir(l).wind == .6f)
    auto cloudWay = [&] { // Of 10 seconds.
        Physics windy(l);
        Components sky(l, windy);
        run(sky, 600);
        return sky.light(now)->cloudWay();
    };
    CHECK(std::abs(cloudWay() - 6) < .1)
    weather["wind"] = 5;
    CHECK(std::abs(cloudWay() - 50) < .2 && startAir(l).wind == 5)
    auto clear = l;
    setAir(now, l, startAir(l)), setAir(clear, l, {.hour = 12});
    CHECK(now.sunlight == clear.sunlight && now.look.fog == clear.look.fog)
    setAir(now, l, startAir(l)), setAir(now, l, {}); // The editor's way back.
    CHECK(now.sun.y == l.sun.y && now.zenith.r == l.zenith.r && now.look.fog == l.look.fog && startAir({}).hour < 0)
    l.objects.clear(), l.lights.pop_back(), l.lights[0].channel = 0;
    Physics none(l);
    CHECK(!Components(l, none).light(now))
}
static void cutscenes() { // One waits for a channel, moves its actor, gives a channel, and does not come again. Then a player seen from behind.
    std::ofstream("film-test.sequence") << "length 2\nfade 0 1\nfade 1 0\nshot 0 eye 1 2 3 look 0 1 0 fov 40\nmark 0 Hero at 0 0 4 face 90 play none\n"
                                           "mark 2 Hero at 4 0 4 face 90 play none\nsay 0.5 1 Hero Words\nevent 1 5\nevent 2 6\nevent 2 door\n";
    Level l;
    l.objects = {floorOf(40), marker("Hero", {9, 0, 9}, {{"Avatar", {{"distance", 4}}}}),
                 marker("Film", {}, {{"Cutscene", {{"channel", 3}}, "film-test.sequence"}}), thing("Wall", {0, 2, -8}, {40, 4, 1}, Body::Fixed)};
    Physics sim(l);
    Components parts(sim);
    Character walker(sim, {0, 0, 0});
    auto go = [&](Components& p, int count, Vec3 speed = {}) {
        for (int i = 0; i < count; i++)
            walker.move(speed + Vec3{0, -1, 0}, 1 / 120.f), p.step(1 / 120.f, &walker);
    };
    auto hero = [&]() -> const Transform& { return parts.object(1).transform; };
    CHECK(parts.running() == 2 && !parts.film() && !parts.view(nullptr, 0, 0, 70))
    go(parts, 10);
    auto camera = *parts.view(&walker, 0, 0, 70);
    CHECK(near(hero().position, walker.feet(), .05f) && near(camera.eye.z, -4, .05f) && camera.fov == 70)
    go(parts, 60, {3, 0, 0});
    CHECK(near(wrap(hero().rotation.y + pi / 2), 0, .1f)) // bx turns the other way.
    walker.place({0, 0, -6});
    go(parts, 1);
    CHECK(parts.view(&walker, 0, 0, 70)->eye.z > -7.5f) // In front of the wall.
    parts.send(3, true);
    go(parts, 65);
    CHECK(parts.film() && parts.film()->line && near(parts.film()->black, .5f, .1f) && parts.view(&walker, 0, 0, 70)->fov == 40)
    CHECK(parts.acts(1) && near(hero().position.x, 1, .1f) && !parts.on(5))
    auto middle = parts.memory({0, 1, 2, 3});
    go(parts, 70);
    CHECK(parts.on(5) && !parts.on(6))
    parts.skip();
    go(parts, 2);
    CHECK(!parts.film() && parts.on(6) && !parts.acts(1) && near(hero().position, walker.feet(), .05f))
    Components later(sim, {}, &middle); // Goes on in the middle.
    CHECK(later.film() && !later.on(5))
    go(later, 65);
    CHECK(later.film() && later.on(5))
    Components again(sim, parts.kept()); // The player comes back to the level.
    CHECK(!again.film() && again.on(5) && again.on(6))
    later.remove({2});
    CHECK(!later.film() && later.view(&walker, 0, 0, 70)->fov == 70)
    l.save("film-test.level");
    CHECK(assetDependencies("film-test.level").size() == 1)
    for (auto file : {"film-test.level", "film-test.level.meta", "film-test.sequence", "film-test.sequence.meta"})
        fs::remove(file);
}
static void builtInModels() { // Closed bounds, normals that point out, and a body that rests on the floor.
    const std::map<std::string, size_t> budgets{
        {"@box", 12}, {"@sphere", 360}, {"@bean", 256}, {"@cylinder", 80}, {"@cone", 40},
        {"@pyramid", 6}, {"@ramp", 8}, {"@ring", 384}, {"@circle", 80}, {"@square", 12}, {"@sheet", 2}};
    for (auto& s : builtInShapes) {
        const std::string model = s.model;
        auto mesh = readModel(model);
        CHECK(mesh.size() <= 3 * budgets.at(model))
        for (size_t i = 0; i < mesh.size(); i += 3)
            CHECK(length(cross(mesh[i + 1].pos - mesh[i].pos, mesh[i + 2].pos - mesh[i].pos)) > 1e-8f)
        const auto [low, high] = bounds(mesh);
        CHECK(near(high, -low) && high.x == .5f)
        const Vec3 middle{0, model == "@pyramid" || model == "@ramp" ? -.2f : 0, model == "@ramp" ? .2f : 0};
        for (auto& v : mesh) { // A little way out along the normal is not deeper in the shape.
            CHECK(near(length(v.normal), 1, .001f))
            CHECK(model == "@ring" || dot(v.normal, v.pos - middle) > -.51f)
        }
        Level l;
        l.objects = {floorOf(40), thing(s.name, {0, high.y + .3f, 0}, {1, 1, 1}, Body::Dynamic)};
        l.objects[1].model = model;
        Physics sim(l);
        for (int i = 0; i < 300; i++)
            sim.step(1 / 60.f);
        float y = sim.position(1).y;
        CHECK(y > -.01f && y < 1.2f)
    }
    Level l;
    l.objects = {thing("Ramp", {0, .5f, 0}, {1, 1, 1}, Body::Fixed)};
    l.objects[0].model = "@ramp";
    auto high = Physics(l).raycast({0, 5, .4f}, {0, -1, 0}, 10), low = Physics(l).raycast({0, 5, -.4f}, {0, -1, 0}, 10);
    CHECK(high && low && near(low->distance - high->distance, .8f, .05f))
    // A lying cylinder rolls down 5 degrees, whatever the number of sides that are drawn.
    l.objects = {thing("Slope", {}, {60, 1, 10}, Body::Fixed), thing("Barrel", {0, 1.02f, 0}, {1, 1, 1}, Body::Dynamic)};
    l.objects[0].transform.rotation = {0, 0, 5 * pi / 180}, l.objects[1].transform.rotation = {pi / 2, 0, 0};
    l.objects[1].model = "@cylinder";
    Physics slope(l);
    steps(slope, 600);
    CHECK(std::abs(slope.position(1).x) > 2)
    // A picture becomes blocks: 2 x 1 pixels, one of them clear.
    savePng({2, 1, {255, 0, 0, 255, 0, 0, 0, 0}}, "dots.png");
    auto dots = readModel("dots.png");
    CHECK(dots.size() == 36) // One block.
    for (auto& v : dots)
        CHECK(v.pos.x <= 0 && v.u == .25f)
    fs::remove("dots.png");
}
static void keyframes() { // Text, ways between keys, setting a key, and the component.
    auto k = Keyframes::parse("length 2 # two\nkey 0 move 0 0 0 turn 0 0 0 scale 1 1 1 straight\nkey 1 move 2 0 0 turn 0 90 0 scale 2 1 1 hold\nkey 2 move 0 0 0 turn 0 360 0 scale 1 1 1 smooth\n");
    CHECK(Keyframes::parse(k.text()).text() == k.text())
    CHECK(near(k.sample(.5f).move, {1, 0, 0}) && k.sample(1.9f).move.x == 2 && near(k.sample(5).turn.y, 2 * pi, .001f))
    auto ease = [](const std::string& way, float time) { return Keyframes::parse("length 1\nkey 0 move 0 0 0 turn 0 0 0 scale 1 1 1 " + way + "\nkey 1 move 1 0 0 turn 0 0 0 scale .01 1 1 hold\n").sample(time); };
    CHECK(ease("in", .5f).move.x == .25f && ease("out", .5f).move.x == .75f && ease("over", .7f).move.x > 1.05f && ease("over", .7f).scale.x > 0)
    CHECK(near(ease("bounce", 1 / 2.75f).move.x, 1, .001f) && near(ease("bounce", 1.5f / 2.75f).move.x, .75f, .001f))
    CHECK(near(ease("curve .42 0 .58 1", .5f).move.x, .5f, .001f) && near(ease("curve .25 .1 .25 1", .5f).move.x, .8024f, .001f) && ease("curve 0 2 1 2", .5f).move.x > 1.5f) // As CSS has them.
    CHECK(Keyframes::parse("length 1\nkey 0 move 0 0 0 turn 0 0 0 scale 1 1 1 curve .1 -1 .9 2\n").text().ends_with("curve 0.1 -1 0.9 2\n"))
    for (auto way : {"in", "out", "over", "bounce", "smooth", "curve .4 0 .2 1"})
        CHECK(near(ease(way, 0).move.x, 0, .001f) && near(ease(way, .9999f).move.x, 1, .01f))
    Transform home{{1, 1, 1}, {0, .5f, 0}, {2, 2, 2}};
    auto p = k.pose(home, 1);
    CHECK(near(p.position, {3, 1, 1}) && near(p.scale, {4, 2, 2}))
    CHECK(k.set(home, 1.5f, {{1, 4, 1}, {0, .5f + pi / 2, 0}, {2, 2, 2}}) == 2 && k.keys.size() == 4 && near(k.sample(1.5f).move, {0, 3, 0}))
    CHECK(k.set(home, 1.503f, home) == 2 && k.keys.size() == 4 && near(k.keys[2].move, {}))
    const std::string start = "length 1\nkey 0 move 0 0 0 turn 0 0 0 ";
    for (auto bad : {std::string("key 0 move 0 0 0 turn 0 0 0 scale 1 1 1 hold"), std::string("length 0"), std::string("length 1 2"),
                     std::string("length 1\nkey 2 move 0 0 0 turn 0 0 0 scale 1 1 1 hold"), start + "scale 0 1 1 hold", start + "scale 1 1 1 fast",
                     start + "scale 1 1 1 curve 2 0 1 1", start + "scale 1 1 1 curve .1 0", std::string("length 1\nobject A\nobject A\n"), std::string("length 1\nobject\n")})
        CHECK(rejects([&] { Keyframes::parse(bad); }))
    Keyframes::parse("length 1\nkey 0 move 0 0 0 turn 0 0 0 scale 1 1 1 straight\nkey 1 move 0 4 0 turn 0 0 0 scale 3 1 1 straight\n").save("lift.anim");
    Level l;
    l.objects = {marker("Loop", {}, {{"Animator", {}, "lift.anim"}}), thing("Once", {5, 0, 0}, {1, 1, 1}, Body::Fixed, {{"Animator", {{"loop", 0}, {"channel", 3}}, "lift.anim"}})};
    Physics sim(l);
    Components parts(sim);
    auto height = [&](size_t i) { return parts.object(i).transform.position.y; };
    CHECK(parts.running() == 2)
    run(parts, 90);
    CHECK(near(height(0), 2, .1f) && near(parts.object(0).transform.scale.x, 2, .1f) && height(1) == 0)
    parts.send(3, true), run(parts, 90);
    CHECK(near(height(1), 4, .01f) && near(sim.matrices()[1].m[0], 3, .01f))
    parts.send(3, false), run(parts, 30);
    CHECK(near(height(1), 2, .1f))
    l.save("lift.level");
    CHECK(assetDependencies("lift.level").size() == 1)
    for (auto file : {"lift.level", "lift.level.meta", "lift.anim", "lift.anim.meta"})
        fs::remove(file);
}
static void groupKeyframes() { // One animation for a group: an arm, and the hand in it. A name can have spaces.
    auto k = Keyframes::parse("length 1\nkey 0 move 0 0 0 turn 0 0 0 scale 1 1 1 straight\nkey 1 move 2 0 0 turn 0 0 0 scale 1 1 1 hold\n"
                              "object Left arm\nkey 0 move 0 0 0 turn 0 0 0 scale 1 1 1 straight\nkey 1 move 0 4 0 turn 0 0 0 scale 1 1 1 hold\n"
                              "object Left arm/Hand\nkey 0 move 0 0 0 turn 0 0 0 scale 1 1 1 straight\nkey 1 move 0 0 6 turn 0 0 0 scale 1 1 1 hold\nobject Gone\nkey 0 move 9 9 9 turn 0 0 0 scale 1 1 1 hold\n");
    CHECK(k.parts.size() == 3 && k.parts[1].path == "Left arm/Hand" && Keyframes::parse(k.text()).text() == k.text())
    k.save("group.anim");
    Level l;
    l.objects = {marker("Hand", {}), marker("Robot", {1, 0, 0}, {{"Animator", {}, "group.anim"}}), marker("Left arm", {0, 1, 0}), marker("Hand", {0, 1, 0})};
    l.objects[2].parent = 1, l.objects[3].parent = 2;
    Physics sim(l);
    Components parts(sim);
    run(parts, 30);
    const auto hand = parts.position(3);
    CHECK(parts.running() == 1 && near(hand.x, 2, .05f) && near(hand.y, 4, .1f) && near(hand.z, 3, .1f) && length(parts.position(0)) == 0)
    fs::remove("group.anim"), fs::remove("group.anim.meta");
}
static void oldScriptName() { // A level that was saved with the old name of a script.
    Level l;
    l.objects = {marker("Coin", {}, {{"Collect", {{"need", 3}}}, {"Unknown", {}}})};
    const auto now = saved(l).objects[0].components;
    CHECK(now[0].type == "CollectibleComponent" && now[0].values.at("need") == 3 && now[1].type == "Unknown")
}
static void movingScripts() { // The scripts that come with the engine, with a player and without one.
    Level l;
    l.objects = {floorOf(80), marker("Follow", {0, 1, 8}, {{"FollowComponent", {}}}), marker("Look", {5, 1, 0}, {{"LookAtComponent", {}}}),
                 marker("Orbit", {10, 1, 0}, {{"OrbitComponent", {}}}), marker("Pulse", {12, 1, 0}, {{"PulseComponent", {{"size", 2}}}}),
                 marker("Shake", {14, 1, 0}, {{"ShakeComponent", {}}}), thing("Blink", {16, 1, 0}, {1, 1, 1}, Body::Fixed, {{"BlinkComponent", {}}}),
                 marker("Coin", {-13.5f, 0, 0}, {{"CollectibleComponent", {{"channel", 7}, {"need", 2}}}}),
                 thing("Coin", {-20, 1, 0}, {1, 1, 1}, Body::Dynamic, {{"CollectibleComponent", {{"channel", 7}, {"need", 2}}}}),
                 thing("Door", {0, 1, -2}, {1, 2, .2f}, Body::Fixed, {{"DoorHingeComponent", {}}}),
                 marker("Timer", {}, {{"TimerComponent", {{"seconds", 1}, {"lasts", .5f}, {"channel", 9}}}})};
    l.objects[7].parent = 5; // Under a parent: the place counts, not the numbers.
    Physics sim(l);
    Components parts(sim);
    auto place = [&](size_t i) { return parts.object(i).transform.position; };
    CHECK(parts.running() == 10)
    run(parts, 75);
    CHECK(near(place(1), {0, 1, 8}) && place(9).y == 1 && parts.hidden() == std::set<size_t>{6})
    CHECK(parts.object(4).transform.scale.x > 1 && parts.object(4).transform.scale.x < 2 && near(length(place(3) - Vec3{10, 1, 0}), 2, .01f))
    CHECK(parts.on(9) && near(place(5), {14, 1, 0}, .1f))
    Character walker(sim, {0, 0, 0});
    run(parts, 300, &walker);
    CHECK(near(place(1).z, 1.5f, .05f) && !parts.on(9))
    CHECK(near(wrap(parts.object(2).transform.rotation.y - pi / 2), 0, .05f)) // It looks to -X.
    CHECK(near(place(9).y, 3.5f, .01f) && parts.hidden().contains(7) && parts.kept("taken 7") == 1 && !parts.on(7))
    walker.place({-20, 0, 0});
    run(parts, 60, &walker);
    CHECK(parts.on(7) && parts.kept("taken 7") == 2 && place(9).y == 1)
}
static void playerScripts() { // Those that change the player.
    Level l;
    l.objects = {floorOf(200), marker("Hero", {0, 2, 0}, {{"CharacterMovementComponent", {{"speed", 5}, {"jump", 3}, {"gravity", 25}}}}),
                 thing("Pad", {10, .05f, 0}, {2, .1f, 2}, Body::Fixed, {{"JumpPadComponent", {{"height", 6}}}}),
                 thing("Crate", {10.5f, .8f, 0}, {.5f, .5f, .5f}, Body::Dynamic),
                 thing("Gate A", {20, .5f, 0}, {2, 1, 2}, Body::Fixed, {{"TeleportComponent", {}, "", "Gate B"}}),
                 thing("Gate B", {30, .5f, 0}, {2, 1, 2}, Body::Fixed, {{"TeleportComponent", {}, "", "Gate A"}}),
                 marker("Guard", {0, 1, 50}, {{"PatrolComponent", {{"speed", 5}, {"wait", .5f}}, "", "Post"}}),
                 marker("Post", {5, 1, 50}), marker("Post", {5, 1, 45}),
                 thing("Fire", {40, .05f, 0}, {2, .1f, 2}, Body::Fixed, {{"DamageDealerComponent", {{"amount", 40}, {"every", .5f}}}, {"HealthComponent", {}}}),
                 thing("Box", {50, 1, 1}, {1, 1, 1}, Body::Fixed, {{"DestructibleComponent", {{"hits", 2}, {"channel", 4}}}}),
                 thing("Plate", {60, 1, 0}, {2, .2f, 2}, Body::Fixed, {{"FallingPlatformComponent", {{"delay", .5f}, {"away", 1}}}}),
                 thing("Coin", {70, 1, 3}, {.3f, .3f, .3f}, Body::None, {{"MagnetComponent", {}}})};
    l.objects[1].model = "@bean";
    Level marks = l;
    const auto start = playerStart(marks);
    CHECK(start && near(start->position, {0, 1, 0})) // Its feet.
    Physics sim(l);
    Components parts(sim);
    CHECK(parts.running() == 10 && parts.stride().speed == 5)
    Hero me(sim, parts);
    auto place = [&](size_t i) { return parts.object(i).transform.position; };
    me.wish = {5, 0, 0}, me.play(120);
    CHECK(me.feet().x > 4 && near(place(1), me.feet() + Vec3{0, 1, 0}) && near(wrap(parts.object(1).transform.rotation.y + pi / 2), 0, .05f))
    CHECK(near(place(6), {4.95f, 1, 50}, .1f))
    me.wish = {}, me.jump = true, me.play(180), me.jump = false;
    CHECK(near(me.top, 3, .1f) && me.who.grounded())
    CHECK(near(place(6), {5, 1, 45}, .1f)) // After a wait at the first post.
    CHECK(sim.position(3).y > .3f)
    me.go({10, .2f, 0}), me.play(100);
    CHECK(near(me.top, 6.1f, .15f))
    me.go({20, 1.1f, 0}), me.play(60);
    CHECK(near(me.feet(), {30, 1, 0}, .1f)) // And it stays there.
    me.go({0, 0, 0}), me.play(30), me.go({30, 1.1f, 0}), me.play(60);
    CHECK(near(me.feet(), {20, 1, 0}, .1f))
    me.go({40, .2f, 0}), me.play(40);
    CHECK(parts.kept("health") == 60)
    me.play(120);
    CHECK(parts.kept("health") == 100 && near(me.feet(), me.home, .1f)) // Three times 40.
    me.go({50, 0, 0});
    for (int i = 0; i < 2; i++) {
        CHECK(!parts.hidden().contains(10))
        me.play(5), me.press(Act::Attack, 20);
    }
    CHECK(parts.hidden().contains(10) && parts.on(4))
    me.go({60, 1.2f, 0}), me.play(40);
    CHECK(me.feet().y > 1)
    me.play(100);
    CHECK(me.feet().y < .5f && place(11).y < .9f)
    me.play(120);
    CHECK(place(11).y == 1 && !parts.hidden().contains(11))
    me.go({70, 0, 0}), me.play(60);
    CHECK(near(place(12), {70, .9f, 0}, .05f))
}
static void shootingScripts() { // Those that shoot, bring, carry and count.
    Level l;
    l.objects = {floorOf(400),
                 marker("Hero", {0, 1, 0}, {{"CharacterMovementComponent", {}}, {"DoubleJumpComponent", {}}, {"StaminaComponent", {{"seconds", 1}, {"rest", 1}}}, {"HealthComponent", {}}, {"WeaponComponent", {{"every", .1f}}, "", "Shot"}}),
                 thing("Shot", {0, -9, 0}, {.2f, .2f, .2f}, Body::Dynamic, {{"ProjectileComponent", {}}}),
                 thing("Shot", {0, -9, 0}, {.2f, .2f, .2f}, Body::Dynamic, {{"ProjectileComponent", {}}}),
                 thing("Target", {0, 1, 12}, {2, 2, .3f}, Body::Fixed, {{"DestructibleComponent", {{"hits", 2}, {"channel", 5}}}}),
                 marker("Score", {}, {{"CounterComponent", {{"channel", 5}, {"amount", 10}, {"goal", 10}, {"done", 6}}, "", "score"}}),
                 thing("Bridge", {0, 1, 60}, {1, 1, 1}, Body::Fixed, {{"VisibilityComponent", {{"channel", 6}}}}),
                 thing("Turret", {50, 1, 8}, {1, 1, 1}, Body::Fixed, {{"WeaponComponent", {{"who", 1}, {"every", 5}}, "", "Shell"}, {"PerceptionComponent", {{"channel", 7}, {"angle", 90}}}}),
                 thing("Shell", {0, -9, 0}, {.2f, .2f, .2f}, Body::Dynamic, {{"ProjectileComponent", {{"damage", 30}}}}),
                 marker("Nest", {80, 2, 0}, {{"SpawnerComponent", {{"every", .5f}}, "", "Egg"}}),
                 thing("Egg", {0, -9, 0}, {.5f, .5f, .5f}, Body::Dynamic), thing("Egg", {0, -9, 0}, {.5f, .5f, .5f}, Body::Fixed, {{"DamageDealerComponent", {}}}),
                 thing("Crate", {100, .26f, 1.5f}, {.5f, .5f, .5f}, Body::Dynamic, {{"GrabbableComponent", {}}, {"RespawnComponent", {}}}),
                 thing("Belt", {120, .05f, 0}, {4, .1f, 20}, Body::Fixed, {{"ConveyorBeltComponent", {}}}),
                 thing("Load", {121, .4f, -5}, {.5f, .5f, .5f}, Body::Dynamic),
                 thing("Ladder", {140, 2, .5f}, {1, 4, 1}, Body::Fixed, {{"LadderComponent", {}}}),
                 thing("Drink", {160, 1, 0}, {1, 1, 1}, Body::Fixed, {{"SpeedBoostComponent", {{"speed", 2}, {"seconds", 1}, {"back", 1}}}}),
                 thing("Barrel", {180, .5f, 0}, {1, 1, 1}, Body::Fixed, {{"ExplosionComponent", {{"channel", 9}}}, {"CameraShakeComponent", {{"channel", 9}}}}),
                 thing("Ball", {182, .3f, 0}, {.5f, .5f, .5f}, Body::Dynamic), marker("Sheep", {0, 1, -60}, {{"WanderComponent", {{"wait", 0}, {"speed", 5}}}}),
                 marker("Clock", {}, {{"CountdownTimerComponent", {{"seconds", 3}, {"channel", 10}, {"done", 11}}}}),
                 thing("Rock", {0, -9, 0}, {1, 1, 1}, Body::Fixed), marker("Quarry", {}, {{"SpawnerComponent", {}, "", "Rock"}}),
                 marker("Mine", {190, 1, 0}, {{"SpawnerComponent", {{"every", .5f}, {"wide", 0}, {"deep", 0}}, "", "Gem"}}),
                 thing("Gem", {0, -9, 0}, {.5f, .5f, .5f}, Body::None, {{"CollectibleComponent", {{"channel", 20}, {"need", 9}}}}),
                 marker("Post", {200, 1, 0}, {{"SignComponent", {}, "", "Hello"}})};
    l.objects[1].model = "@bean", l.objects[15].trigger = l.objects[16].trigger = true;
    Physics sim(l);
    Components parts(sim);
    CHECK(parts.running() == 27)
    Hero me(sim, parts);
    auto gone = [&](size_t i) { return parts.hidden().contains(i); };
    auto health = [&] { return parts.kept("health"); };
    auto jump = [&](int count) { me.jump = true, me.press(Act::Jump, count), me.jump = false; };
    me.play(2);
    CHECK(gone(2) && gone(8) && gone(6) && gone(10))
    me.press(Act::Attack, 90);
    CHECK(gone(4) && parts.kept("score") == 10 && parts.on(6) && !gone(6))
    me.play(370);
    CHECK(gone(2) && gone(3) && health() == 100) // The bullets are back, and did not hurt the one who fired.
    jump(25), me.play(5), jump(60);
    CHECK(me.top > 1.4f && me.top < 2.1f)
    me.play(120), jump(90);
    CHECK(near(me.top, 1, .1f)) // The key stays down: one jump.
    me.go({0, 0, 20}), me.play(120), me.wish = {6.5f, 0, 0}, me.play(130);
    CHECK(parts.kept("stamina") < 30 && parts.stride().run == parts.stride().speed)
    me.wish = {}, me.play(150);
    CHECK(parts.kept("stamina") == 100 && parts.stride().run > 6)
    me.go({50, 0, 0}), me.play(100);
    CHECK(health() == 70 && !parts.on(7)) // The turret looks away, and Shoot does not mind.
    me.go({50, 0, 14}), me.play(5);
    CHECK(parts.on(7))
    me.go({80, 0, 5}), me.play(80);
    CHECK(!gone(10) && !gone(11) && sim.position(10).x > 77 && sim.position(10).x < 83)
    me.go({100, 0, 0}), me.play(5), me.keys = {Act::Use}, me.play(60);
    CHECK(sim.position(12).y > .9f && near(sim.position(12).z, 1.6f, .2f))
    me.look = {1, 0, 0}, me.play(60);
    CHECK(near(sim.position(12).x, 101.6f, .2f))
    me.press(Act::Attack, 1), me.keys.clear(), me.play(60);
    CHECK(sim.position(12).x > 103)
    sim.pose(12, {{100, -30, 0}, {0, 0, 0, 1}, {}, {}}), me.play(2);
    CHECK(near(sim.position(12), {100, .26f, 1.5f}, .1f))
    me.go({120, .1f, -5}), me.play(120);
    CHECK(near(me.feet().z, -3, .3f) && sim.position(14).z > -1)
    me.go({140, 0, 0}), me.wish = {0, 0, .5f}, me.play(120);
    const float high = me.feet().y;
    CHECK(high > 2 && high < 2.8f)
    me.wish = {}, me.play(60);
    CHECK(near(me.feet().y, high, .1f))
    me.wish = {0, 0, -.1f}, me.play(60);
    CHECK(me.feet().y < high - 1)
    me.go({160, 0, 0}), me.play(10);
    CHECK(parts.stride().speed == 6.4f && gone(16))
    me.go({165, 0, 0}), me.play(130);
    CHECK(parts.stride().speed == 3.2f && gone(16))
    me.play(120);
    CHECK(!gone(16))
    me.go({180, 0, -2}), me.play(2);
    auto eye = [&] { return parts.view(&me.who, 0, 0, 70)->eye; };
    const auto calm = eye();
    parts.send(9, true), me.play(3);
    CHECK(gone(17) && health() < 70 && health() > 30 && sim.velocity(18).x > 3 && me.velocity.y > 1 && !near(eye() - me.feet(), calm - Vec3{180, 0, -2}, .001f))
    const float strayed = length(parts.object(19).transform.position - Vec3{0, 1, -60});
    CHECK(strayed < 5.1f && strayed > 0)
    parts.send(10, true), me.play(130);
    CHECK(parts.kept("time") == 2 && !parts.on(11))
    me.play(240);
    CHECK(parts.on(11))
    me.go({200, 0, 0}), me.play(2);
    CHECK(!parts.controls().empty())
    me.go({190, 0, 0}), me.play(200);
    CHECK(parts.kept("taken 20") >= 3) // The same gem, again and again.
    me.go({210, 0, 0}), me.play(2);
    CHECK(parts.controls().empty() && parts.running() == 27)
}
static void fightingScripts() { // Those that hurt, move, trade and show.
    const Component life{"HealthComponent", {{"who", 1}, {"most", 50}}};
    const Object stop = marker("Stop", {0, 5, -40});
    Level l;
    l.objects = {floorOf(400),
                 marker("Hero", {0, 1, 0}, {{"CharacterMovementComponent", {}}, {"HealthComponent", {{"shield", 20}, {"armor", 50}, {"after", 1}}}, {"WeaponComponent", {{"every", .1f}, {"magazine", 3}, {"spare", 2}, {"reload", .2f}, {"kick", 2}, {"damage", 20}}}, {"DashComponent", {}}, {"JumpAssistComponent", {}}, {"ClimbingComponent", {}}, {"WallRunComponent", {}}, {"KnockbackComponent", {}}}),
                 thing("Foe", {0, 1, 10}, {1, 2, 1}, Body::Fixed, {{"HealthComponent", {{"who", 1}, {"most", 90}, {"points", 30}, {"channel", 5}}, "", "xp"}, {"LootDropComponent", {{"count", 2}}, "", "Loot"}, {"HitFlashComponent", {}}}),
                 thing("Loot", {0, -9, 0}, {.3f, .3f, .3f}, Body::None, {{"PickupComponent", {{"amount", 5}, {"most", 8}}, "", "coins"}}),
                 thing("Loot", {0, -9, 0}, {.3f, .3f, .3f}, Body::Dynamic, {{"LifetimeComponent", {{"seconds", 1}}}}),
                 marker("Rules", {}, {{"ExperienceComponent", {{"first", 20}}}, {"DamageNumberComponent", {}}, {"InventoryComponent", {{"open", 1}}, "", "coins, sword"}, {"MinimapComponent", {}, "", "Foe, Loot"}, {"CameraZoomComponent", {}}, {"LockOnCameraComponent", {}}}),
                 thing("Shop", {30, 1, 2}, {1, 1, 1}, Body::Fixed, {{"TradeComponent", {{"times", 1}, {"channel", 6}}, "", "coins 5 = sword 1, fame 2.5"}, {"HighlightComponent", {}}, {"WorldMarkerComponent", {}, "", "Shop"}}),
                 thing("Block", {60, .75f, 3}, {6, 1.5f, 2}, Body::Fixed),
                 thing("Wall", {80.8f, 5, 20}, {.5f, 10, 60}, Body::Fixed),
                 thing("Hook", {100, 6, 10}, {.5f, .5f, .5f}, Body::None, {{"GrappleComponent", {}}}),
                 thing("Pool", {120, 2, 0}, {10, 4, 10}, Body::Fixed, {{"WaterVolumeComponent", {}}}),
                 thing("Raft", {123, 1, 0}, {1, .5f, 1}, Body::Dynamic),
                 thing("Moon", {140, 5, 0}, {6, 10, 6}, Body::Fixed, {{"GravityZoneComponent", {{"times", .1f}}}}),
                 thing("Stone", {142, 8, 0}, {.5f, .5f, .5f}, Body::Dynamic),
                 thing("Craft", {150, 1.5f, 20}, {1, .4f, 1}, Body::Dynamic, {{"HoverComponent", {}}}),
                 stop, stop, stop, marker("Cart", {0, 5, -40}, {{"SplineFollowerComponent", {{"speed", 10}, {"loop", 0}}, "", "Stop"}}),
                 thing("Fire", {170, .5f, 0}, {2, 1, 2}, Body::Fixed, {{"StatusEffectComponent", {{"damage", 20}, {"speed", .5f}, {"seconds", 2}}}}),
                 thing("Hunter", {-30, 1, 8}, {1, 2, 1}, Body::Fixed, {{"EnemyAIComponent", {{"radius", 0}, {"channel", 7}, {"angle", 360}}}, life}),
                 thing("Hare", {-60, .5f, 3}, {.5f, .5f, .5f}, Body::None, {{"FleeComponent", {}}}),
                 thing("Bird", {-90, 9, 0}, {.3f, .3f, .3f}, Body::None, {{"FlockingComponent", {}}}), thing("Bird", {-92, 9, 1}, {.3f, .3f, .3f}, Body::None, {{"FlockingComponent", {}}}), thing("Bird", {-91, 10, 2}, {.3f, .3f, .3f}, Body::None, {{"FlockingComponent", {}}}),
                 marker("Lamp", {}, {{"TintComponent", {{"channel", 5}, {"seconds", .1f}}}}),
                 thing("Dummy", {-120, 1, 1.5f}, {1, 2, 1}, Body::Fixed, {life}),
                 thing("Gate", {-120, 1, 60}, {1, 2, 1}, Body::Fixed, {{"TradeComponent", {{"channel", 8}}, "", "sword 1 ="}})};
    l.objects[1].model = "@bean", l.objects[10].trigger = l.objects[12].trigger = l.objects[19].trigger = true;
    l.objects[16].transform.position.x = 10, l.objects[17].transform.position = {10, 5, -30};
    Physics sim(l);
    Components parts(sim);
    CHECK(parts.running() == 37)
    Hero me(sim, parts);
    auto gone = [&](size_t i) { return parts.hidden().contains(i); };
    auto kept = [&](const char* name) { return parts.kept(name); };
    auto shows = [&](const std::string& words) {
        (void)parts.view(&me.who, yawOf(me.look), std::asin(me.look.y), 70);
        auto all = parts.controls();
        return std::any_of(all.begin(), all.end(), [&](auto& c) { return c.second->settings.text.find(words) != words.npos; });
    };
    me.play(2);
    CHECK(kept("ammo") == 3 && kept("spare") == 2 && kept("shield") == 20 && gone(3) && gone(4))
    me.press(Act::Attack, 30);
    CHECK(kept("ammo") == 0 && me.pitch > .1f && shows("20") && parts.tints().contains(2) && !gone(2))
    me.play(30);
    CHECK(kept("ammo") == 2 && kept("spare") == 0)
    me.press(Act::Attack, 30), me.play(30);
    CHECK(kept("ammo") == 0 && gone(2) && parts.on(5) && kept("level") == 2 && kept("xp") == 10 && kept("points") == 1 && kept("next") == 30)
    CHECK(!gone(3) && parts.tints().contains(25))
    me.play(120);
    CHECK(gone(4) && !gone(3))
    me.go({0, 0, 10}), me.play(5);
    CHECK(kept("coins") == 5 && gone(3) && shows("coins   {coins}"))
    me.go({30, 0, 0}), me.play(3), me.press(Act::Use, 3), me.play(3);
    CHECK(kept("coins") == 0 && kept("sword") == 1 && kept("fame") == 2.5f && parts.on(6) && !parts.tints().empty())
    me.play(70);
    CHECK(!parts.on(6))
    // The shield goes first, then half of the rest because of the armor. A dash keeps the player safe.
    me.go({35, 0, 40}), me.play(1), parts.hurt(player, 40, {35, 1, 41}), me.play(2);
    CHECK(kept("shield") == 0 && kept("health") == 90)
    me.play(60);
    CHECK(me.feet().z < 39.5f) // Knocked back.
    me.play(330);
    CHECK(kept("shield") == 20)
    me.go({35, 0, 40}), me.play(1), me.wish = {3.2f, 0, 0}, me.keys = {Act::Dash}, me.play(2), parts.hurt(player, 40, {}), me.play(24), me.keys.clear();
    CHECK(kept("shield") == 20 && kept("health") == 90 && me.feet().x > 37.5f)
    // Onto the block, which is higher than a jump.
    me.go({60, 0, 1}), me.play(5), me.wish = {0, 0, 3.2f}, me.jump = true, me.press(Act::Jump, 100), me.jump = false;
    CHECK(near(me.feet().y, 1.5f, .1f) && me.feet().z > 2)
    // Along the wall without falling, and then off it.
    me.go({80.1f, 3, 0}), me.wish = {0, 0, 6.5f}, me.play(100);
    CHECK(me.feet().y > 2.2f && me.feet().z > 3)
    me.press(Act::Jump, 20);
    CHECK(me.feet().x < 79.5f && me.top > 2.8f)
    me.go({90, 1.5f, 0}), me.play(40), me.press(Act::Jump, 60); // The key goes down before the ground.
    me.go({100, 0, 0}), me.look = unit(Vec3{0, 5.1f, 10}), me.play(3), me.press(Act::Use, 3), me.play(120);
    CHECK(me.top > 5)
    me.go({120, 1, 0}), me.play(480);
    CHECK(near(me.feet().y, 2.7f, .25f) && near(sim.position(11).y, 4, .35f)) // Both swim.
    CHECK(sim.position(13).y > 0 && near(sim.position(14).y, 1.2f, .1f))
    CHECK(near(parts.position(18), {10, 5, -30}, .01f))
    me.go({140, 0, 0}), me.play(3);
    CHECK(near(parts.stride().gravity, 1.8f, .01f))
    me.go({170, 0, 0}), me.play(270);
    CHECK(kept("shield") == 0 && kept("health") < 90 && near(parts.stride().speed, 1.6f, .01f))
    me.go({175, 0, 0}), me.play(300);
    const float before = kept("health");
    me.play(60);
    CHECK(kept("health") == before && near(parts.stride().speed, 3.2f, .01f))
    me.go({-30, 0, 0}), me.play(500);
    CHECK(parts.on(7) && length(flat(parts.position(20) - me.feet())) < 2.2f && kept("health") < before)
    me.go({-60, 0, 0}), me.play(240);
    CHECK(!gone(21) && length(parts.position(21) - Vec3{-60, .5f, 0}) > 6)
    me.play(1300);
    CHECK(!parts.on(7) && near(parts.position(20), {-30, 1, 8}, 1)) // Home again.
    for (int i : {22, 23, 24}) {
        const float away = length(parts.position(i) - Vec3{-91, 9, 1});
        CHECK(away < 16 && away > .01f)
    }
    me.go({-120, 0, -12}), me.play(1);
    me.press(Act::Aim, 20);
    CHECK(parts.view(&me.who, 0, 0, 70)->fov < 36 && shows("( + )"))
    me.go({-120, 0, 58}), me.play(2), me.press(Act::Use, 2), me.play(100);
    CHECK(kept("sword") == 0 && parts.on(8) && parts.running() == 37)
}
static void fistsAndSteps() {
    auto post = [](float x) { return thing("Post", {x, 1, 2}, {.5f, 2, .5f}, Body::Fixed, {{"HealthComponent", {{"who", 1}, {"most", 100}}}}); };
    Level l;
    l.objects = {floorOf(50), post(-2), post(0), post(2), marker("Fists", {}, {{"MeleeComboComponent", {{"every", .1f}, {"angle", 60}}}}),
                 marker("Song", {}, {{"MusicManagerComponent", {{"channel", 3}, {"seconds", .5f}}}}), marker("Boots", {}, {{"FootstepAudioComponent", {}}})};
    l.objects[5].sound.file = l.objects[6].sound.file = "a.wav", l.objects[5].sound.loop = true;
    Physics sim(l);
    Components parts(sim);
    Hero me(sim, parts, {0, .1f, .5f}); // It lands, which is a step too.
    for (int i = 0; i < 6; i++) { // Four hits, of which the third counts twice: 125.
        me.play(10);
        i < 4 ? me.press(Act::Attack, 10) : me.play(10);
    }
    CHECK(!parts.hidden().contains(1) && parts.hidden().contains(2) && !parts.hidden().contains(3))
    parts.sounds(), parts.send(3, true);
    int feet = 0;
    float song = 0;
    me.wish = {0, 0, -3.2f};
    for (int i = 0; i < 120; i++) { // About 3 meters in a second.
        me.play(1);
        for (auto& s : parts.sounds())
            s.object == 5 ? void(song = s.keep ? s.volume : -1) : void(feet++);
    }
    CHECK(song == 1 && feet >= 1 && feet <= 2 && parts.running() == 6)
}
static std::string wav(const char* name, int channels, int rate, int bits, int frames, auto value) { // Its bytes, which are also in the file.
    std::string d;
    auto put = [&](uint32_t v, int bytes) {
        for (int i = 0; i < bytes; i++)
            d += char(v >> (8 * i));
    };
    const int size = frames * channels * bits / 8;
    d += "RIFF", put(uint32_t(36 + size), 4), d += "WAVEfmt ", put(16, 4), put(1, 2), put(uint32_t(channels), 2), put(uint32_t(rate), 4);
    put(uint32_t(rate * channels * bits / 8), 4), put(uint32_t(channels * bits / 8), 2), put(uint32_t(bits), 2), d += "data", put(uint32_t(size), 4);
    for (int i = 0; i < frames; i++)
        for (int c = 0; c < channels; c++)
            put(uint32_t(int64_t(value(i, c) * double(1u << (bits - 1)))) + (bits == 8 ? 128 : 0), bits / 8);
    write(name, d);
    return d;
}
static std::string tone(const char* name = "tone.wav", int seconds = 1, int channels = 1, int rate = 44100) {
    return wav(name, channels, rate, 16, rate * seconds, [](int, int) { return .5; });
}
struct Listener { // A level with its sounds, and an ear in it.
    Physics sim;
    Components parts;
    Sounds sounds;
    Camera ear;
    explicit Listener(const Level& l, Camera ear = {}) : sim(l), parts(l, sim), sounds(l, false), ear(ear) {}
    void update(bool paused = false) { sounds.update(parts, sim.matrices(), ear, paused); }
    std::vector<float> mix(int frames) {
        std::vector<float> out(size_t(frames) * 2);
        sounds.mix(out.data(), frames);
        return out;
    }
    Vec3 hear() { // x: left, y: right. The second block: the first one fades to the new place.
        mix(735);
        const auto out = mix(735);
        return {std::abs(out[1000]), std::abs(out[1001])};
    }
};
static Object speaker(const char* name, Vec3 at, SoundSource sound, std::vector<Component> parts = {}) {
    auto o = marker(name, at, std::move(parts));
    o.sound = std::move(sound);
    return o;
}
static Level radio() { // A radio that plays, a ball that sounds when it lands, and a bell that rings while something is on the plate.
    tone();
    Level l;
    l.objects = {floorOf(40), speaker("Radio", {10, 1, 0}, {.file = "tone.wav", .loop = true}), speaker("Ball", {-5, 3, 0}, {"tone.wav", SoundSource::Start::Touch}),
                 thing("Plate", {-5, .1f, 6}, {2, .2f, 2}, Body::Fixed, {{"Switch", {{"channel", 7}}}}), speaker("Bell", {0, 1, 0}, {"tone.wav", SoundSource::Start::Channel, true, 7, .5f, 0})};
    l.objects[2].body = Body::Dynamic;
    return l;
}
static void soundFiles() {
    const auto whole = tone();
    CHECK(loadSound("tone.wav").samples.size() == 88200 && near(loadSound("tone.wav").samples[999], 16384, 3))
    for (int bits : {8, 24, 32}) {
        wav("other.wav", 2, 22050, bits, 1000, [](int, int c) { return c ? -.25 : .5; });
        auto clip = loadSound("other.wav");
        CHECK(clip.samples.size() == 4000 && near(clip.samples[2000], 16384, 200) && near(clip.samples[2001], -8192, 200))
    }
    for (const bool alaw : {false, true}) { // Two kinds with 8 bits for 16: the loudest, the most quiet, and one between.
        auto bytes = wav("other.wav", 1, 44100, 8, 3, [](int, int) { return 0.; });
        bytes[20] = alaw ? 6 : 7;
        const std::string loud = alaw ? "\xaa\xd5\x80" : "\x80\xff\x9f";
        bytes.replace(44, 3, loud);
        write("other.wav", bytes);
        const auto clip = loadSound("other.wav");
        std::cout << (alaw ? "A-law " : "mu-law ") << clip.samples[0] << " " << clip.samples[2] << " " << clip.samples[4] << "\n";
        CHECK(clip.samples.size() == 6 && near(clip.samples[0], alaw ? 32256 : 32124, 2) && near(clip.samples[2], alaw ? 8 : 0, 2) && near(clip.samples[4], alaw ? 5504 : 8316, 2))
    }
    // Half the rate: a tone of 5 kHz keeps its strength also between the samples of the file.
    wav("other.wav", 1, 22050, 16, 2205, [](int i, int) { return .5 * std::sin(i * 2 * 3.14159265 * 5000 / 22050); });
    auto clip = loadSound("other.wav");
    double power[2]{};
    for (size_t i = 100; i + 100 < clip.samples.size() / 2; i++)
        power[i % 2] += double(clip.samples[i * 2]) * clip.samples[i * 2];
    CHECK(std::sqrt(power[1] / power[0]) > .9) // Straight lines: .76.
    for (auto bad : {std::string(), std::string("RIFF"), whole.substr(0, 30), whole.substr(0, 44), "x" + whole}) {
        write("other.wav", bad);
        CHECK(rejects([] { loadSound("other.wav"); }))
    }
    write("other.wav", whole.substr(0, 1044)); // Cut short: plays what is there.
    CHECK(loadSound("other.wav").samples.size() == 1000)
    fs::remove("tone.wav"), fs::remove("other.wav");
    for (auto f : {"hum.wav", "knock.wav"}) // The samples in the engine.
        CHECK(loadSound(assets / f).samples.size() > 10000)
    for (auto f : {"noise.mp3", "noise.flac", "empty.m4a", "noise.ogg"}) {
        write(f, f[0] == 'e' ? "" : "This is a text.");
        CHECK(rejects([&] { loadSound(f); }))
        fs::remove(f);
    }
    CHECK(rejects([] { loadSound("missing.mp3"); }))
}
static void compressedSounds() {
    // Four notes, the right side half as loud. On another thread, as in a job.
    const auto fixtures = assets / "../tests";
    for (auto [file, seconds] : {std::pair{assets / "chime.mp3", 2.}, {fixtures / "chime.m4a", .5}, {fixtures / "chime.flac", .5}, {fixtures / "chime.ogg", .5}}) {
        auto clip = std::async(std::launch::async, [&] { return loadSound(file); }).get();
        double left = 0, right = 0;
        for (size_t i = 0; i < clip.samples.size(); i += 2)
            left += std::abs(clip.samples[i]), right += std::abs(clip.samples[i + 1]);
        CHECK(std::abs(double(clip.samples.size()) / 88200 - seconds) < .1 && left / double(clip.samples.size()) > 300 && std::abs(right / left - .5) < .03)
    }
    // Our own decoder against the sound without loss.
    const auto a = loadSound(fixtures / "chime.flac"), b = loadSound(fixtures / "chime.ogg");
    double off = 0, all = 0;
    for (size_t i = 0; i < std::min(a.samples.size(), b.samples.size()); i++)
        off += std::pow(double(a.samples[i]) - b.samples[i], 2), all += std::pow(double(a.samples[i]), 2);
    std::cout << "Vorbis: part of the sound that differs " << off / all << ", lengths " << a.samples.size() << " " << b.samples.size() << "\n";
    CHECK(off < all * .01 && a.samples.size() == b.samples.size())
    const auto whole = readFile(fixtures / "chime.ogg");
    for (size_t i = 1; i < 60; i++) { // A broken file gives an error or a sound, and nothing worse.
        auto bad = whole.substr(0, i % 2 ? whole.size() : whole.size() * i / 60);
        for (size_t k = i * 37; k < bad.size(); k += 997)
            bad[k] = char(bad[k] ^ char(1 << i % 8));
        write("bad.ogg", bad);
        (void)throws<std::runtime_error>([] { loadSound("bad.ogg"); });
    }
    fs::remove("bad.ogg");
}
static void longMusic() {
    { // It does not hold up the level. It begins when it is there.
        tone("long.wav", 60, 2);
        Level l;
        l.objects = {speaker("Music", {}, {.file = "long.wav", .loop = true, .reach = 0})};
        Listener at(l);
        const auto began = std::chrono::steady_clock::now();
        Sounds sounds(l, false);
        const double wait = since(began);
        auto update = [&](Sounds& s) {
            s.update(at.parts, at.sim.matrices(), {});
            std::this_thread::sleep_for(std::chrono::milliseconds(5));
        };
        bool heard = false;
        for (int i = 0; i < 1000 && !heard; i++) {
            update(sounds);
            std::vector<float> out(1470);
            sounds.mix(out.data(), 735);
            heard = out[1000] > .3f;
        }
        std::cout << "A minute of music held up the start for " << wait << " ms\n";
        CHECK(heard && sounds.playing() == 1 && wait < 100)
        write("long.wav", std::string(2'000'000, 'x')); // Not a sound: the level goes on without it.
        Sounds broken(l, false);
        for (int i = 0; i < 1000 && broken.playing(); i++)
            update(broken);
        CHECK(broken.playing() == 0)
        fs::remove("long.wav");
    }
    // Music that ends, at another rate, and a second sound of the same object. All of the music comes, one time.
    tone("song.wav", 30, 1, 22050), wav("knock.wav", 1, 44100, 16, 4410, [](int, int) { return .2; });
    Level l;
    l.objects = {speaker("Music", {}, {.file = "song.wav", .reach = 0}, {{"ExtraSound", {{"start", 2}, {"channel", 9}, {"reach", 0}}, "knock.wav"}})};
    Listener at(l);
    size_t loud = 0, both = 0;
    at.parts.step(1 / 60.f), at.update();
    CHECK(at.sounds.playing() == 1)
    for (int i = 0; i < 20000 && at.sounds.playing(); i++) {
        if (loud > 44100 * 10 && !both)
            at.parts.send(9, true), at.parts.step(1 / 60.f), at.update();
        const auto out = at.mix(4410);
        size_t some = 0;
        for (size_t k = 0; k < out.size(); k += 2)
            some += out[k] > .3f, both += out[k] > .6f;
        loud += some;
        if (some < 4000)
            std::this_thread::sleep_for(std::chrono::milliseconds(1)); // The reader is behind: this goes much faster than time.
    }
    std::cout << "Music of 30 s played for " << double(loud) / 44100 << " s, with the other sound for " << double(both) / 44100 << " s\n";
    CHECK(std::abs(double(loud) / 44100 - 30) < .2 && std::abs(double(both) / 44100 - .1) < .02 && at.sounds.playing() == 0)
    fs::remove("song.wav"), fs::remove("knock.wav");
}
static void pitches() { // Twice as fast is over in half the time, and at a third of the way between two samples it has a third of their step.
    wav("ramp.wav", 1, 44100, 16, 44100, [](int i, int) { return i / 44100. * .9; });
    Level l;
    l.objects = {speaker("Ramp", {}, {.file = "ramp.wav", .start = SoundSource::Start::Script, .reach = 0})};
    auto after = [](Listener& at, int frames) { return at.mix(frames)[size_t(frames) * 2 - 2]; };
    Listener at(l);
    at.update();
    for (float pitch : {.5f, 1.f, 1.5f}) {
        at.sounds.play(0, 1, 0, pitch);
        CHECK(near(after(at, 22050), pitch * .45f, .001f) && at.sounds.playing() == 1)
        after(at, int(22050 * (2 / pitch - 1)) + 2);
        CHECK(at.sounds.playing() == 0)
    }
    at.parts.play(0, 1, 0, 1), at.parts.loudness(0, 1, 2); // A script changes the pitch of a sound that plays, and its loudness alone.
    at.update();
    at.parts.loudness(0, 1);
    at.update();
    CHECK(near(after(at, 11025), .45f, .001f))
    l.objects[0].sound.vary = .2f;
    std::set<float> heights;
    for (int i = 0; i < 20; i++) {
        Listener again(l);
        again.update();
        for (int k = 0; k <= i; k++)
            again.sounds.play(0), after(again, 60000);
        again.sounds.play(0);
        heights.insert(after(again, 22050));
    }
    CHECK(heights.size() > 15 && *heights.begin() > .359f && *heights.rbegin() < .541f && *heights.rbegin() - *heights.begin() > .08f)
    fs::remove("ramp.wav");
}
static void hearing() { // Where a sound comes from.
    Listener at(radio(), {.eye = {0, 1, 0}, .target = {0, 1, 1}});
    auto hear = [&](bool paused = false) { return at.update(paused), at.hear(); };
    auto side = hear(); // 10 m to the right, of 20.
    CHECK(at.sounds.playing() == 1 && side.y > .1f && side.x < .001f)
    at.ear.target = {1, 1, 0}; // Now it is ahead.
    auto ahead = hear();
    CHECK(near(ahead.x, ahead.y, .001f) && near(ahead.x, .125f, .003f))
    at.ear.eye.x = 5;
    CHECK(hear().x > ahead.x * 2)
    at.ear.eye.x = -11;
    CHECK(hear().x == 0 && at.sounds.playing() == 1)
    at.ear.eye.x = 5;
    CHECK(hear(true).x == 0 && at.sounds.playing() == 1) // Paused.
    CHECK(hear().x > .1f)
    fs::remove("tone.wav");
}
// The sound of a forest is as loud everywhere in its box, and gets less from its nearest side. One from its middle is not. The box is turned.
static void wideSounds() {
    tone();
    auto hear = [](float box, Vec3 at) {
        auto forest = marker("Forest", {}, {{"ExtraSound", {{"loop", 1}, {"reach", 6}, {"box", box}}, "tone.wav"}});
        forest.transform.scale = {4, 4, 20}, forest.transform.rotation.y = pi / 2; // Long along x.
        Listener ear(Level{.objects = {forest}}, {.eye = at, .target = at + Vec3{0, 0, 1}});
        ear.parts.step(1 / 60.f), ear.update();
        const auto h = ear.hear();
        return h.x + h.y;
    };
    const float middle = hear(1, {}), inside = hear(1, {8, 0, 0}), outside = hear(1, {13, 0, 0}), beside = hear(1, {8, 0, 5}), gone = hear(1, {17, 0, 0}), point = hear(0, {8, 0, 0});
    std::cout << "a wide sound in the middle " << middle << ", at its end " << inside << ", 3 m past that " << outside << ", 3 m beside it " << beside << ", 7 m away " << gone << ", from one point " << point << "\n";
    CHECK(middle > .1f && near(inside, middle, .01f) && outside > 0 && outside < middle / 2 && beside > 0 && beside < middle / 2 && gone == 0 && point == 0)
}
static void echoes() { // A knock in a hall is there for 2 s, and 60 dB softer then. Outside there is nothing after it.
    wav("knock-once.wav", 1, 44100, 16, 2205, [](int i, int) { return i * 7919 % 101 / 50. - 1; });
    auto level = [&](float ear, double from) { // How loud it is then, for 50 ms.
        Level l;
        l.objects = {thing("Hall", {0, 2, 0}, {10, 6, 10}, Body::None, {{"Echo", {{"seconds", 2}, {"strength", 1}}}}), speaker("Knock", {ear + 1, 1, 0}, {"knock-once.wav"})};
        Listener at(l, {.eye = {ear, 1, 0}, .target = {ear, 1, 1}});
        double sum = 0;
        for (int block = 0; block < int((from + .05) * 60); block++) {
            at.update();
            for (float v : at.mix(735))
                sum += block >= int(from * 60) ? double(v) * v : 0;
        }
        return std::sqrt(sum / (3 * 735 * 2));
    };
    const double early = level(0, .2), late = level(0, 1.2), end = level(0, 2.2);
    std::cout << "Echo of a knock: " << early << ", " << late << " after 1 s and " << end << " after 2 s\n";
    CHECK(early > .005 && late < early / 15 && late > early / 80 && end < early / 300 && level(20, .2) == 0)
    fs::remove("knock-once.wav");
}
static void muffledSounds() { // A wall between the ear and the radio.
    tone(), wav("buzz.wav", 1, 44100, 16, 44100, [](int i, int) { return i / 4 % 2 ? .5 : -.5; }); // 5.5 kHz.
    auto loudest = [&](bool rule, bool wall, const char* file, float edge = 0) { // edge: how far the wall goes past the way on one side. 0: far.
        Level l;
        l.objects = {thing("Wall", {5, 1, edge ? edge - 20 : 0}, {.5f, 40, 40}, wall ? Body::Fixed : Body::Dynamic), speaker("Radio", {10, 1, 0}, {.file = file, .loop = true}), marker("Rule", {})};
        if (rule)
            l.objects[2].components = {{"Muffle", {{"through", .25f}}}};
        Listener at(l, {.eye = {0, 1, 0}, .target = {1, 1, 0}});
        at.parts.step(1 / 120.f), at.update(), at.mix(735);
        const auto out = at.mix(735);
        return *std::max_element(out.begin() + 700, out.end());
    };
    const float free = loudest(false, true, "tone.wav"), dull = loudest(true, true, "tone.wav");
    CHECK(near(dull, free / 4, .003f) && near(loudest(true, false, "tone.wav"), free, .003f))
    CHECK(loudest(true, true, "buzz.wav") < loudest(false, true, "buzz.wav") / 12) // Treble loses more.
    const float end = loudest(true, true, "tone.wav", .1f), near1 = loudest(true, true, "tone.wav", .9f), near2 = loudest(true, true, "tone.wav", 2.1f), past = loudest(true, true, "tone.wav", -.1f);
    std::cout << "sound free/at an end/.9 m/2.1 m/past it/behind the wall " << free << " " << end << " " << near1 << " " << near2 << " " << past << " " << dull << "\n";
    CHECK(end > free * .85f && end < free - .003f && near(near1, end, .003f) && near2 < near1 - .05f * free && near2 > dull + .05f * free && near(past, free, .003f)) // Around its end.
    fs::remove("tone.wav"), fs::remove("buzz.wav");
}
// The sound pressure on a stiff ball where the angle to the sound is angle, compared to no ball: the exact sum of Rayleigh, for far sounds.
static double onBall(double frequency, double angle) {
    using C = std::complex<double>;
    const double m = 2 * 3.14159265358979 * frequency * .0875 / 343, x = std::cos(angle);
    C h0 = std::exp(C(0, m)) / C(0, m), h1 = h0 * C(1 / m, -1), sum = 0, turn(0, -1); // Spherical Hankel functions, of the order n and the next.
    turn = 1;
    double p0 = 1, p1 = x; // Legendre polynomials.
    for (int n = 0; n < 60; n++) {
        const C slope = double(n) / m * h0 - h1;
        sum += turn * double(2 * n + 1) * p0 / slope;
        turn *= C(0, -1);
        const C h2 = double(2 * n + 3) / m * h1 - h0;
        h0 = h1, h1 = h2;
        const double p2 = ((2 * n + 3) * x * p1 - (n + 1) * p0) / (n + 2);
        p0 = p1, p1 = p2;
        if (std::abs(h0) > 1e200)
            break;
    }
    return std::abs(sum) / (m * m);
}
static void headphones() { // Time and level between the ears, front and behind, above, and a way around the head.
    wav("click.wav", 1, 44100, 16, 6000, [](int i, int) { return i == 3000 ? .9 : 0; });
    struct Ears {
        std::array<std::vector<double>, 2> wave;
        double time(int e) const { // Of the first peak, between two samples.
            const auto& w = wave[size_t(e)];
            const auto k = size_t(std::ranges::max_element(w, {}, [](double v) { return std::abs(v); }) - w.begin());
            const double a = std::abs(w[k - 1]), b = std::abs(w[k]), c = std::abs(w[k + 1]);
            return double(k) + (a - c) / (2 * (a - 2 * b + c));
        }
        double level(int e, double frequency) const {
            std::complex<double> sum = 0;
            for (size_t k = 0; k < wave[size_t(e)].size(); k++)
                sum += wave[size_t(e)][k] * std::exp(std::complex<double>(0, -2 * 3.14159265358979 * frequency / 44100 * double(k)));
            return std::abs(sum);
        }
    };
    auto listen = [&](Vec3 way) {
        Level l;
        l.objects = {speaker("Click", way * 5, {"click.wav"})};
        Listener at(l, {.eye = {}, .target = {0, 0, 1}});
        at.sounds.headphones(true);
        Ears out;
        for (int block = 0; block < 6; block++) {
            at.update();
            const auto heard = at.mix(735);
            for (size_t k = 0; k < heard.size() && block > 3; k++)
                out.wave[k % 2].push_back(heard[k]);
        }
        return out;
    };
    double worstTime = 0, worstLevel = 0, fromBall = 0;
    for (int degrees = 10; degrees <= 90; degrees += 10) {
        const double a = degrees * 3.14159265358979 / 180;
        const auto ears = listen({float(std::sin(a)), 0, float(std::cos(a))});
        const double time = (ears.time(0) - ears.time(1)) / 44100, formula = .0875 / 343 * (a + std::sin(a)); // Woodworth.
        worstTime = std::max(worstTime, std::abs(time / formula - 1));
        for (double f : {500., 1000., 2000., 4000., 8000.}) { // Brown and Duda.
            auto shade = [&](double angle) {
                const std::complex<double> s(0, 2 * 3.14159265358979 * f), edge = 2 * 343 / .0875;
                return std::abs(((1.05 + .95 * std::cos(angle * 1.2)) * s + edge) / (s + edge));
            };
            const double near0 = 3.14159265358979 / 2 - a, far0 = 3.14159265358979 / 2 + a, measured = ears.level(1, f) / ears.level(0, f);
            worstLevel = std::max(worstLevel, std::abs(measured / (shade(near0) / shade(far0)) - 1));
            fromBall = std::max(fromBall, std::abs(20 * std::log10(measured / (onBall(f, near0) / onBall(f, far0)))));
        }
    }
    std::cout << "between the ears: time within " << worstTime * 100 << " %, level within " << worstLevel * 100 << " % of the formulas, and " << fromBall << " dB of the exact ball\n";
    CHECK(worstTime < .1 && worstLevel < .1)
    const auto ahead = listen({0, 0, 1}), behind = listen({0, 0, -1}), above = listen({0, 1, 0}), below = listen({0, -1, 0});
    auto apart = [&](const Ears& a, const Ears& b) { // The largest difference in dB, of the shape and not the loudness.
        double most = -1e9, least = 1e9;
        for (double f = 500; f < 14000; f += 500) {
            const double d = 20 * std::log10(a.level(0, f) / b.level(0, f));
            most = std::max(most, d), least = std::min(least, d);
        }
        return most - least;
    };
    std::cout << "ahead to behind/above/below " << apart(ahead, behind) << " " << apart(ahead, above) << " " << apart(ahead, below) << ", above to behind " << apart(above, behind) << " dB\n";
    CHECK(apart(ahead, behind) > 4 && apart(ahead, above) > 4 && apart(ahead, below) > 4 && apart(above, behind) > 4)
    CHECK(near(float(ahead.level(0, 3000)), float(ahead.level(1, 3000)), .001f))
    // Two times around the head in a second: a click would be a sharp bend in the wave.
    wav("hum300.wav", 1, 44100, 16, 44100, [](int i, int) { return .5 * std::sin(i * 2 * 3.14159265358979 * 300 / 44100); });
    Level l;
    l.objects = {speaker("Hum", {0, 0, 4}, {.file = "hum300.wav", .loop = true})};
    Listener at(l, {.eye = {}, .target = {0, 0, 1}});
    at.sounds.headphones(true);
    std::array<std::vector<float>, 2> heard;
    for (int block = 0; block < 180; block++) {
        const float a = float(block) * 2 * pi / 30;
        at.ear.target = {std::sin(a), std::sin(a * .37f), std::cos(a)};
        at.update();
        const auto out = at.mix(735);
        for (size_t k = 0; k < out.size() && block > 2; k++)
            heard[k % 2].push_back(out[k]);
    }
    float bend = 0, most = 0;
    for (auto& w : heard)
        for (size_t k = 1; k + 1 < w.size(); k++)
            bend = std::max(bend, std::abs(w[k - 1] - 2 * w[k] + w[k + 1])), most = std::max(most, std::abs(w[k]));
    const float smooth = most * std::pow(2 * pi * 300 / 44100, 2.f);
    std::cout << "around the head: the sharpest bend is " << bend / smooth << " of that of the plain hum\n";
    CHECK(most > .1f && bend < smooth * 2.5f)
    fs::remove("click.wav"), fs::remove("hum300.wav");
}
static void soundWays() { // Two rooms with a door between them. The ear is in one, and a radio in the other.
    wav("hiss.wav", 1, 44100, 16, 44100, [](int i, int) { return double(i * 7919ll % 10007) / 10007 - .5; });
    auto rooms = [&](int radios) {
        Level l;
        auto wall = [&](const char* name, Vec3 at, Vec3 size) { l.objects.push_back(thing(name, at, size, Body::Fixed)); };
        wall("Floor", {5, -.25f, 0}, {20.5f, .5f, 20.5f}), wall("Roof", {5, 3.25f, 0}, {20.5f, .5f, 20.5f});
        wall("West", {-5, 1.5f, 0}, {.3f, 3, 20}), wall("East", {15, 1.5f, 0}, {.3f, 3, 20}), wall("South", {5, 1.5f, -10}, {20, 3, .3f}), wall("North", {5, 1.5f, 10}, {20, 3, .3f});
        wall("Between", {5, 1.5f, -3.6f}, {.2f, 3, 12.8f}), wall("Between 2", {5, 1.5f, 6.8f}, {.2f, 3, 6.4f}), wall("Over the door", {5, 2.6f, 3.2f}, {.2f, .8f, .8f}); // The hole: z 2.8 to 3.6, 2.2 m high.
        l.objects.push_back(thing("Door", {5, 1.1f, 5}, {.15f, 2.2f, .9f}, Body::Fixed, {{"SoundGroup", {}}})); // Beside its hole.
        l.objects.push_back(marker("Rule", {}, {{"Muffle", {{"through", .1f}}}}));
        for (int i = 0; i < radios; i++)
            l.objects.push_back(speaker("Radio", {8 + float(i % 6), 1, -4 + float(i / 6)}, {.file = "hiss.wav", .loop = true, .reach = 30}));
        return l;
    };
    auto listen = [&](Listener& at, int blocks) { // How loud the left and the right are at the end.
        Vec3 sum{};
        for (int k = 0; k < blocks; k++) {
            at.parts.step(1 / 120.f), at.parts.step(1 / 120.f), at.update();
            const auto out = at.mix(735);
            for (size_t i = 0; i < out.size() && k + 6 >= blocks; i += 2)
                sum = sum + Vec3{out[i] * out[i], out[i + 1] * out[i + 1], 0};
        }
        return Vec3{std::sqrt(sum.x / (6 * 735)), std::sqrt(sum.y / (6 * 735)), 0};
    };
    const auto l = rooms(1);
    const size_t door = 9;
    Listener at(l, {.eye = {1, 1.6f, -4}, .target = {2, 1.6f, -4}}); // The radio is straight ahead, behind the wall. The door is on the left.
    const auto open = listen(at, 90);
    at.sim.place(door, {5, 1.1f, 3.2f});
    const auto closed = listen(at, 60);
    at.sim.place(door, {5, 1.1f, 5});
    const auto again = listen(at, 60);
    std::cout << "two rooms, left and right: open " << open.x << " " << open.y << ", closed " << closed.x << " " << closed.y << ", open again " << again.x << " " << again.y << "\n";
    CHECK(open.x > open.y * 1.5f && near(closed.x, closed.y, closed.x * .05f)) // From the door, and through the wall.
    CHECK(open.x + open.y > (closed.x + closed.y) * 2 && near(again.x, open.x, open.x * .1f) && near(again.y, open.y, open.y * .1f))
    Level flat; // A 2D level: a wall with its end 3 m above, or without one.
    flat.objects = {thing("Wall", {5, -8.5f, 0}, {.5f, 23, 1}, Body::Fixed), marker("Rule", {}, {{"Muffle", {{"through", .1f}}}}), speaker("Radio", {10, 0, 0}, {.file = "hiss.wav", .loop = true, .reach = 30})};
    Listener over(flat, {.eye = {0, 0, -10}, .target = {0, 0, 0}, .ortho = 8});
    flat.objects[0].transform.scale.y = 200;
    Listener none(flat, over.ear);
    const auto past = listen(over, 60), shut = listen(none, 60);
    CHECK(past.x > shut.x * 2 && past.y > past.x * 1.1f)
    // The same with 32, headphones and an ear that walks.
    Listener many(rooms(32), {.eye = {1, 1.6f, -4}, .target = {2, 1.6f, -4}});
    many.sounds.headphones(true);
    listen(many, 30);
    double worst = 0, all = 0;
    for (int k = 0; k < 300; k++) {
        many.parts.step(1 / 60.f);
        many.ear.eye.z = many.ear.target.z = -4 + float(k) * .02f;
        const auto places = many.sim.matrices();
        const auto from = std::chrono::steady_clock::now();
        many.sounds.update(many.parts, places, many.ear), many.mix(735);
        const double took = std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - from).count();
        worst = std::max(worst, took), all += took;
    }
    std::cout << "32 sounds for headphones around walls: " << all / 50 << " % of a core, at most " << worst << " ms in a frame\n"; // 300 frames are 5000 ms.
    CHECK(many.sounds.playing() == 32 && all / 50 < 10)
    fs::remove("hiss.wav");
}
static void knocks() { // What starts a sound.
    const auto l = radio();
    Listener at(l);
    auto& parts = at.parts;
    int first = -1;
    float force = 0;
    parts.sounds();
    for (int i = 0; i < 360; i++) {
        parts.step(1 / 120.f);
        for (auto& e : parts.sounds())
            if (e.object == 2 && first < 0)
                first = i, force = e.volume;
    }
    CHECK(first > 60 && first < 100 && force == 1)         // Falls 2.5 m: 7 m/s.
    at.sim.impulse(2, {0, 1.6f * l.objects[2].mass, 0}); // A small hop makes a softer sound.
    force = 0;
    for (int i = 0; i < 120; i++) {
        parts.step(1 / 120.f);
        for (auto& e : parts.sounds())
            force = std::max(force, e.volume);
    }
    CHECK(force > .15f && force < .5f)
    Character walker(at.sim, {-5, .3f, 6});
    std::string story;
    for (int i = 0; i < 60; i++) {
        walker.move({0, -1, 0}, 1 / 120.f);
        parts.step(1 / 120.f, &walker);
        for (auto& e : parts.sounds())
            story += std::to_string(e.object) + (e.volume > 0 ? "+ " : "- "), at.sounds.play(e.object, e.volume);
        if (i == 30) {
            CHECK(at.sounds.playing() == 1 && near(at.hear().x, .25f, .005f))
            walker.place({20, .3f, 0});
        }
    }
    at.hear();
    CHECK(story == "4+ 4- " && at.sounds.playing() == 0)
    parts.play(1);
    CHECK(parts.sounds().size() == 1 && rejects([&] { parts.play(0); }))
    fs::remove("tone.wav");
}
static void manySounds() { // Loud ones stay below the limit together, and a missing file leaves only that sound out.
    tone();
    Level l;
    l.objects.assign(8, speaker("Loud", {}, {.file = "tone.wav", .reach = 0}));
    l.objects[0].sound.file = "missing.wav";
    Listener at(l);
    auto& sounds = at.sounds;
    at.update();
    CHECK(sounds.playing() == 7 && at.hear().x < 1)
    at.mix(44100);
    CHECK(sounds.playing() == 0) // Each played once.
    sounds.play(1, 1), at.hear(), at.hear();
    const float one = at.hear().x;
    sounds.play(1, 1);
    CHECK(sounds.playing() == 2) // The first one goes on to its end.
    at.hear();
    CHECK(at.hear().x > one * 1.2f)
    for (int i = 0; i < 9; i++)
        sounds.play(1, 1), at.hear(), at.hear();
    CHECK(sounds.playing() == 4)
    sounds.play(1, 0), at.hear();
    CHECK(sounds.playing() == 0)
    at.parts.play(2), sounds.leave({2}, at.parts); // An object that goes in the step in which it plays.
    CHECK(sounds.playing() == 1 && at.hear().x > .01f)
    sounds.play(2, 1);
    CHECK(sounds.playing() == 1) // What gets its number has no sound of it.
    at.mix(44100);
    CHECK(sounds.playing() == 0)
    fs::remove("tone.wav");
}
static void soundsInLevels() {
    const auto root = freshFolder("sound-test"), file = root / "s.level", sound = root / "a/tone.wav";
    fs::create_directory(root / "a");
    auto l = radio();
    fs::rename("tone.wav", sound);
    for (int i : {1, 2, 4})
        l.objects[i].sound.file = "sound-test/a/tone.wav";
    l.save(file);
    auto back = Level::load(file);
    const auto& bell = back.objects[4].sound;
    CHECK(bell.start == SoundSource::Start::Channel && bell.loop && bell.channel == 7 && bell.volume == .5f && bell.reach == 0 && back.objects[0].sound == SoundSource{})
    CHECK(fs::path(back.objects[1].sound.file).lexically_normal() == sound)
    CHECK(assetDependencies(file).size() == 1 && assetFolder("x.WAV") == "Audio")
    moveAsset(sound, root / "moved.wav"); // Found again by its ID.
    back = Level::load(file);
    CHECK(fs::exists(back.objects[2].sound.file))
    savePrefab(back, 2, root / "p.prefab");
    CHECK(loadPrefab(root / "p.prefab")[0].sound == back.objects[2].sound)
    CHECK(packLevel(back, root / "game") == 1 && Level::load(root / "game/game.level").objects[4].sound.file.find("game") != std::string::npos)
    std::ofstream(file, std::ios::app) << "SOUNDS 1\n9 \"x.wav\" 0 0 1 1 1\n";
    CHECK(rejects([&] { Level::load(file); }))
    l.objects[1].sound.volume = NAN;
    CHECK(rejects([&] { l.validate(); }))
    fs::remove_all(root);
}
static void actions() {
    Actions a("steer D A:-1 PadLeftX # comment\n\njump Space PadA\ngas W PadTriggerR\n");
    a.set(Button::D, 1), a.set(Button::Space, 1), a.update();
    CHECK(a.value("steer") == 1 && a.pressed("jump") && a.down("jump") && !a.gamepad())
    a.set(Button::A, 1), a.set(Button::PadLeftX, .4f), a.update();
    CHECK(a.value("steer") == 0 && !a.pressed("jump") && a.down("jump")) // Opposite keys cancel, also with a stick.
    a.set(Button::A, 0), a.set(Button::D, 0), a.set(Button::Space, 0), a.update();
    CHECK(a.value("steer") == .4f && !a.down("steer") && a.released("jump") && a.gamepad())
    CHECK(a.label("steer", -1) == "Left stick" && a.label("jump") == "A" && a.label("gas") == "RT" && a.label("gas", -1).empty())
    a.set(Button::A, 1), a.update();
    CHECK(a.value("steer") == -1 && a.down("steer") && a.label("steer", -1) == "A" && a.label("steer") == "D")
    a.set(Button::W, NAN), a.update();
    CHECK(a.value("gas") == 0)
    const fs::path file = "controls-test.txt";
    auto put = [&](const std::string& s) { std::ofstream(file) << s; };
    put("jump Enter\n"), a.load(file), a.set(Button::Enter, 1), a.set(Button::Space, 1), a.update();
    CHECK(a.pressed("jump") && a.label("jump") == "Enter" && a.label("steer") == "D")
    for (auto bad : {"jump Banana\n", "jump\n", "jump Enter:2\n", "jump Enter:x\n", "jump Enter:\n", "jump Enter:nan\n",
                     "fly Space\n", "jump Space\njump Enter\n", "jump None\n"}) {
        put(bad);
        CHECK(throws<std::runtime_error>([&] { a.load(file); }) && a.label("jump") == "Enter")
    }
    // A player's own keys, saved and read again. The stick stays.
    a.bind("steer", -1, Button::J), a.bind("steer", 1, Button::L), a.bind("jump", 1, Button::PadX);
    put(a.text());
    Actions b("steer D A:-1 PadLeftX\njump Space\ngas W PadTriggerR\n");
    b.load(file);
    CHECK(b.text() == a.text() && b.label("steer") == "L" && b.label("steer", -1) == "J" && b.label("jump") == "Enter")
    b.set(Button::J, 1), b.set(Button::D, 1), b.update();
    CHECK(b.value("steer") == -1 && b.pushed() != Button::None)
    b.update();
    CHECK(b.pushed() == Button::None)
    b.bind("steer", 1, Button::J); // The other way loses this key.
    CHECK(b.label("steer") == "J" && b.label("steer", -1).empty())
    b.bind("jump", 1, Button::MouseLeft), b.set(Button::MouseLeft, 1), b.update();
    CHECK(b.pressed("jump") && !b.gamepad() && b.label("jump") == "Left mouse button" && Actions(b.text()).text() == b.text())
    for (auto bad : {Button::None, Button::PadLeftX})
        CHECK(throws<std::invalid_argument>([&] { b.bind("jump", 1, bad); }))
    fs::remove(file);
    a.load(file); // No file is fine.
}
static Terrain hills() {
    Terrain t(32, 64);
    t.hills(7, 12, 40), t.paintBySlope();
    return t;
}
static Object land(const Terrain& t) {
    auto o = thing("Land", {5, -3, 2}, {1.5f, 2, 1.25f}, Body::Fixed);
    o.model = "@terrain", o.terrain = std::make_shared<Terrain>(t);
    return o;
}
static void terrain() {
    Terrain t(32, 64);
    CHECK(t.height(3, -7) == 0 && t.mesh().size() == 32 * 32 * 6)
    t.apply({.x = 10, .z = 4, .radius = 8, .amount = 5});
    CHECK(near(t.height(10, 4), 5, 1e-4f) && t.height(-10, 4) == 0 && t.height(19, 4) == 0)
    t.apply({.kind = Terrain::Brush::Kind::Flatten, .x = 10, .z = 4, .radius = 3, .amount = 1, .height = 2});
    CHECK(near(t.height(10, 4), 2, 1e-4f))
    float before = t.height(10, 6);
    t.apply({.kind = Terrain::Brush::Kind::Smooth, .x = 10, .z = 6, .radius = 6, .amount = 1});
    CHECK(t.height(10, 6) != before)
    for (int i = 0; i < 400; i++) // Weak strokes must also finish.
        t.apply({.kind = Terrain::Brush::Kind::Paint, .x = -20, .z = -20, .radius = 5, .amount = .02f, .layer = 2});
    auto painted = t.weights[size_t(6) * 33 + 6];
    CHECK(painted[2] == 255 && painted[0] == 0 && t.weights[size_t(16) * 33 + 16][0] == 255)
    t.validate();
    t.hills(7, 12, 40), t.paintBySlope(), t.validate();
    CHECK(hills().heights == t.heights && *std::max_element(t.heights.begin(), t.heights.end()) > 4)
    // The ray, the height, the triangles and the physics shape must agree.
    t.layers[1].texture = "missing-ground.ppm", t.blend = .625f, t.layers[1].vary = true, t.layers[2].soft = true, t.layers[3].normal = "missing-bumps.png", t.layers[3].surface = "missing-rough.png";
    Level world;
    world.objects = {land(t), {}, {}};
    Physics physics(world);
    auto mesh = t.mesh();
    for (int i = 0; i < 300; i++) {
        float x = std::fmod(i * 7.313f, 62.f) - 31, z = std::fmod(i * 3.717f, 62.f) - 31, h = t.height(x, z);
        auto ray = t.raycast({x, 100, z}, {0, -1, 0});
        CHECK(ray && near(100 - *ray, h, 1e-3f))
        auto hit = physics.raycast({5 + x * 1.5f, 60, 2 + z * 1.25f}, {0, -1, 0}, 200);
        CHECK(hit && near(hit->point.y, h * 2 - 3, .03f) && hit->normal.y > .2f)
        Vec3 eye{-40, 30, -35}, way{x + 40, h - 30, z + 35};
        auto slanted = t.raycast(eye, way); // Meets the point, or a hill in front of it.
        CHECK(slanted && *slanted < 1.001f)
        const Vec3 met = eye + way * *slanted;
        CHECK(near(met.y, t.height(met.x, met.z), .01f))
    }
    for (size_t i = 0; i < mesh.size(); i += 3) {
        const Vec3 middle = (mesh[i].pos + mesh[i + 1].pos + mesh[i + 2].pos) * (1 / 3.f);
        CHECK(near(t.height(middle.x, middle.z), middle.y, 1e-3f))
    }
    CHECK(!t.raycast({0, 100, 0}, {0, 1, 0}) && !t.raycast({100, 100, 0}, {0, -1, 0}))
    Character walker(physics, {5, 40, 2});
    for (int i = 0; i < 600; i++)
        walker.move({0, walker.grounded() ? -1.f : -12.f, 0}, 1 / 60.f);
    CHECK(walker.grounded() && near(walker.feet().y, t.height((walker.feet().x - 5) / 1.5f, (walker.feet().z - 2) / 1.25f) * 2 - 3, .3f))
    world.objects[2].impostor = true;
    auto back = saved(world);
    CHECK(back.objects.size() == 3 && back.objects[2].impostor && !back.objects[1].impostor && !back.objects[0].impostor)
    CHECK(!back.objects[2].impostorAbove)
    world.objects[1].impostorAbove = true;
    back = saved(world);
    CHECK(back.objects[2].impostor && back.objects[1].impostorAbove && !back.objects[1].impostor && !back.objects[2].impostorAbove)
    auto& r = *back.objects[0].terrain;
    const fs::path texture = r.layers[1].texture;
    CHECK(r.heights == t.heights && r.weights == t.weights && r.size == t.size && r.blend == .625f && r.layers[1].vary && !r.layers[2].vary && r.layers[2].soft && !r.layers[1].soft && texture.filename() == "missing-ground.ppm" &&
          texture.is_absolute() && r.layers[0] == t.layers[0])
    CHECK(fs::path(r.layers[3].normal).is_absolute() && fs::path(r.layers[3].normal).filename() == "missing-bumps.png" && fs::path(r.layers[3].surface).filename() == "missing-rough.png" && r.layers[2].normal.empty())
    CHECK(rejects([] { Terrain(33, 64); }) && rejects([] { Terrain(32, 1); }))
    for (int i = 0; i < 5; i++) {
        auto bad = world;
        auto& b = bad.objects[0];
        auto damaged = t;
        if (i == 0) b.terrain = nullptr;
        if (i == 1) b.model = "@box";
        if (i == 2) b.body = Body::Dynamic;
        if (i == 3) b.trigger = true;
        if (i == 4) damaged.heights[5] = NAN, b.terrain = std::make_shared<Terrain>(damaged);
        CHECK(rejects([&] { bad.save("bad.level"); }))
    }
}
static void holes() { // Rays, the drawn ground and a body go through a hole, and nothing else changes.
    using Kind = Terrain::Brush::Kind;
    const auto t = hills();
    auto cut = t;
    cut.kinds = {{0, 3}}, cut.plants = {{0, 0, 0, 1, 0}, {20, 20, 0, 1, 0}};
    cut.apply({Kind::Hole, 0, 0, 5, 1});
    CHECK(cut.heights == t.heights && cut.plants.size() == 1 && cut.plants[0].x == 20)
    CHECK(!cut.raycast({0, 100, 0}, {0, -1, 0}) && cut.raycast({0, 100, 0}, {0, -1, 0}, true) && cut.raycast({20, 100, 20}, {0, -1, 0}))
    auto bare = cut;
    bare.kinds.clear(), bare.plants.clear();
    Level open;
    open.objects = {land(bare)};
    Physics physics(open);
    CHECK(!physics.raycast({5, 60, 2}, {0, -1, 0}, 200) && physics.raycast({5 + 20 * 1.5f, 60, 2 + 20 * 1.25f}, {0, -1, 0}, 200))
    Character faller(physics, {5, 40, 2});
    for (int i = 0; i < 300; i++)
        faller.move({0, -12, 0}, 1 / 60.f);
    CHECK(!faller.grounded() && faller.feet().y < -10)
    auto mesh = cut.mesh();
    size_t gone = 0;
    for (size_t i = 0; i < mesh.size(); i += 3)
        gone += length(mesh[i].pos - mesh[i + 1].pos) == 0;
    CHECK(mesh.size() == t.mesh().size() && gone > 8 && gone < 200)
    CHECK(saved(open).objects[0].terrain->holes == cut.holes)
    cut.kinds = {{0, 1}};
    CHECK(cut.plant(0, 0, 0, 2, 4, 1) == 0)
    cut.apply({Kind::Hole, 0, 0, 20, 0});
    CHECK(cut.holes.empty() && cut.raycast({0, 100, 0}, {0, -1, 0}))
    cut.apply({Kind::Hole, .3f, .3f, .01f, 1}); // The smallest brush still reaches a point.
    CHECK(!cut.holes.empty())
}
static void largeTerrain() { // The largest one: the same after a save, copies that share what did not change, and a damaged file.
    using Clock = std::chrono::steady_clock;
    const fs::path file = "large.level";
    Terrain large(2048, 4096);
    large.hills(3, 120, 400), large.paintBySlope();
    large.apply({.kind = Terrain::Brush::Kind::Hole, .x = 100, .z = 100, .radius = 9});
    auto next = large;
    auto from = Clock::now();
    next.apply({.x = 500, .z = -300, .radius = 40, .amount = 3});
    const double stroke = since(from);
    size_t own = 0;
    for (size_t k = 0; k < next.heights.parts(); k++)
        own += !next.heights.shares(large.heights, k);
    CHECK(own > 0 && own < 60 && !(next.heights == large.heights) && next.weights == large.weights)
    Level level;
    level.objects = {land(next)};
    level.objects[0].transform = {};
    from = Clock::now(), level.save(file);
    const double write = since(from);
    from = Clock::now();
    const auto same = Level::load(file);
    const double read = since(from);
    const auto& t = *same.objects[0].terrain;
    CHECK(t.heights == next.heights && t.weights == next.weights && t.holes == next.holes)
    from = Clock::now();
    Physics sim(same);
    Character body(sim, {-150, next.height(-150, 0) + .1f, 0});
    for (int i = 0; i < 60 * 30; i++) // 300 m over the hills.
        body.move({10, -5, 0}, 1 / 60.f);
    const float over = body.feet().y - next.height(body.feet().x, body.feet().z);
    std::cout << "walked to " << body.feet().x << ", over the ground " << over << "\n";
    CHECK(body.feet().x > 100 && near(over, 0, .3f))
    std::cout << "2,048 cells: stroke/save/load/physics " << stroke << " " << write << " " << read << " " << since(from) << " ms, " << fs::file_size(file) / 1000000 << " MB\n";
    CHECK(read < 3000)
    const auto text = readFile(file);
    const auto at = text.find("TERRAIN") + 5000;
    for (const auto& bad : {std::string(text).replace(at, 1, "?"), std::string(text).erase(at, 400), std::string(text).replace(at, 40, 40, 'A')}) {
        ::write(file, bad);
        CHECK(rejects([&] { Level::load(file); }))
    }
    fs::remove(file);
}
static void plants() { // Spacing, slope, the same result for the same seed, storage, and object indexes that follow edits.
    Terrain field(64, 100);
    field.hills(3, 20, 40);
    field.kinds = {{1, 3, .5f, 2, .4f, 300}, {2, 1, 1, 1, 100, 50}};
    auto twin = field;
    auto count = field.plant(0, 10, 0, 40, 4, 7);
    CHECK(count > 150 && count == field.plants.size() && twin.plant(0, 10, 0, 40, 4, 7) == count && twin.plants == field.plants)
    CHECK(field.plant(1, 0, 0, 5, 1, 1) > 10)
    float step = field.size / field.cells / 2;
    for (size_t i = 0; i < count; i++) {
        auto& p = field.plants[i];
        CHECK(std::hypot(p.x - 10, p.z) <= 40.001f && std::abs(p.x) <= 50 && p.size >= .5f && p.size <= 2)
        CHECK(std::hypot(field.height(p.x + step, p.z) - field.height(p.x - step, p.z), field.height(p.x, p.z + step) - field.height(p.x, p.z - step)) <= .4001f * 2 * step)
        for (size_t k = 0; k < i; k++)
            CHECK(std::hypot(p.x - field.plants[k].x, p.z - field.plants[k].z) >= 2.999f)
    }
    auto all = field.plants.size(), away = field.clear(1, 0, 0, 100);
    CHECK(away == all - count && field.clear(-1, 10, 0, 10) > 5 && field.plants.size() < count)
    CHECK(field.plant(0, 500, 0, 10, 1, 1) == 0)
    CHECK(rejects([&] { field.plant(2, 0, 0, 5, 1, 1); }) && rejects([&] { field.plant(0, 0, 0, NAN, 1, 1); }))
    field.plant(1, 20, 20, 5, 1, 2);
    Level garden;
    garden.objects = {land(field), marker("Tree", {}), marker("Bush", {}), {}};
    auto loaded = saved(garden);
    CHECK(loaded.objects[0].terrain->plants == field.plants && loaded.objects[0].terrain->kinds == field.kinds)
    auto both = garden;
    auto copies = duplicateObjects(both, {0, 2}); // The copied ground uses the old tree and the copied bush.
    const auto& copied = both.objects[copies[0]].terrain->kinds;
    CHECK(copied[0].object == 1 && copied[1].object == copies[1])
    CHECK(garden.objects[0].terrain->kinds[1].object == 2)
    removeObjects(loaded, {1});
    auto& left = *loaded.objects[0].terrain;
    CHECK(left.kinds.size() == 1 && left.kinds[0].object == 1 && !left.plants.empty())
    for (auto& p : left.plants)
        CHECK(p.kind == 0 && p.size == 1)
    saved(loaded);
    for (int i = 0; i < 6; i++) {
        auto t = field;
        if (i == 0) t.kinds[0].object = 0;
        if (i == 1) t.kinds[0].object = 4;
        if (i == 2) t.plants[0].kind = 2;
        if (i == 3) t.plants[0].x = NAN;
        if (i == 4) t.kinds[0].spacing = 0;
        if (i == 5) t.kinds[0].trunk = -1;
        garden.objects[0].terrain = std::make_shared<Terrain>(t);
        CHECK(rejects([&] { garden.save("bad.level"); }))
    }
}
static void solidPlants() { // A tree of size 2 with a wide crown, on a turned terrain. Its trunk stops, its crown does not.
    Terrain ground(32, 64);
    ground.kinds = {{1, 3}, {1, 3}};
    ground.plants = {{10, 0, 0, 2, 0}, {-10, 0, 0, 2, 1}}; // The terrain's +X is the world's -Z after the turn.
    Level wood;
    wood.objects = {land(ground), thing("Tree", {90, 7, 0}, {.3f, 2, .3f}), thing("Crown", {0, .5f, 0}, {10, .5f, 10}), thing("Ball", {-1.7f, 6, -10}, {.5f, .5f, .5f}, Body::Dynamic)};
    wood.objects[0].transform = {.position = {0, 5, 0}, .rotation = {0, -1.5708f, 0}};
    wood.objects[1].visible = false, wood.objects[2].parent = 1, wood.objects[3].model = "@sphere";
    auto until = [&](float trunk, float start) { // Where a walk along the world's Z ends.
        ground.kinds[0].trunk = trunk;
        wood.objects[0].terrain = std::make_shared<Terrain>(ground);
        auto l = saved(wood);
        CHECK(l.objects[0].terrain->kinds == ground.kinds)
        Physics sim(l);
        Character who(sim, {0, 5.05f, start});
        for (int i = 0; i < 600; i++)
            who.move({0, -1, 1.5f}, 1 / 120.f);
        CHECK(near(who.feet().y, 5, .1f))
        return who.feet().z;
    };
    CHECK(near(until(0, -14), -6.5f, .1f))                // Through it.
    CHECK(near(until(.25f, -14), -10 - .5f - .3f, .1f)) // Stopped by a trunk of .25 x 2, and by nothing at the crown's edge.
    CHECK(near(until(.25f, 7), 14.5f, .1f))               // The other kind is not solid.
    {
        Physics sim(wood);
        auto hit = sim.raycast({-5, 6, -10}, {1, 0, 0}, 20), over = sim.raycast({-5, 9.8f, -10}, {1, 0, 0}, 20);
        CHECK(!over && hit && hit->object == 3)
        hit = sim.raycast({5, 7.9f, -10}, {-1, 0, 0}, 20); // Bounds: from -2 to 3 for size 2.
        CHECK(hit && hit->object == 0 && near(hit->point.x, .5f, .02f) && hit->normal.x > .99f)
        sim.impulse(3, {4, 0, 0});
        steps(sim, 240);
        CHECK(sim.position(3).x < -.7f && sim.position(3).y > 5.2f)
        const auto trunks = solidTrunks(wood.objects[0], wood);
        CHECK(trunks.size() == 1 && trunks[0].at.x == 10 && near(trunks[0].radius, .5f, .001f) && near(trunks[0].half, 2.5f, .001f) && near(trunks[0].middle, .5f, .001f))
    }
    // Many: the time matters, because each Play makes the shape.
    ground = Terrain(256, 1000);
    ground.kinds = {{1, .1f}};
    ground.kinds[0].trunk = .2f;
    for (int i = 0; i < 100000; i++)
        ground.plants.push_back({float(i % 400) * 2 - 400, float(i / 400) * 2 - 250, 0, 1, 0});
    wood.objects[0].terrain = std::make_shared<Terrain>(ground);
    auto began = std::chrono::steady_clock::now();
    Physics sim(wood);
    std::cout << "  100000 solid plants: " << since(began) << " ms";
    began = std::chrono::steady_clock::now();
    Character who(sim, {.9f, 5.05f, .9f});
    for (int i = 0; i < 1200; i++)
        who.move({1, -1, .3f}, 1 / 120.f), sim.step(1 / 120.f);
    std::cout << ", a step " << since(began) / 1200 << " ms\n";
}
static void detailLevels() { // Fewer triangles: the ground is a height field, so its distance from the full shape can be measured.
    const auto t = hills();
    auto ground = t.mesh();
    auto less = withDetail(ground);
    CHECK(less.levels.size() >= 4 && less.levels[0].first == 0 && less.levels[0].count == ground.size() && less.levels[0].error == 0)
    CHECK(std::memcmp(less.vertices.data(), ground.data(), ground.size() * sizeof(LitVertex)) == 0)
    uint32_t end = less.levels[0].count;
    for (size_t k = 1; k < less.levels.size(); k++) {
        auto& l = less.levels[k];
        CHECK(l.first == end && l.count % 3 == 0 && l.count * 5 <= less.levels[k - 1].count * 4 && l.error >= less.levels[k - 1].error)
        end += l.count;
        float worst = 0;
        for (uint32_t i = l.first; i < end; i += 3) {
            const Vec3 middle = (less.vertices[i].pos + less.vertices[i + 1].pos + less.vertices[i + 2].pos) * (1 / 3.f);
            worst = std::max(worst, std::abs(t.height(middle.x, middle.z) - middle.y));
        }
        std::cout << "  " << l.count / 3 << " triangles, error " << l.error << ", measured " << worst << "\n";
        CHECK(worst <= l.error * 2 + .01f)
    }
    CHECK(end == less.vertices.size() && withDetail(readModel("@box")).levels.size() == 1)
}
static void occlusion() { // What is behind other things: each answer is checked with a ray through each pixel.
    constexpr int w = 160, h = 90;
    Matrix vp; // From the origin along +Z.
    const float tall = 1.5f, wide = tall * h / w;
    std::fill(vp.m, vp.m + 16, 0.f), vp.m[0] = wide, vp.m[5] = tall, vp.m[11] = 1;
    const auto cube = readModel("@box");
    { // A partial cell must not inherit the other half of a wall from the last frame.
        Occlusion cells;
        const auto left = Transform{{-2, 0, 2}, {}, {4, 4, .1f}}.matrix();
        const auto right = Transform{{2, 0, 2}, {}, {4, 4, .1f}}.matrix();
        const auto behind = Transform{{0, 0, 5}}.matrix();
        cells.begin(8, 8, vp, .1f);
        cells.add(cube, left);
        CHECK(!cells.hides({}, {.1f, .1f, .1f}, behind));
        cells.begin(8, 8, vp, .1f);
        cells.add(cube, right);
        CHECK(!cells.hides({}, {.1f, .1f, .1f}, behind));
        cells.add(cube, left);
        CHECK(cells.hides({}, {.1f, .1f, .1f}, behind));
    }
    std::mt19937 random(7);
    auto between = [&](float a, float b) { return a + (b - a) * float(random() % 10001) / 10000; };
    auto hit = [&](const Matrix& pose, Vec3 ray) { // The distance along +Z to a unit box. INFINITY: beside it.
        float from = .1f, to = INFINITY;
        for (int k = 0; k < 3; k++) {
            Vec3 side{pose.m[4 * k], pose.m[4 * k + 1], pose.m[4 * k + 2]};
            const float half = dot(side, side) / 2, at = dot(side, placeOf(pose)), way = dot(side, ray);
            float a = (at - half) / way, b = (at + half) / way;
            from = std::max(from, std::min(a, b)), to = std::min(to, std::max(a, b));
        }
        return from <= to ? from : INFINITY;
    };
    int found = 0, behind = 0;
    for (int scene = 0; scene < 60; scene++) {
        std::vector<Matrix> walls;
        for (int i = 0; i < 6; i++)
            walls.push_back(Transform{{between(-4, 4), between(-3, 3), between(2, 12)}, {between(-1, 1), between(-1, 1), between(-1, 1)}, {between(1, 9), between(1, 9), between(.2f, 1)}}.matrix());
        if (scene % 3 == 0) // One that goes through the near plane.
            walls.push_back(Transform{{between(-2, 2), -1, 3}, {}, {.3f, 6, 9}}.matrix());
        std::sort(walls.begin(), walls.end(), [](auto& a, auto& b) { return a.m[14] < b.m[14]; });
        std::vector<float> depth(w * h, INFINITY);
        auto ray = [&](int p) { return Vec3{((p % w + .5f) / w * 2 - 1) / wide, (1 - (p / w + .5f) / h * 2) / tall, 1}; };
        Occlusion shade;
        shade.begin(w, h, vp, .1f);
        CHECK(shade.empty() && !shade.hides({}, {.1f, .1f, .1f}, Transform{{0, 0, 50}}.matrix()))
        for (auto& m : walls) {
            shade.add(cube, m);
            for (int p = 0; p < w * h; p++)
                depth[p] = std::min(depth[p], hit(m, ray(p)));
            CHECK(!shade.hides({}, {.5f, .5f, .5f}, m) || &m != &walls[0]) // Nothing hides itself.
        }
        for (int i = 0; i < 80; i++) {
            auto m = Transform{{between(-9, 9), between(-5, 5), between(3, 25)}, {between(-1, 1), between(-1, 1), 0}, {between(.2f, 2), between(.2f, 2), between(.2f, 2)}}.matrix();
            bool shows = false, there = false;
            for (int p = 0; p < w * h; p++) {
                const float at = hit(m, ray(p));
                there |= at < INFINITY, shows |= at < depth[p];
            }
            const bool hidden = shade.hides({}, {.5f, .5f, .5f}, m);
            CHECK(!(hidden && shows))
            behind += there && !shows, found += there && hidden;
        }
    }
    std::cout << "Hidden boxes found " << found << " of " << behind << "\n";
    CHECK(found * 2 > behind)
    for (int cells : {32, 128, 256}) { // The mesh under a field stays under it, but near.
        Terrain field(cells, 300);
        field.hills(cells, 60, 90);
        const auto under = underTerrain(field);
        CHECK(under.size() == 32 * 32 * 6)
        float highest = -INFINITY, deepest = 0;
        for (size_t i = 0; i < under.size(); i += 3)
            for (int k = 0; k < 40; k++) {
                float u = between(0, 1), v = between(0, 1);
                if (u + v > 1)
                    u = 1 - u, v = 1 - v;
                const Vec3 p = under[i].pos * (1 - u - v) + under[i + 1].pos * u + under[i + 2].pos * v;
                const float gap = p.y - field.height(p.x, p.z);
                highest = std::max(highest, gap), deepest = std::min(deepest, gap);
            }
        std::cout << "mesh under a field of " << cells << ": " << highest << " to " << deepest << " m\n";
        CHECK(highest < 0 && deepest > -15)
    }
    { // Boxes in a ball with many triangles are inside it. One with a hole has none.
        std::vector<LitVertex> ball;
        auto at = [](int x, int y) {
            const float a = float(x % 40) * 2 * pi / 40, b = float(y) * pi / 20;
            return LitVertex{y % 20 ? Vec3{std::sin(b) * std::cos(a) * 3, std::cos(b), std::sin(b) * std::sin(a)} : Vec3{0, y ? -1.f : 1.f, 0}, {}};
        };
        for (int y = 0; y < 20; y++)
            for (int x = 0; x < 40; x++)
                ball.insert(ball.end(), {at(x, y), at(x + 1, y + 1), at(x, y + 1), at(x, y), at(x + 1, y), at(x + 1, y + 1)});
        const auto boxes = solidBoxes(ball);
        float room = 0;
        for (auto& b : boxes) {
            room += 8 * b.extent.x * b.extent.y * b.extent.z;
            const Vec3 far{std::abs(b.center.x) + b.extent.x, std::abs(b.center.y) + b.extent.y, std::abs(b.center.z) + b.extent.z};
            CHECK(far.x * far.x / 9 + far.y * far.y + far.z * far.z < 1)
        }
        std::cout << boxes.size() << " boxes fill " << room / (4 * pi) * 100 << " percent of a ball\n";
        CHECK(!boxes.empty() && room > 4 * pi * .4f)
        ball.resize(ball.size() - 1500);
        CHECK(solidBoxes(ball).empty())
    }
    // The time for a full picture.
    Occlusion full;
    auto start = std::chrono::steady_clock::now();
    for (int n = 0; n < 20; n++) {
        full.begin(1920, 1080, vp, .1f);
        for (int i = 0; i < 40; i++)
            full.add(cube, Transform{{float(i % 8) * 3 - 10, 0, 6.f + i / 8 * 4}, {0, .3f, 0}, {2.6f, 6, 1}}.matrix());
    }
    const double drawn = since(start) / 20;
    start = std::chrono::steady_clock::now();
    int count = 0;
    for (int i = 0; i < 100000; i++)
        count += full.hides({}, {.5f, .5f, .5f}, Transform{{float(i % 100) * .2f - 10, 0, 30}}.matrix());
    std::cout << std::format("40 walls {:.3f} ms, 1000 tests {:.3f} ms, {} hidden\n", drawn, since(start) / 100, count);
}
static void logs() {
    info("test", "value {}", 42);
    auto history = logHistory();
    CHECK(!history.empty() && history.back().text == "value 42" && history.back().channel == "test")
    std::string words;
    try {
        ENGINE_ASSERT(1 + 1 == 3);
    } catch (const AssertionError& e) {
        words = e.what();
    }
    CHECK(words.find("1 + 1 == 3") != words.npos)
}
static void profiler() {
    profileFrame(); // Discard the import scopes recorded above.
    {
        ENGINE_PROFILE("sample");
        ENGINE_PROFILE("sample");
    }
    profileFrame();
    auto samples = profileResults();
    CHECK(samples.size() == 1 && samples[0].name == "sample" && samples[0].calls == 2)
    // Three threads with scopes in each other. Each is in the thread, the depth and the scope that it has, and the file has all.
    std::vector<std::thread> threads;
    for (int t = 0; t < 3; t++)
        threads.emplace_back([t] {
            nameProfileThread("Test " + std::to_string(t));
            for (int i = 0; i < 5; i++) {
                ENGINE_PROFILE("outer");
                for (int k = 0; k < 2; k++) {
                    ENGINE_PROFILE("middle");
                    ENGINE_PROFILE("inner \"quoted\"");
                    std::this_thread::sleep_for(std::chrono::microseconds(50));
                }
            }
            std::this_thread::sleep_for(std::chrono::milliseconds(100)); // So that no other one gets its place.
        });
    for (auto& t : threads)
        t.join();
    profileFrame();
    const auto frame = profileFrames().back();
    const auto who = profileThreads();
    std::map<uint16_t, std::vector<ProfileSpan>> by;
    for (auto& p : frame->spans)
        by[p.thread].push_back(p);
    CHECK(by.size() == 3)
    for (auto& [thread, spans] : by) {
        CHECK(spans.size() == 25 && who[thread].starts_with("Test "))
        for (size_t i = 0; i < 25; i++) {
            const int depth = i % 5 == 0 ? 0 : i % 5 % 2 ? 1 : 2;
            auto& p = spans[i];
            CHECK(p.depth == depth && p.name == std::string(depth == 0 ? "outer" : depth == 1 ? "middle" : "inner \"quoted\"") && p.start >= frame->start && p.end <= frame->end)
            if (depth) {
                auto& around = spans[depth == 1 ? i / 5 * 5 : i - 1];
                CHECK(p.start >= around.start && p.end <= around.end)
            }
            CHECK(depth || i == 0 || p.start >= spans[i - 5].end)
        }
    }
    saveProfile({frame}, "trace.json");
    const auto text = readFile("trace.json");
    fs::remove("trace.json");
    size_t events = 0;
    for (size_t at = 0; (at = text.find("\"ph\":\"X\"", at)) != text.npos; at++)
        events++;
    CHECK(events == 76 && text.starts_with("{\"traceEvents\":[") && text.ends_with("]}\n") && text.find("inner \\\"quoted") != text.npos && text.find("Test 2") != text.npos)
    for (int i = 0; i < 310; i++)
        profileFrame();
    CHECK(profileFrames().size() == 300)
    double best = 1e9;
    for (int round = 0; round < 20; round++) {
        const auto began = std::chrono::steady_clock::now();
        for (int i = 0; i < 5000; i++)
            ENGINE_PROFILE("cost");
        best = std::min(best, since(began) * 1e6 / 5000);
        profileFrame();
    }
    std::cout << "A measured scope costs " << best << " ns\n";
    CHECK(best < 200)
}
// The smaller sizes of a picture, by what it is for, and that no size of one kind is taken for another.
static void smallerSizes() {
    auto image = [](int w, int h, auto pixel) {
        Image made{w, h, {}};
        for (int i = 0; i < w * h; i++)
            for (int v : pixel(i % w, i / w))
                made.pixels.push_back(uint8_t(v));
        return made;
    };
    auto last = [](const Image& from, Role role) { // The one pixel at the end.
        const auto all = mipmaps(from, role).pixels;
        return std::array<int, 4>{all[all.size() - 4], all[all.size() - 3], all[all.size() - 2], all[all.size() - 1]};
    };
    auto checker = [](int x, int y) { const int v = (x + y) % 2 * 255; return std::array{v, v, v, 255}; };
    // Half of the light of white is 186 with the gamma of the shaders. The mean of the bytes, 128, has less than half of that light.
    CHECK(last(image(2, 2, checker), Role::Color)[0] == 186 && last(image(2, 2, checker), Role::Plain)[0] == 128 && last(image(2, 2, checker), Role::Cut)[0] == 186)
    CHECK(last(image(1, 2, checker), Role::Color)[0] == 186 && last(image(2, 1, checker), Role::Color)[0] == 186 && last(image(3, 1, checker), Role::Color)[0] == 186)
    CHECK(last(image(4, 1, checker), Role::Plain)[0] == 128 && last(image(8, 2, checker), Role::Color)[0] == 186)
    for (int v : {0, 1, 7, 128, 254, 255})
        CHECK(last(image(4, 4, [&](int, int) { return std::array{v, v, v, v}; }), Role::Color)[0] == v && last(image(4, 4, [&](int, int) { return std::array{v, v, v, v}; }), Role::Cut)[2] == v)
    // A red leaf with a green ground that nobody sees. The green comes in only without the weight of the alpha.
    const auto leaf = image(2, 2, [](int x, int) { return x ? std::array{200, 0, 0, 255} : std::array{0, 200, 0, 0}; });
    CHECK((last(leaf, Role::Cut) == std::array<int, 4>{200, 0, 0, 128}) && last(leaf, Role::Color)[1] > 100 && last(leaf, Role::Plain)[1] == 100)
    CHECK(last(image(2, 2, [](int, int) { return std::array{90, 90, 90, 0}; }), Role::Cut)[0] == 90)
    CHECK((roleOf(withRole("a.png", Role::Color)) == std::pair{std::string("a.png"), Role::Color}) && withRole("@normal", Role::Color) == "@normal" && withRole("", Role::Cut).empty() && roleOf("a").second == Role::Plain)
    // One file as a color and as numbers, in both orders, each time from the folder too.
    const auto folder = freshFolder("smaller-sizes");
    for (int size : {128, 1024}) // As bytes, and as blocks.
        for (bool colorFirst : {true, false}) {
            pictureFolder(folder / std::format("kept{}{}", size, colorFirst), 1 << 28);
            const auto file = (folder / "both.png").string();
            savePng(image(size, size, checker), file);
            for (int round = 0; round < 4; round++) {
                const auto role = (round % 2 == 0) == colorFirst ? Role::Color : Role::Plain;
                const auto p = readPicture(withRole(file, role), 64, true);
                CHECK(p.image.width == 64 && p.sizes.begin()->second.key == withRole(file, role))
                if (!p.blocks)
                    CHECK(std::abs(p.image.pixels[0] - (role == Role::Color ? 186 : 128)) <= 1)
            }
            CHECK(readPicture(withRole(file, Role::Color), 64, true).image.pixels != readPicture(file, 64, true).image.pixels)
            CHECK(readPicture(withRole(file, Role::Color), 64, false).image.pixels[0] == (size == 128 ? 186 : checker(0, 0)[0]))
        }
    // A level asks for the kinds that it needs.
    Level level;
    Object cut, whole;
    cut.material.texture = whole.material.texture = whole.material.surface = "one.png", cut.material.cutout = .5f;
    level.objects = {cut, whole};
    CHECK(picturesOf(level).size() == 1)
    level.look.exact = true;
    CHECK((picturesOf(level) == std::set<std::string>{"one.png", withRole("one.png", Role::Color), withRole("one.png", Role::Cut)}) && saved(level).look.exact)
    // The maps of layers: what is not there is even and does not change the roughness, and bumps that get too small to see make it rougher.
    std::array<Terrain::Layer, 4> layers;
    const auto bumps = (folder / "bumps.png").string(), rough = (folder / "rough.png").string();
    savePng(image(128, 128, [](int x, int) { return x % 2 ? std::array{218, 128, 218, 255} : std::array{38, 128, 218, 255}; }), bumps);
    savePng(image(64, 32, [](int, int) { return std::array{102, 51, 0, 255}; }), rough);
    layers[1].normal = bumps, layers[1].surface = rough, layers[2].surface = rough;
    for (int round = 0; round < 2; round++) { // The second time from the folder.
        const auto maps = layerMaps(layers, 2048, false);
        auto one = [&](size_t slice, bool small) { auto& s = maps.slices[slice]; return small ? std::pair<int, int>{s[s.size() - 2], s.back()} : std::pair<int, int>{s[2], s[3]}; };
        CHECK(maps.size == 128 && maps.slices[0].size() == maps.slices[7].size())
        CHECK((one(0, false) == std::pair{128, 128}) && (one(0, true) == std::pair{128, 128}) && (one(4, true) == std::pair{255, 255}))
        CHECK(std::abs(one(1, false).first - 218) <= 2 && std::abs(one(1, true).first - 128) <= 1)
        CHECK(std::abs(one(5, false).first - 51) <= 1 && std::abs(one(5, false).second - 102) <= 1 && one(5, true).first > 200 && std::abs(one(6, true).first - 51) <= 1)
        CHECK(layerMaps(layers, 64, true).size == 64 && layerMaps(layers, 2048, true).bytes() * 2 >= maps.bytes() && layerMaps(layers, 2048, true).bytes() < maps.bytes())
    }
    pictureFolder({}, 0);
    fs::remove_all(folder);
}
int main(int argc, char** argv) {
    if (argc < 2)
        return std::cerr << "Which folder has the assets?\n", 1;
    assets = argv[1];
    return runTests(argc, argv, 2,
                    {{"course", course}, {"courseItems", courseItems}, {"jobs", jobs}, {"ballOnFloor", ballOnFloor},
                     {"hierarchy", hierarchy}, {"compoundShapes", compoundShapes}, {"colliderShapes", colliderShapes}, {"joints", joints},
                     {"contacts", contacts}, {"sceneNodes", sceneNodes}, {"timing", timing}, {"gltf", gltf}, {"gltfLights", gltfLights},
                     {"oldLevel", oldLevel}, {"portableLevel", portableLevel}, {"frameGraph", frameGraph}, {"environment", environment},
                     {"edits", edits}, {"parents", parents}, {"thumbnails", thumbnails}, {"materials", materials}, {"prefabs", prefabs},
                     {"prefabInstances", prefabInstances}, {"prefabsInPrefabs", prefabsInPrefabs}, {"fullLevel", fullLevel},
                     {"fileReferences", fileReferences}, {"assetIds", assetIds}, {"previews", previews}, {"dependencies", dependencies}, {"keptImports", keptImports},
                     {"packedLevel", packedLevel}, {"packages", packages}, {"projects", projects}, {"character", character}, {"animation", animation},
                     {"morphs", morphs}, {"rigs", rigs}, {"walks", walks}, {"keys", keys}, {"rumble", rumble}, {"snowTracks", snowTracks}, {"rings", rings}, {"waterAnswers", waterAnswers},
                     {"stateGraphs", stateGraphs}, {"speedMix", speedMix}, {"directions", directions}, {"clipsOverWalk", clipsOverWalk},
                     {"clipForOneBone", clipForOneBone}, {"sequences", sequences}, {"films", films}, {"lessons", lessons}, {"switches", switches}, {"platforms", platforms},
                     {"spinAndPush", spinAndPush}, {"ownComponent", ownComponent}, {"motors", motors}, {"surfaceNumber", surfaceNumber},
                     {"exits", exits}, {"regions", regions}, {"days", days}, {"cutscenes", cutscenes}, {"builtInModels", builtInModels},
                     {"keyframes", keyframes}, {"groupKeyframes", groupKeyframes}, {"oldScriptName", oldScriptName},
                     {"movingScripts", movingScripts}, {"playerScripts", playerScripts}, {"shootingScripts", shootingScripts},
                     {"fightingScripts", fightingScripts}, {"fistsAndSteps", fistsAndSteps}, {"soundFiles", soundFiles},
                     {"compressedSounds", compressedSounds}, {"longMusic", longMusic}, {"pitches", pitches}, {"hearing", hearing},
                     {"echoes", echoes}, {"wideSounds", wideSounds}, {"muffledSounds", muffledSounds}, {"effects", [&] { effects(assets); }}, {"clipsByHand", clipsByHand}, {"headphones", headphones}, {"soundWays", soundWays}, {"knocks", knocks}, {"manySounds", manySounds},
                     {"soundsInLevels", soundsInLevels}, {"actions", actions}, {"terrain", terrain}, {"holes", holes},
                     {"largeTerrain", largeTerrain}, {"plants", plants}, {"solidPlants", solidPlants}, {"detailLevels", detailLevels},
                     {"occlusion", occlusion}, {"smallerSizes", smallerSizes}, {"logs", logs}, {"profiler", profiler}});
}
