#include <array>
#include <bit>
#include <cstring>
#include <set>
#include <engine/studio.hpp>
#include "../../Studio/course.hpp"
#include <engine/animation.hpp>
#include <engine/sequence.hpp>
#include <engine/states.hpp>
#include <engine/keyframes.hpp>
#include <engine/input.hpp>
#include <engine/component.hpp>
#include <engine/world.hpp>
#include <engine/simulation.hpp>
#include <engine/interface.hpp>
#include <engine/log.hpp>
#include <engine/graph.hpp>
#include "occlusion.hpp"
#include <random>
#include <fstream>
#include <iostream>
using namespace engine;
#define CHECK(x)                                                                                             \
    if (!(x)) {                                                                                              \
        std::cerr << "Failed line " << __LINE__ << " " << #x << "\n";                                        \
        return 1;                                                                                            \
    }
static bool rejects(auto action) {
    try {
        action();
    } catch (const std::exception&) {
        return true;
    }
    return false;
}
int run(int argc, char** argv) {
    std::cout << std::unitbuf; // Shows the last passed block when a test crashes.
    CHECK(argc == 2)
    std::filesystem::path assets = argv[1];
    {
        Level course;
        course.objects.resize(4);
        auto& player = course.objects[0];
        player.role = GameRole::Player;
        player.body = Body::Dynamic;
        player.driveSpeed = 12;
        player.response = 17;
        for (size_t i = 1; i < 4; ++i) {
            auto& target = course.objects[i];
            target.body = Body::Fixed;
            target.trigger = true;
            target.role = GameRole(i + 1);
        }
        course.save("trial.level");
        auto saved = Level::load("trial.level");
        std::filesystem::remove("trial.level");
        CHECK(saved.objects[0].driveSpeed == 12 && saved.objects[0].response == 17)
        Course run(saved);
        run.contact({0, 3, true, true});
        run.check(0);
        CHECK(!run.over())
        run.contact({0, 3, false, true});
        run.contact({0, 1, true, true});
        run.contact({0, 1, true, true});
        CHECK(run.collected == 1 && !run.display.objects[1].visible && saved.objects[1].visible)
        run.contact({0, 3, true, true});
        run.check(0);
        CHECK(run.state == Course::State::Finished)
        Course retry(saved);
        retry.contact({0, 2, true, true});
        CHECK(retry.state == Course::State::Crashed && retry.collected == 0)
    }
    {
        Level level;
        level.objects.resize(7);
        auto& v=level.objects;
        v[0].role=GameRole::Player; v[0].body=Body::Dynamic; v[0].model="@sphere";
        for(int i=1;i<=5;i++){v[i].body=Body::Fixed; v[i].trigger=true;v[i].transform.position.z=float(i)*10;}
        v[1].role=GameRole::Pickup; v[2].role=GameRole::Shield; v[3].role=GameRole::Boost;
        v[4].role=GameRole::Checkpoint;v[5].role=GameRole::Finish;
        v[6].role=GameRole::Sweeper;v[6].body=Body::Fixed;v[6].trigger=true;
        v[6].transform.position={-2,0,0};v[6].travel=2;v[6].period=1;
        level.save("sweep.level");
        auto saved=Level::load("sweep.level");
        std::filesystem::remove("sweep.level");
        CHECK(saved.objects[6].travel==2 && saved.objects[6].role==GameRole::Sweeper)
        Physics physics(saved);
        Course run(saved);
        run.contact({0,1,true,true});run.contact({0,2,true,true});run.contact({0,4,true,true});
        run.capture({0,1,40});
        run.contact({0,3,true,true});
        CHECK(run.boostLeft>0 && run.shieldLeft>0)
        run.state=Course::State::Running;
        for(int i=0;i<24;i++)run.step(physics,0,0,1.f/120);
        CHECK(run.shieldLeft==0 && !run.over() && physics.position(6).x>-.3f)
        run.check(-10);
        CHECK(run.resume() && run.collected==1 && run.shieldLeft>0 && run.boostLeft==0)
        CHECK(!run.display.objects[1].visible && run.display.objects[3].visible && run.elapsed>=2)
        CHECK(run.display.objects[0].transform.position.z==40 && level.objects[0].transform.position.z==0)
    }
    Jobs jobs(2);
    auto mesh = jobs.run([&] { return readModel((assets / "crystal.obj").string()); });
    auto tex = jobs.run([&] { return readImage((assets / "grid.ppm").string()); });
    CHECK(mesh.get().size() == 24 && tex.get().pixels.size() == 128 * 128 * 4)
    auto bad = jobs.run([] { return readModel("absent-model.obj"); });
    try {
        bad.get();
        return 1;
    } catch (const std::runtime_error&) {
    }
    CHECK(jobs.run([] { return 8; }).get() == 8)
    Level lvl;
    Object floor;
    floor.body = Body::Fixed;
    floor.transform.scale = {10, 1, 10};
    floor.transform.position.y = -.5f;
    Object ball;
    ball.model = "@sphere";
    ball.body = Body::Dynamic;
    ball.transform.position.y = 4;
    Object childObject;
    childObject.parent = 1;
    childObject.transform.position.y = 1;
    lvl.objects = {floor, ball, childObject};
    Light spot;
    spot.type = Light::Type::Spot;
    spot.position = {1, 4, 2};
    spot.direction = {0, -1, .2f};
    spot.range = 12;
    spot.inner = .2f;
    spot.outer = .4f;
    lvl.lights.push_back(spot);
    lvl.shadowDistance = 80;
    lvl.save("roundtrip.level");
    auto loaded = Level::load("roundtrip.level");
    CHECK(loaded.objects.size() == 3 && loaded.objects[1].body == Body::Dynamic &&
          loaded.objects[2].parent == 1)
    CHECK(loaded.lights.size() == 2 && loaded.lights[1].type == Light::Type::Spot && loaded.lights[1].range == 12 &&
          loaded.lights[1].outer == .4f && loaded.lights[1].direction.z == .2f && loaded.shadowDistance == 80)
    for (auto bad : {0, 1, 2}) {
        auto broken = lvl;
        auto& l = broken.lights[1];
        if (bad == 0)
            l.inner = .5f; // Inner cone wider than outer.
        else if (bad == 1)
            l.direction = {0, 0, 0};
        else
            broken.lights.resize(129);
        bool threw = false;
        try {
            broken.validate();
        } catch (const std::runtime_error&) {
            threw = true;
        }
        CHECK(threw)
    }
    std::filesystem::remove("roundtrip.level");
    Physics sim(loaded);
    for (int i = 0; i < 360; i++)
        sim.step(1.f / 120);
    auto poses = sim.matrices();
    CHECK(poses[1].m[13] > .47f && poses[1].m[13] < .52f)
    CHECK(poses[2].m[13] > 1.47f && poses[2].m[13] < 1.52f)
    sim.impulse(1, {0, 5, 0});
    for (int i = 0; i < 30; i++)
        sim.step(1.f / 120);
    CHECK(sim.matrices()[1].m[13] > 1)
    loaded.objects[0].parent = 2;
    try {
        loaded.validate();
        return 1;
    } catch (const std::runtime_error&) {
    }
    std::cout << "Asset jobs, scene files, collisions, parenting and impulses passed\n";
    {
        Level authored;
        authored.objects.resize(4);
        authored.objects[0].transform.position = {2, 0, 0};
        authored.objects[1].transform.position = {0, 8, 0};
        authored.objects[1].body = Body::Fixed;
        authored.objects[2].parent = 0;
        authored.objects[2].transform.position = {1, 0, 0};
        authored.objects[3].parent = 2;
        authored.objects[3].transform.position = {0, 0, 3};
        authored.save("hierarchy.level");
        auto edit = Level::load("hierarchy.level");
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
        edit.save("hierarchy.level");
        auto saved = Level::load("hierarchy.level");
        std::filesystem::remove("hierarchy.level");
        for (auto* source : {&edit, &saved}) {
            Physics play(*source);
            Components scripts(play);
            std::vector<Matrix> running;
            play.matrices(running);
            CHECK(running.size() == frame.size())
            for (size_t i = 0; i < frame.size(); ++i)
                for (int j = 0; j < 16; ++j)
                    CHECK(std::abs(frame[i].m[j] - running[i].m[j]) < .0001f)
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
            CHECK(scripts.hidden().contains(3) && source->objects[3].visible)
            scripts.show(3, false);
            scripts.show(2, true);
            CHECK(!scripts.hidden().contains(2) && scripts.hidden().contains(3))
            scripts.show(3, true);
            CHECK(scripts.hidden().empty() && source->matrices()[3].m[12] == 7)
            std::vector<size_t> region{2, 3};
            auto memory = scripts.remove(region);
            CHECK(memory.moved.at(0).position.x == 4 && scripts.object(2).model.empty())
            play.add(region, *source);
            scripts.add(region, *source, &memory);
            play.matrices(running);
            CHECK(running[3].m[12] == 4 && running[3].m[14] == 3)
        }
        std::cout << "Shared edit and simulation hierarchy passed\n";
    }
    {
        Level scene;
        Object gate, ball;
        gate.body = Body::Fixed;
        gate.collider = Collider::Box;
        gate.customShape = ColliderPart{Collider::Box, {-2, 0, 0}, {}, {1, 4, 1}};
        gate.colliders = {{Collider::Capsule, {2, 0, 0}, {}, {.5f, 4, 1}},
                          {Collider::Sphere, {}, {}, {1, 1, 1}, true},
                          {Collider::Box, {}, {0, 90, 0}, {8, 4, 3}, true}};
        ball.body = Body::Dynamic;
        ball.transform.scale = {.5f, .5f, .5f};
        scene.objects = {gate, ball};
        savePrefab(scene, 0, "compound.prefab");
        auto prefab = loadPrefab("compound.prefab");
        std::filesystem::remove("compound.prefab");
        CHECK(prefab.size() == 1 && prefab[0].customShape && prefab[0].colliders.size() == 3 && prefab[0].colliders[2].trigger)
        scene.save("compound.level");
        auto loaded = Level::load("compound.level");
        std::filesystem::remove("compound.level");
        auto& root = loaded.objects[0];
        CHECK(root.customShape && root.customShape->center.x == -2 && root.colliders.size() == 3)
        CHECK(root.colliders[2].rotation.y == 90 && root.colliders[1].trigger)
        Physics sim(loaded);
        auto ray = [&](float x) { return sim.raycast({x, 1, -6}, {0, 0, 1}, 12); };
        CHECK(!ray(0) && ray(-2) && ray(2) && std::abs(ray(2)->distance - 5.5f) < .02f)
        Character person(sim, {0, 0, 2});
        CHECK(person.touching() == std::vector<size_t>{0})
        CHECK(person.contactSlots().size() == 1 && person.contactSlots().front().second == 3)
        person.place({0, 0, 0});
        CHECK(person.contactSlots().size() == 2 && person.touching().size() == 1)
        auto step = [&]() { sim.step(1.f / 120); return sim.contacts(); };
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
        scene.objects[0].body = Body::Dynamic;
        scene.objects[1].body = Body::Fixed;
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
        std::cout << "Compound shapes and independent sensors passed\n";
    }
    {
        // Collision shapes. The arch is 4 m wide and 3 m high, with an opening 2 m wide and 2 m high.
        std::ofstream obj("arch.obj");
        int base = 0;
        auto block = [&](Vec3 lo, Vec3 hi) {
            for (int i = 0; i < 8; i++)
                obj << "v " << (i & 1 ? hi.x : lo.x) << " " << (i & 2 ? hi.y : lo.y) << " " << (i & 4 ? hi.z : lo.z) << "\n";
            for (auto f : {std::array{1, 3, 4, 2}, {5, 6, 8, 7}, {1, 2, 6, 5}, {3, 7, 8, 4}, {1, 5, 7, 3}, {2, 4, 8, 6}})
                obj << "f " << base + f[0] << " " << base + f[1] << " " << base + f[2] << " " << base + f[3] << "\n";
            base += 8;
        };
        block({-2, 0, -.5f}, {-1, 2, .5f});
        block({1, 0, -.5f}, {2, 2, .5f});
        block({-2, 2, -.5f}, {2, 3, .5f});
        obj.close();
        Level world;
        Object floor, arch;
        floor.body = arch.body = Body::Fixed;
        floor.transform.scale = {20, 1, 20};
        floor.transform.position.y = -.5f;
        arch.model = std::filesystem::absolute("arch.obj").string();
        world.objects = {floor, arch};
        auto hits = [&](Collider c, Vec3 from, Vec3 way) {
            world.objects[1].collider = c;
            auto hit = Physics(world).raycast(from, way, 20);
            return hit && hit->object == 1 ? hit->distance : -1;
        };
        const Vec3 front{0, 1, -5}, ahead{0, 0, 1};
        CHECK(std::abs(hits(Collider::Auto, front, ahead) - 4.5f) < .02f && std::abs(hits(Collider::Hull, front, ahead) - 4.5f) < .02f)
        CHECK(hits(Collider::Mesh, front, ahead) == -1)                                       // Through the opening.
        CHECK(std::abs(hits(Collider::Mesh, {1.5f, 1, -5}, ahead) - 4.5f) < .001f)             // Into a pillar.
        CHECK(std::abs(hits(Collider::Sphere, front + Vec3{0, .5f, 0}, ahead) - 3) < .02f)     // Radius 2, centre 1.5 m up.
        CHECK(std::abs(hits(Collider::Capsule, {0, 1.5f, -5}, ahead) - 3.5f) < .02f)            // Lies along X, radius 1.5.
        CHECK(hits(Collider::Box, {-1.95f, 5, 0}, {0, -1, 0}) > 0 && hits(Collider::Capsule, {-1.95f, 5, 0}, {0, -1, 0}) > 2.5f)
        // A person walks through the exact shape and is stopped by the box.
        for (auto c : {Collider::Auto, Collider::Mesh}) {
            world.objects[1].collider = c;
            Physics sim(world);
            Character person(sim, {0, 0, -3});
            for (int i = 0; i < 240; i++)
                person.move({0, -1, 3}, 1.f / 120);
            CHECK(c == Collider::Mesh ? person.feet().z > 2.5f : person.feet().z < -.7f)
        }
        // A ball lands on the exact shape: the outer side of the triangles is solid.
        {
            Object ball;
            ball.model = "@sphere";
            ball.body = Body::Dynamic;
            ball.transform.position = {0, 5, 0};
            auto scene = world;
            scene.objects.push_back(ball);
            Object crystal;
            crystal.model = (assets / "crystal.obj").string();
            crystal.body = Body::Dynamic;
            crystal.collider = Collider::Hull;
            crystal.transform.position = {6, 3, 0};
            scene.objects.push_back(crystal);
            Physics sim(scene);
            for (int i = 0; i < 360; i++)
                sim.step(1.f / 120);
            CHECK(std::abs(sim.position(2).y - 3.5f) < .03f && sim.position(3).y > .1f && sim.position(3).y < 2)
        }
        // Outlines: a box has 12 edges, and flat faces of the hull show no inner edges.
        world.objects[1].collider = Collider::Box;
        CHECK(colliderEdges(world.objects[1]).size() == 24)
        world.objects[1].collider = Collider::Hull;
        CHECK(colliderEdges(world.objects[1]).size() == 24)
        world.objects[1].collider = Collider::Mesh;
        CHECK(colliderEdges(world.objects[1]).size() > 48)
        world.objects[1].collider = Collider::Capsule;
        float left = 0, top = 0;
        for (auto p : colliderEdges(world.objects[1]))
            left = std::min(left, p.x), top = std::max(top, p.y);
        CHECK(std::abs(left + 2) < .02f && std::abs(top - 3) < .02f)
        // Files keep the shape. A level without special shapes has no extra section.
        world.objects[1].collider = Collider::Mesh;
        world.look.fog = .1f;
        world.save("shapes.level");
        auto back = Level::load("shapes.level");
        CHECK(back.objects[1].collider == Collider::Mesh && back.objects[0].collider == Collider::Auto && back.look == world.look)
        std::ofstream("shapes.level", std::ios::app) << "COLLIDERS 1 9 1\n";
        CHECK(rejects([&] { Level::load("shapes.level"); }))
        world.objects[1].collider = Collider::Auto;
        world.save("shapes.level");
        std::ifstream plain("shapes.level");
        std::string words((std::istreambuf_iterator<char>(plain)), {});
        plain.close();
        CHECK(words.find("COLLIDERS") == words.npos)
        world.objects[1].collider = Collider::Mesh;
        world.objects[1].body = Body::Dynamic;
        CHECK(rejects([&] { world.validate(); }))
        std::filesystem::remove("shapes.level");
        std::filesystem::remove("arch.obj");
        std::filesystem::remove("arch.obj.meta");
        std::cout << "Collision shapes passed\n";
    }
    {
        // Joints.
        using Type = BodyJoint::Type;
        auto thing = [](const char* name, Vec3 at, Vec3 scale, Body body = Body::Dynamic) {
            Object o;
            o.name = name;
            o.transform.position = at;
            o.transform.scale = scale;
            o.body = body;
            return o;
        };
        auto joint = [](Type type, int to = -1, Vec3 anchor = {}) {
            BodyJoint j;
            j.type = type, j.to = to, j.anchor = anchor;
            return j;
        };
        auto run = [](Physics& sim, int steps) {
            for (int i = 0; i < steps; i++)
                sim.step(1.f / 120);
        };
        auto near = [](Vec3 a, Vec3 b, float by = .02f) { return length(a - b) < by; };
        {
            // A pendulum keeps its distance to the pivot and swings through to the other side.
            Level l;
            l.objects = {thing("Bob", {2, 5, 0}, {.5f, .5f, .5f})};
            l.objects[0].joints = {joint(Type::Ball, -1, {-4, 0, 0})}; // 2 m, in model space.
            Physics sim(l);
            float lowest = 5, farthest = 2;
            for (int i = 0; i < 360; i++) {
                run(sim, 1);
                auto p = sim.position(0);
                CHECK(std::abs(length(p - Vec3{0, 5, 0}) - 2) < .02f)
                lowest = std::min(lowest, p.y), farthest = std::min(farthest, p.x);
            }
            auto ends = sim.joints();
            CHECK(lowest < 3.05f && farthest < -1.5f && ends.size() == 1 && near(ends[0].on, {0, 5, 0}) && near(ends[0].other, {0, 5, 0}))
        }
        {
            // A door opens to its limit on one side only and stays on its hinge.
            Level l;
            l.objects = {thing("Door", {.5f, 1, 0}, {1, 2, .1f})};
            auto hinge = joint(Type::Hinge, -1, {-.5f, 0, 0});
            hinge.limited = true, hinge.low = 0, hinge.high = 1.5f;
            l.objects[0].joints = {hinge};
            Physics open(l), shut(l);
            open.impulse(0, {0, 0, -3});
            shut.impulse(0, {0, 0, 3});
            float widest = 0;
            for (int i = 0; i < 240; i++) {
                run(open, 1), run(shut, 1);
                auto p = open.position(0);
                widest = std::max(widest, std::atan2(-p.z, p.x));
                CHECK(std::abs(p.y - 1) < .02f && std::abs(length(Vec3{p.x, 0, p.z}) - .5f) < .02f && shut.position(0).z < .03f)
            }
            CHECK(widest > 1.45f && widest < 1.55f)
        }
        {
            // A drawer moves along its axis up to its limit, and gravity does not pull it down.
            Level l;
            l.objects = {thing("Drawer", {0, 1, 0}, {1, 1, 1})};
            auto slider = joint(Type::Slider);
            slider.axis = {1, 0, 0}, slider.limited = true, slider.high = 2;
            l.objects[0].joints = {slider};
            Physics sim(l);
            sim.impulse(0, {5, 0, 0});
            float reach = 0;
            for (int i = 0; i < 240; i++)
                run(sim, 1), reach = std::max(reach, sim.position(0).x);
            CHECK(reach > 1.95f && reach < 2.05f && std::abs(sim.position(0).y - 1) < .02f && std::abs(sim.position(0).z) < .02f)
        }
        {
            // A rope is slack until its length is used. Its other end follows a lift.
            Level l;
            l.objects = {thing("Lift", {0, 6, 0}, {1, .2f, 1}, Body::Fixed), thing("Lamp", {0, 4, 0}, {.4f, .4f, .4f})};
            auto rope = joint(Type::Rope, 0);
            l.objects[1].joints = {rope};
            Physics sim(l);
            run(sim, 240);
            CHECK(near(sim.position(1), {0, 4, 0}))
            sim.place(0, {0, 7, 0});
            run(sim, 360);
            CHECK(std::abs(sim.position(1).y - 5) < .05f)
            sim.place(0, {0, 6, 0}); // Slack: it falls one meter, then hangs.
            run(sim, 6);
            CHECK(sim.position(1).y < 4.999f && sim.position(1).y > 4.5f)
            run(sim, 480);
            CHECK(std::abs(sim.position(1).y - 4) < .05f)
            // Without its support it falls. The joint must not act on a body that is out of the world.
            sim.enable(0, false);
            run(sim, 120);
            CHECK(sim.position(1).y < 1)
            sim.enable(1, false);
            sim.enable(0, true);
            run(sim, 10);
        }
        {
            // Welded boxes fall as one, overlap without pushing, and hit the floor together.
            Level l;
            l.objects = {thing("Floor", {0, -.5f, 0}, {20, 1, 20}, Body::Fixed), thing("Left", {0, 3, 0}, {1, 1, 1}),
                         thing("Right", {.8f, 3, 0}, {1, 1, 1})};
            l.objects[1].joints = {joint(Type::Weld, 2)}; // To a later object.
            Physics sim(l);
            run(sim, 30);
            CHECK(sim.position(1).y < 2.9f)
            run(sim, 330);
            CHECK(std::abs(sim.position(1).y - .5f) < .03f && near(sim.position(2) - sim.position(1), {.8f, 0, 0}, .03f))
            l.objects[1].joints.clear();
            Physics loose(l);
            run(loose, 360);
            CHECK(length(loose.position(2) - loose.position(1)) > .95f) // Without the joint they push apart.
        }
        // A bridge between two posts: each plank holds the one before, and the last one also the far post.
        Level bridge;
        bridge.objects = {thing("Post", {-3, 3, 0}, {1, 1, 1}, Body::Fixed), thing("Far post", {3, 3, 0}, {1, 1, 1}, Body::Fixed)};
        for (int i = 0; i < 5; i++) {
            auto plank = thing("Plank", {float(i - 2), 3, 0}, {.9f, .1f, 1});
            plank.joints = {joint(Type::Hinge, i ? i + 1 : 0, {-.5f / .9f, 0, 0})};
            plank.joints[0].axis = {0, 0, 1};
            bridge.objects.push_back(plank);
        }
        auto last = joint(Type::Hinge, 1, {.5f / .9f, 0, 0});
        last.axis = {0, 0, 1};
        bridge.objects[6].joints.push_back(last);
        {
            Physics sim(bridge);
            run(sim, 240);
            for (int i = 2; i < 7; i++)
                CHECK(sim.position(i).y > 2.8f)
            CHECK(sim.joints().size() == 6)
        }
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
        bridge.save("joints.level");
        auto back = Level::load("joints.level");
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
        {
            auto scene = bridge;
            scene.objects[2].joints.push_back(joint(Type::Ball));
            savePrefab(scene, 2, "plank.prefab");
            auto parts = loadPrefab("plank.prefab");
            CHECK(parts.size() == 1 && parts[0].joints.size() == 1 && parts[0].joints[0].to == -1)
            scene.objects[2].prefab = std::filesystem::absolute("plank.prefab").string();
            refreshPrefabs(scene, false);
            CHECK(scene.objects[2].joints.size() == 2)
            Level still;
            still.objects = {parts[0]};
            still.objects[0].joints.clear();
            still.objects[0].body = Body::Fixed;
            still.save("plank.prefab");
            refreshPrefabs(scene, false); // The plank is Fixed now, so it cannot have joints.
            CHECK(scene.objects[2].joints.empty() && scene.objects[3].joints.size() == 1)
            std::filesystem::remove("plank.prefab");
        }
        std::filesystem::remove("joints.level");
        std::cout << "Joints passed\n";
    }
    {
        // Collision layers, triggers, contact events and ray casts.
        Level world;
        world.objects.clear();
        auto add = [&](const char* name, Vec3 at, Vec3 scale, Body body) {
            Object o;
            o.name = name;
            o.transform.position = at;
            o.transform.scale = scale;
            o.body = body;
            world.objects.push_back(o);
            return world.objects.size() - 1;
        };
        auto floor = add("Floor", {0, -.5f, 0}, {20, 1, 20}, Body::Fixed);
        auto lander = add("Lander", {-3, 2, 0}, {1, 1, 1}, Body::Dynamic);
        auto ghost = add("Ghost", {3, 2, 0}, {1, 1, 1}, Body::Dynamic);
        auto faller = add("Faller", {0, 4, 0}, {1, 1, 1}, Body::Dynamic);
        auto gate = add("Gate", {0, 2, 0}, {3, .5f, 3}, Body::Fixed);
        world.objects[ghost].layer = 2;
        world.objects[ghost].collides = 0xffff & ~1u; // Ignores layer 0, where the floor is.
        world.objects[gate].trigger = true;
        world.objects[gate].layer = 3;
        auto path = std::filesystem::absolute("layers.level");
        world.save(path);
        auto back = Level::load(path);
        std::filesystem::remove(path);
        CHECK(back.objects[ghost].layer == 2 && back.objects[ghost].collides == 0xfffe && back.objects[gate].trigger &&
              !back.objects[lander].trigger)
        Physics sim(back);
        auto events = [&] {
            std::vector<Physics::Contact> all;
            for (int i = 0; i < 240; i++) {
                sim.step(1.f / 120);
                for (auto c : sim.contacts())
                    all.push_back(c);
            }
            return all;
        }();
        auto poses = sim.matrices();
        CHECK(poses[lander].m[13] > .45f && poses[lander].m[13] < .55f) // Rests on the floor.
        CHECK(poses[ghost].m[13] < -5)                                   // Fell through it.
        CHECK(poses[faller].m[13] > .45f && poses[faller].m[13] < .55f)  // Passed through the trigger, then landed.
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
        CHECK(down && down->object == floor && std::abs(down->point.y) < 1e-3f && down->normal.y > .99f &&
              std::abs(down->distance - 3) < 1e-3f)
        CHECK(!sim.raycast({0, 3, 5}, {0, -1, 0}, 10, 0xffff & ~1u)) // Layer 0 filtered out.
        CHECK(!sim.raycast({0, 3, 5}, {0, -1, 0}, 2))              // Too short.
        auto side = sim.raycast({-6, .5f, 0}, {1, 0, 0}, 10); // Hits the lander's left face.
        CHECK(side && side->object == lander && side->normal.x < -.99f && std::abs(side->point.x + 3.5f) < .02f)
        bool threw = false;
        try {
            sim.raycast({0, 0, 0}, {0, 0, 0}, 1);
        } catch (const std::invalid_argument&) {
            threw = true;
        }
        CHECK(threw)
        back.objects[gate].body = Body::Dynamic; // A trigger must be Fixed.
        threw = false;
        try {
            back.validate();
        } catch (const std::runtime_error&) {
            threw = true;
        }
        CHECK(threw)
        std::cout << "Collision layers, triggers, contact events and ray casts passed\n";
    }
    Scene scene;
    auto root = scene.create(), child = scene.create(), leaf = scene.create();
    scene.get(root).local.position = {4, 0, 0};
    scene.get(root).local.scale = {2, 2, 2};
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
    try {
        scene.get(child);
        return 1;
    } catch (const std::out_of_range&) {
    }
    for (int fps : {30, 60, 144, 240}) {
        FixedClock<> clock;
        int ticks = 0;
        for (int i = 0; i < fps; i++)
            clock.advance(1. / fps, [&] { ++ticks; });
        CHECK(ticks == 120)
        clock.advance(10, [&] { ++ticks; });
        CHECK(ticks == 150)
    }
    CellWindow<int, 16, 1, 2> cells;
    cells.update(-.01);
    CHECK(cells.center == -1 && cells.cells.size() == 4 && cells.cells.contains(-2))
    cells.cells.at(1) = 42;
    cells.update(16);
    CHECK(cells.cells.at(1) == 42 && !cells.cells.contains(-2))
    cells.update(10000);
    CHECK(cells.cells.size() == 4 && cells.cells.contains(625))
    std::cout << "Scene hierarchy, lifetime, timing and residency passed\n";

    for (Vec3 r : {Vec3{.3f, -1.1f, 2.4f}, Vec3{0, 0, 0}, Vec3{-2.9f, .7f, -.2f}}) {
        Transform t{{1, -2, 3}, r, {.5f, 2, 3}};
        auto back = decompose(t.matrix()).matrix();
        auto original = t.matrix();
        for (int i = 0; i < 16; i++)
            CHECK(std::abs(back.m[i] - original.m[i]) < 1e-4f)
    }
    for (auto name : {"beacon.gltf", "beacon.glb"}) {
        auto file = (assets / name).string();
        auto parts = importGltf(file);
        CHECK(parts.size() == 5 && parts[0].name == "Beacon" && parts[0].model.empty())
        CHECK(parts[1].parent == 0 && parts[2].parent == 0 && parts[3].parent == 0 && parts[4].parent == 0)
        CHECK(parts[3].name == "Lamp" && std::abs(parts[3].transform.scale.y - .4f) < 1e-5f &&
              std::abs(parts[3].transform.position.y - 1.45f) < 1e-5f)
        auto beacon = parts[0].transform.matrix(); // +30 degrees about +Y in glTF, mirrored into left-handed space.
        CHECK(std::abs(beacon.m[0] - .8660254f) < 1e-5f && std::abs(beacon.m[2] - .5f) < 1e-5f)
        CHECK(parts[4].model.empty() && std::abs(parts[4].transform.scale.x - .01f) < 1e-6f)
        auto& stone = parts[1].material;
        CHECK(!stone.texture.empty() && !stone.normal.empty() && !stone.surface.empty() && stone.emission.empty())
        CHECK(parts[2].material.emissive.r == 1 && parts[3].material.emissive.g > .4f)
        auto body = readModel(parts[1].model);
        CHECK(body.size() == 36 && body[0].tangent[3] != 0)
        auto lamp = readModel(parts[3].model);
        CHECK(lamp.size() == 36 && std::abs(lamp[0].tangent[0] * lamp[0].tangent[0] + lamp[0].tangent[1] * lamp[0].tangent[1] +
                                            lamp[0].tangent[2] * lamp[0].tangent[2] - 1) < 1e-4f)
        // Triangles that meet share their tangents, also when the file has none. Else every corner is drawn again.
        auto smooth = readModel((assets / "tree.glb#mesh0.0").string());
        CHECK(smooth.size() <= 12188 * 3)
        CHECK(readModel((assets / "branch.glb#mesh0.0").string()).size() <= 714 * 3)
        CHECK(readModel((assets / "grass.glb#mesh0.0").string()).size() <= 2304 * 3)
        CHECK(readModel((assets / "stone.glb#mesh0.0").string()).size() <= 306 * 3)
        std::set<std::array<float, 12>> corners;
        for (auto& v : smooth)
            corners.insert(std::bit_cast<std::array<float, 12>>(v));
        CHECK(corners.size() < smooth.size() * 2 / 3)
        auto image = readImage(stone.normal);
        CHECK(image.width == 32 && image.height == 32 && image.pixels.size() == 32 * 32 * 4)
        Level imported;
        imported.objects = parts;
        imported.validate();
        auto poses = imported.matrices();
        CHECK(std::abs(poses[3].m[13] - 1.45f) < 1e-5f)
        imported.save("gltf.level");
        auto reloaded = Level::load("gltf.level");
        auto sameKey = [](const std::string& a, const std::string& b) {
            auto i = a.rfind('#'), j = b.rfind('#');
            auto norm = [](std::string f) { return std::filesystem::absolute(f).lexically_normal(); };
            return a.substr(i) == b.substr(j) && norm(a.substr(0, i)) == norm(b.substr(0, j));
        };
        CHECK(sameKey(reloaded.objects[1].material.normal, stone.normal) &&
              reloaded.objects[2].material.emissive.g == parts[2].material.emissive.g)
        std::filesystem::remove("gltf.level");
        releaseImports();
    }
    { // Lights and a camera, below a node that is turned 90 degrees about +Y.
        auto write = [](const char* generator) {
            std::ofstream("lamps.gltf") << R"({"asset":{"version":"2.0","generator":")" << generator << R"("},"extensionsUsed":["KHR_lights_punctual"],"scene":0,
                "extensions":{"KHR_lights_punctual":{"lights":[{"type":"point","color":[1,0.5,0],"intensity":683,"range":9},
                {"type":"spot","intensity":1366,"spot":{"innerConeAngle":0.2,"outerConeAngle":0.4}},{"type":"directional","intensity":1}]}},
                "cameras":[{"type":"perspective","perspective":{"yfov":0.7,"znear":0.1}}],
                "nodes":[{"name":"Group","translation":[0,1,0],"rotation":[0,0.70710678,0,0.70710678],"children":[1,2,3,4]},
                {"name":"Bulb","translation":[2,0,0],"extensions":{"KHR_lights_punctual":{"light":0}}},
                {"name":"Beam","extensions":{"KHR_lights_punctual":{"light":1}}},{"name":"Sun","extensions":{"KHR_lights_punctual":{"light":2}}},
                {"name":"Eye","translation":[0,0,5],"camera":0}],"scenes":[{"nodes":[0]}]})";
        };
        auto close = [](Vec3 a, Vec3 b) { return length(a - b) < 1e-4f; };
        write("A program");
        Level lit;
        lit.objects = importGltf("lamps.gltf");
        lit.validate();
        auto found = lamps(lit, lit.matrices());
        CHECK(found.size() == 3 && found[0].type == Light::Type::Point && found[1].type == Light::Type::Spot && found[2].type == Light::Type::Directional)
        CHECK(close(found[0].position, {0, 1, 2}) && found[0].range == 9 && found[0].color.g == .5f && close(found[1].direction, {-1, 0, 0}))
        CHECK(found[1].intensity == 1366 && std::abs(found[1].inner - .2f) < 1e-4f && std::abs(found[1].outer - .4f) < 1e-4f)
        lit.objects[0].transform.position.x = 7; // They move with their parent, and go out with it.
        CHECK(close(lamps(lit, lit.matrices())[0].position, {7, 1, 2}) && lamps(lit, lit.matrices(), {0}).empty())
        lit.objects[0].transform.position.x = 0;
        lit.objects[1].components[0].values["channel"] = 5;
        {
            Physics sim(lit);
            Components parts(sim);
            CHECK(parts.lamps(lit.matrices()).size() == 2)
            parts.set(2, "Lamp", "intensity", 4);
            CHECK(parts.lamps(lit.matrices())[0].intensity == 4)
        }
        {
            auto& eye = lit.objects[4].components.at(0);
            CHECK(eye.type == "Camera" && std::abs(eye.values.at("angle") - 40.107f) < .01f)
            Physics sim(lit);
            Components parts(sim);
            CHECK(!parts.eye()) // The view of a file waits until something asks for it.
            parts.set(4, "Camera", "on", 1);
            auto seen = parts.view(nullptr, 0, 0, 0);
            CHECK(seen && close(seen->eye, {5, 1, 0}) && close(seen->target, {4, 1, 0}) && std::abs(seen->fov - 40.107f) < .01f)
        }
        CHECK(lit.objects.size() == 5 && lit.objects[4].name == "Eye" && lit.objects[4].model.empty())
        auto eye = lit.matrices()[4];
        CHECK(close({eye.m[12], eye.m[13], eye.m[14]}, {5, 1, 0}) && close({eye.m[8], eye.m[9], eye.m[10]}, {-1, 0, 0}))
        releaseImports();
        write("Khronos glTF Blender I/O v5.1");
        CHECK(std::abs(importGltf("lamps.gltf")[2].components.at(0).values.at("intensity") - 2) < 1e-4f)
        releaseImports();
        std::filesystem::remove("lamps.gltf");
    }
    try {
        readModel((assets / "beacon.glb").string() + "#mesh9.0");
        return 1;
    } catch (const std::runtime_error&) {
    }
    {
        std::ofstream old("old.level");
        old << "LEVEL1 1 .5 1 .4 -2 3 -2 1 .5 .3 3.4 22 1\n"
               "\"Floor\" \"@box\" \"\" 0 0 0 0 0 0 1 1 1 1 1 1 .1 .45 1 1 .6 .2 1 1 -1\n";
    }
    auto old = Level::load("old.level");
    CHECK(old.objects.size() == 1 && old.objects[0].body == Body::Fixed && old.objects[0].material.normal.empty())
    std::filesystem::remove("old.level");
    {
        // LEVEL3 stores paths relative to the level, so the folder can move.
        namespace fs = std::filesystem;
        fs::remove_all("project");
        fs::create_directories("project/assets");
        fs::copy_file(assets / "crystal.obj", "project/assets/crystal.obj");
        fs::copy_file(assets / "beacon.glb", "project/assets/beacon.glb");
        Level portable;
        Object crystal;
        crystal.model = fs::absolute("project/assets/crystal.obj").string();
        crystal.material.normal = "@normal";
        Object part;
        part.model = fs::absolute("project/assets/beacon.glb").string() + "#mesh0.1";
        part.material.texture = fs::absolute("project/assets/beacon.glb").string() + "#image0";
        portable.objects = {crystal, part};
        portable.save("project/scene.level");
        std::stringstream text;
        text << std::ifstream("project/scene.level").rdbuf();
        CHECK(text.str().find("\"assets/crystal.obj\"") != std::string::npos &&
              text.str().find("\"assets/beacon.glb#image0\"") != std::string::npos &&
              text.str().find(":/") == std::string::npos && text.str().find(":\\\\") == std::string::npos)
        fs::rename("project", "moved");
        auto moved = Level::load("moved/scene.level");
        CHECK(fs::path(moved.objects[0].model) == fs::absolute("moved/assets/crystal.obj").lexically_normal() &&
              moved.objects[0].material.normal == "@normal")
        CHECK(moved.objects[1].model.ends_with("#mesh0.1") && readModel(moved.objects[1].model).size() == 36)
        CHECK(readImage(moved.objects[1].material.texture).width == 32)
        releaseImports();
        fs::remove_all("moved");
    }
    std::cout << "glTF and GLB import, transform decomposition and level versions passed\n";

    {
        // Frame graph: culling, ordering, aliasing and errors.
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
            return std::pair{plan, g.resources()};
        };
        std::vector<std::string> ran;
        auto [plan, res] = build(true, ran);
        CHECK(ran == (std::vector<std::string>{"scene", "bright", "down", "up", "tonemap", "fxaa"}))
        CHECK(plan.culled == 1 && plan.views == 7 && plan.slot[0] == -1)
        // hdr is read by tonemap, so ldr (same desc) cannot reuse it. "up" reads "bright", so they cannot
        // share either: hdr, depth, bright, down, up and ldr need 6 textures.
        CHECK(plan.slots.size() == 6 && plan.slot[1] != plan.slot[6])
        ran.clear();
        auto [quiet, res2] = build(false, ran);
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
        try {
            broken.pass("reader", {never}, {}, {});
            return 1;
        } catch (const std::logic_error&) {
        }
        // In-place modify: a prepass writes depth, the scene reads and writes it. A second plain writer throws.
        FrameGraph modify;
        auto depth = modify.create("depth", {8, 8, TextureFormat::D32F});
        auto color = modify.create("color", {8, 8});
        modify.pass("prepass", {}, {depth}, {});
        modify.pass("scene", {depth}, {color, depth}, {});
        modify.output(color);
        auto& mp = modify.compile();
        CHECK(mp.passes.size() == 2 && mp.slots.size() == 2 && mp.slot[depth] != mp.slot[color])
        try {
            modify.pass("overwrite", {}, {depth}, {});
            return 1;
        } catch (const std::logic_error&) {
        }
        std::cout << "Frame graph culling, ordering and aliasing passed\n";
    }
    {
        // Environment: the default sky gives more light from above than below, and a full mip chain.
        Level skyLevel;
        auto skyEnv = buildEnvironment("", skyLevel.zenith, skyLevel.horizon, skyLevel.ground);
        auto& sh = skyEnv.sh;
        float up = sh[0][2] + sh[1][2] - sh[8][2], down = sh[0][2] - sh[1][2] - sh[8][2]; // n = (0, +-1, 0), blue
        CHECK(skyEnv.mips.size() == 9 && skyEnv.mips[0].width == 256 && skyEnv.mips[8].width == 1 &&
              skyEnv.mips[0].rgba.size() == 256 * 128 * 4 && up > 2 * down && down > 0)
        // A uniform Radiance HDR file of radiance L gives irradiance pi L and radiance L at every level.
        {
            std::ofstream hdr("uniform.hdr", std::ios::binary);
            hdr << "#?RADIANCE\nFORMAT=32-bit_rle_rgbe\n\n-Y 2 +X 4\n";
            for (int i = 0; i < 8; i++)
                hdr.write("\x80\x80\x80\x83", 4); // 128 * 2^(131 - 136) = 4
        }
        auto flat = buildEnvironment("uniform.hdr", 0u, 0u, 0u);
        std::filesystem::remove("uniform.hdr");
        // stb decodes RGBE with half-step rounding, so the stored value is 128.5 / 32.
        CHECK(std::abs(flat.sh[0][0] - 4.0156f * 3.14159265f) < .05f && std::abs(flat.sh[1][0]) < .05f &&
              std::abs(flat.mips[0].rgba[0] - 4.0156f) < .01f && std::abs(flat.mips[4].rgba[0] - 4.0156f) < .05f)
        // Turned: a white column of the image goes a quarter of the way around.
        {
            std::ofstream strip("strip.ppm", std::ios::binary);
            strip << "P6\n8 2\n255\n";
            for (int i = 0; i < 16; i++)
                strip.write(i % 8 == 1 ? "\xff\xff\xff" : "\0\0\0", 3);
        }
        auto lit = [](const Environment& e, int column) { return e.mips[0].rgba[size_t(64 * 256 + column * 32 + 16) * 4] > .5f; };
        const auto straight = buildEnvironment("strip.ppm", 0u, 0u, 0u), turned = buildEnvironment("strip.ppm", 0u, 0u, 0u, 90), left = buildEnvironment("strip.ppm", 0u, 0u, 0u, -90);
        std::filesystem::remove("strip.ppm");
        CHECK(lit(straight, 1) && !lit(straight, 3) && lit(turned, 3) && !lit(turned, 1) && lit(left, 7) && !lit(left, 1))
        bool missing = false;
        try {
            buildEnvironment("absent.hdr", 0u, 0u, 0u);
        } catch (const std::runtime_error&) {
            missing = true;
        }
        CHECK(missing)
        // LEVEL5 keeps the environment settings, with the file path relative to the level.
        skyLevel.ambient = .7f;
        skyLevel.zenith = 0x102030;
        skyLevel.environment = (std::filesystem::current_path() / "sky.hdr").string();
        skyLevel.save("env.level");
        std::ifstream saved("env.level");
        std::string header;
        std::getline(saved, header);
        saved.close();
        auto back = Level::load("env.level");
        std::filesystem::remove("env.level");
        CHECK(header.starts_with("LEVEL9") && header.ends_with("\"sky.hdr\"") && back.ambient == .7f &&
              std::abs(back.zenith.b - float(0x30) / 255) < 1e-6f &&
              std::filesystem::path(back.environment) == std::filesystem::absolute("sky.hdr").lexically_normal())
        // The look is stored only when it differs from the defaults.
        CHECK(back.look == PostSettings{})
        skyLevel.save("look.level");
        std::ifstream plain("look.level");
        std::string words((std::istreambuf_iterator<char>(plain)), {});
        plain.close();
        CHECK(words.find("LOOK") == words.npos && words.find("TURN") == words.npos)
        skyLevel.turn = -42.5f, skyLevel.save("look.level");
        CHECK(Level::load("look.level").turn == -42.5f)
        skyLevel.turn = 0;
        skyLevel.look.fog = .02f;
        skyLevel.look.exposure = 1.5f;
        skyLevel.look.antialias = false;
        skyLevel.save("look.level");
        CHECK(Level::load("look.level").look == skyLevel.look)
        std::ofstream("look.level", std::ios::app) << "more\n";
        CHECK(rejects([&] { Level::load("look.level"); }))
        std::filesystem::remove("look.level");
        skyLevel.look.fogHeight = 0;
        CHECK(rejects([&] { skyLevel.validate(); }))
        skyLevel.look = {};
        std::cout << "Environment passed\n";
    }
    {
        // Multi-object edits: A > B > C hierarchy plus a root D.
        Level g;
        Object a, b, c, d;
        a.transform.position = {1, 0, 0};
        b.parent = 0;
        b.transform.position = {0, 2, 0};
        c.parent = 1;
        c.transform.position = {1, 0, 0};
        d.transform.position = {0, 0, 3};
        g.objects = {a, b, c, d};
        auto worldOf = [&](int i) {
            auto m = g.matrices()[i];
            return Vec3{m.m[12], m.m[13], m.m[14]};
        };
        auto near = [](Vec3 p, Vec3 q) { return std::abs(p.x - q.x) + std::abs(p.y - q.y) + std::abs(p.z - q.z) < 1e-4f; };
        Matrix shift = Transform{{0, 0, 5}}.matrix();
        transformObjects(g, {1, 0, 0}, shift); // B is skipped: it moves with A.
        CHECK(near(g.objects[0].transform.position, {1, 0, 5}) && near(g.objects[1].transform.position, {0, 2, 0}) &&
              near(worldOf(2), {2, 2, 5}))
        Transform turn;
        turn.rotation.y = 1.5707963f;
        auto r = turn.matrix();
        transformObjects(g, {3}, r); // World-space quarter turn: D's position turns with the delta.
        CHECK(near(worldOf(3), {3 * r.m[8], 3 * r.m[9], 3 * r.m[10]}) && std::abs(r.m[8]) > .99f && std::abs(g.objects[3].transform.rotation.y - 1.5707963f) < 1e-4f)
        auto before = worldOf(2);
        removeObjects(g, {1, 1});
        CHECK(g.objects.size() == 3 && g.objects[1].parent == 0 && near(worldOf(1), before) && g.objects[2].parent == -1)
        auto copies = duplicateObjects(g, {1, 0});
        CHECK(copies == std::vector<int>({3, 4}) && g.objects[3].parent == -1 && g.objects[4].parent == 3 &&
              g.objects[4].name == "Box copy" && near(worldOf(4), worldOf(1)))
        // A move keeps small scales and flattened balls. Only a ball with a body must be round.
        g.objects = {a, b, c};
        g.objects[0].model = "", g.objects[0].transform.scale = {.01f, .01f, .01f};
        g.objects[1].parent = -1, g.objects[1].model = "@sphere", g.objects[1].transform.scale = {4, 1, 200};
        g.objects[2].parent = -1, g.objects[2].model = "@sphere", g.objects[2].body = Body::Dynamic;
        transformObjects(g, {0, 1}, shift);
        auto small_ = g.objects[0].transform.scale, flat = g.objects[1].transform.scale;
        CHECK(std::abs(small_.x - .01f) < 1e-6f && std::abs(flat.x - 4) < 1e-4f && std::abs(flat.y - 1) < 1e-4f && std::abs(flat.z - 200) < 1e-2f)
        Transform squash;
        squash.scale = {2, 1e-3f, 1};
        transformObjects(g, {2}, squash.matrix());
        CHECK(g.objects[2].transform.scale.x == g.objects[2].transform.scale.y && allowedScale(g.objects[2], {1e-3f, 1, 1}).z == .05f)
        g.validate();
        std::cout << "Multi-object edits passed\n";
        // Another parent, also one that is later in the list. Edit mode, a file and play agree about the places.
        Level t;
        for (auto name : {"Floor", "Cup", "Arm", "Table", "Ball", "Weight"}) {
            t.objects.emplace_back().name = name;
            t.objects.back().transform.position = {float(t.objects.size()), 2, 1};
        }
        t.objects[0].body = Body::Fixed;
        t.objects[4].body = t.objects[5].body = Body::Dynamic;
        t.objects[4].joints = {{.to = 5}};
        t.objects[3].model = "", t.objects[3].transform.rotation = {.2f, 1, 0}, t.objects[3].transform.scale = {2, 2, 2};
        t.objects[1].components = {{"Move", {{"x", 3}, {"seconds", 1}}}};
        auto find = [](const Level& l, const std::string& name) {
            return int(std::find_if(l.objects.begin(), l.objects.end(), [&](auto& o) { return o.name == name; }) - l.objects.begin());
        };
        auto same = [&](const Level& one, const std::vector<Matrix>& p, const Level& two, const std::vector<Matrix>& q) {
            for (size_t i = 0; i < p.size(); i++)
                for (int k = 0; k < 16; k++)
                    if (std::abs(p[i].m[k] - q[find(two, one.objects[i].name)].m[k]) > 1e-3f)
                        return false;
            return p.size() == q.size();
        };
        const auto start = t;
        auto index = reparentObjects(t, {1}, 3);
        CHECK(index == std::vector<int>({0, 2, 3, 1, 4, 5}) && t.objects[1].name == "Table" && t.objects[2].parent == 1 && t.objects[4].joints[0].to == 5)
        CHECK(same(start, start.matrices(), t, t.matrices()))
        reparentObjects(t, {find(t, "Arm")}, find(t, "Cup"));
        CHECK(same(start, start.matrices(), t, t.matrices()))
        const auto nested = t;
        CHECK(rejects([&] { reparentObjects(t, {find(t, "Table")}, find(t, "Arm")); }) && rejects([&] { reparentObjects(t, {1}, 1); }) &&
              rejects([&] { reparentObjects(t, {find(t, "Ball")}, 1); }) && same(nested, nested.matrices(), t, t.matrices()))
        transformObjects(t, {1}, shift);
        CHECK(near({t.matrices()[find(t, "Arm")].m[12], 0, t.matrices()[find(t, "Arm")].m[14]}, {3, 0, 6}))
        t.save("parents.level");
        auto opened = Level::load("parents.level");
        CHECK(same(t, t.matrices(), opened, opened.matrices()) && opened.objects[find(opened, "Cup")].components == start.objects[1].components)
        CHECK(same(opened, opened.matrices(), opened, Physics(opened).matrices()))
        reparentObjects(opened, {find(opened, "Cup"), find(opened, "Arm")}, -1); // The arm stays on the cup.
        CHECK(opened.objects[find(opened, "Cup")].parent == -1 && opened.objects[find(opened, "Arm")].parent == find(opened, "Cup") &&
              same(t, t.matrices(), opened, opened.matrices()))
        // Objects from another scene refer to each other, not to what was here.
        int first = appendObjects(opened, start.objects);
        CHECK(first == 6 && opened.objects[10].joints[0].to == 11)
        opened.validate();
        std::cout << "Parents passed\n";
    }
    {
        // Thumbnails: a 4 x 2 image of black and white columns pairs averages to grey at 2 x 1.
        Image src{4, 2, {}};
        for (int i = 0; i < 8; i++)
            for (int c = 0; c < 4; c++)
                src.pixels.push_back(c == 3 || i % 2 ? 255 : 0);
        auto t = thumbnail(src, 2);
        CHECK(t.width == 2 && t.height == 1 && t.pixels.size() == 8 && t.pixels[0] == 127 && t.pixels[3] == 255)
        CHECK(thumbnail(src, 8).width == 4)
        auto tall = thumbnail(Image{3, 300, std::vector<uint8_t>(3 * 300 * 4, 9)}, 64);
        CHECK(tall.width == 1 && tall.height == 64 && tall.pixels[0] == 9)
        std::cout << "Thumbnails passed\n";
    }
    {
        // Shared material files: LEVEL6 links, reload from the file, fallback when it is missing.
        namespace fs = std::filesystem;
        fs::create_directories("mat-test/materials");
        Material red;
        red.color = 0xff0000;
        red.roughness = .8f;
        red.texture = fs::absolute("mat-test/grid.png").string();
        saveMaterial(red, "mat-test/materials/red.material");
        auto back = loadMaterial("mat-test/materials/red.material");
        CHECK(back.roughness == .8f && back.color.r == 1 && fs::path(back.texture) == fs::absolute("mat-test/grid.png"))
        Level shared;
        Object a, b;
        a.materialFile = b.materialFile = fs::absolute("mat-test/materials/red.material").string();
        a.material = b.material = red;
        shared.objects = {a, b};
        shared.save("mat-test/shared.level");
        red.roughness = .2f;
        saveMaterial(red, "mat-test/materials/red.material"); // Edited elsewhere: the level picks it up.
        auto reloaded = Level::load("mat-test/shared.level");
        CHECK(reloaded.objects[1].material.roughness == .2f &&
              fs::path(reloaded.objects[0].materialFile) == fs::absolute("mat-test/materials/red.material"))
        fs::remove("mat-test/materials/red.material");
        red.uneven = .25f, red.scatter = .75f, red.specular = 0, red.grain = -.5f;
        saveMaterial(red, "mat-test/ice.material");
        CHECK(loadMaterial("mat-test/ice.material") == red)
        shared.objects[1].material = red, shared.objects[1].materialFile.clear();
        shared.save("mat-test/ice.level");
        const auto ice = Level::load("mat-test/ice.level");
        CHECK(ice.objects[0].material.scatter == 0 && ice.objects[1].material == red)
        std::ofstream("mat-test/odd.material") << "MATERIAL3 \"\" 1 0 0 .5 .5 \"\" \"\" \"\" \"\" 0 0 0 1 1 1 glitter 1";
        bool odd = false;
        try {
            loadMaterial("mat-test/odd.material");
        } catch (const std::runtime_error&) {
            odd = true;
        }
        CHECK(odd)
        auto fallback = Level::load("mat-test/shared.level"); // Missing file: the saved copy (.8) is used.
        CHECK(fallback.objects[0].material.roughness == .8f && !fallback.objects[0].materialFile.empty())
        std::ofstream("mat-test/bad.material") << "MATERIAL1 \"\" 2 0 0 .5 .5";
        bool rejected = false;
        try {
            loadMaterial("mat-test/bad.material");
        } catch (const std::exception&) {
            rejected = true;
        }
        CHECK(rejected)
        fs::remove_all("mat-test");
        std::cout << "Material files passed\n";
    }
    {
        // Prefabs: save a crate (root + lid), place two instances, change the file, reload.
        namespace fs = std::filesystem;
        fs::create_directories("prefab-test");
        Level source;
        Object crate, lid, other;
        crate.name = "Crate";
        crate.transform.position = {5, 0, 5};
        lid.name = "Lid";
        lid.parent = 0;
        lid.transform.position = {0, .5f, 0};
        source.objects = {crate, lid, other};
        savePrefab(source, 0, "prefab-test/crate.prefab");
        auto parts = loadPrefab("prefab-test/crate.prefab");
        CHECK(parts.size() == 2 && parts[0].transform.position.x == 0 && parts[1].parent == 0 && parts[1].name == "Lid")
        Level scene;
        scene.objects = {other};
        for (float x : {-3.f, 3.f}) {
            int offset = int(scene.objects.size());
            for (auto o : parts) {
                if (o.parent >= 0)
                    o.parent += offset;
                scene.objects.push_back(o);
            }
            scene.objects[offset].transform.position.x = x;
            scene.objects[offset].prefab = fs::absolute("prefab-test/crate.prefab").string();
        }
        scene.objects[1].name = "Left crate";
        scene.save("prefab-test/scene.level");
        source.objects[1].transform.position.y = 2; // Raise the lid in the prefab only.
        source.objects[1].name = "High lid";
        savePrefab(source, 0, "prefab-test/crate.prefab");
        auto loaded = Level::load("prefab-test/scene.level");
        int lids = 0;
        for (auto& o : loaded.objects)
            if (o.name == "High lid") {
                ++lids;
                CHECK(o.transform.position.y == 2 && o.parent >= 0 && !loaded.objects[o.parent].prefab.empty())
            }
        CHECK(lids == 2 && loaded.objects.size() == 5 && loaded.objects[1].name == "Left crate" &&
              loaded.objects[1].transform.position.x == -3 && loaded.objects[3].transform.position.x == 3) // Each part keeps its index.
        fs::remove("prefab-test/crate.prefab");
        auto kept = Level::load("prefab-test/scene.level"); // Missing file: saved parts stay.
        CHECK(kept.objects.size() == 5 && kept.objects[2].name == "Lid")
        bool strict = false;
        try {
            refreshPrefabs(kept, false);
        } catch (const std::exception&) {
            strict = true;
        }
        CHECK(strict)
        Level twoRoots;
        twoRoots.objects = {crate, other};
        twoRoots.save("prefab-test/bad.prefab");
        bool rejected = false;
        try {
            loadPrefab("prefab-test/bad.prefab");
        } catch (const std::exception&) {
            rejected = true;
        }
        CHECK(rejected)
        // Plants that copy a part of an instance stay, also when the file gets a new part before it.
        Object land;
        land.name = "Land", land.model = "@terrain";
        Terrain ground(32, 64);
        ground.kinds = {{2, 4}};
        ground.plant(0, 0, 0, 20, 2, 3);
        CHECK(ground.plants.size() > 5)
        land.terrain = std::make_shared<Terrain>(ground);
        auto put = [&](Level& to, const fs::path& file, int parent) {
            int offset = int(to.objects.size());
            auto list = loadPrefab(file);
            list[0].prefab = fs::absolute(file).string();
            for (auto o : list)
                o.parent = o.parent < 0 ? parent : o.parent + offset, to.objects.push_back(o);
        };
        savePrefab(source, 0, "prefab-test/crate.prefab");
        Level garden;
        garden.objects = {land};
        put(garden, "prefab-test/crate.prefab", -1);
        garden.save("prefab-test/garden.level");
        auto plantsCopy = [&](const char* name) {
            auto l = Level::load("prefab-test/garden.level");
            auto& t = *l.objects[0].terrain;
            return t.plants == ground.plants && t.kinds.size() == 1 && l.objects[t.kinds[0].object].name == name;
        };
        CHECK(plantsCopy("High lid"))
        Object handle = lid;
        handle.name = "Handle";
        source.objects = {crate, handle, source.objects[1]};
        savePrefab(source, 0, "prefab-test/crate.prefab");
        CHECK(plantsCopy("High lid"))
        source.objects[2].name = "Cover"; // A new name: the part in the same place replaces it.
        savePrefab(source, 0, "prefab-test/crate.prefab");
        CHECK(plantsCopy("Handle"))
        // A prefab that no longer fits its levels: they open with their saved parts.
        source.objects = {crate, lid};
        savePrefab(source, 0, "prefab-test/crate.prefab");
        Level full, nested;
        put(full, "prefab-test/crate.prefab", -1);
        while (full.objects.size() < maxObjects) { // Not from the file each time: that takes long.
            full.objects.push_back(full.objects[0]), full.objects.push_back(full.objects[1]);
            full.objects.back().parent = int(full.objects.size()) - 2;
        }
        full.save("prefab-test/full.level");
        nested.objects = {other};
        put(nested, "prefab-test/crate.prefab", 0);
        nested.save("prefab-test/nested.level");
        source.objects = {crate, lid, lid};
        source.objects[0].body = Body::Fixed;
        savePrefab(source, 0, "prefab-test/crate.prefab");
        CHECK(Level::load("prefab-test/full.level").objects.size() == maxObjects)
        CHECK(Level::load("prefab-test/nested.level").objects.size() == 3)
        { // What an instance has of its own stays, and the rest follows the file.
            const fs::path file = "prefab-test/chest.prefab", place = "prefab-test/own.level";
            const auto named = [](const char* name, int parent, float x) {
                Object o;
                o.name = name, o.parent = parent, o.transform.position.x = x;
                return o;
            };
            const auto find = [](const Level& l, const std::string& name) {
                for (int i = 0; i < int(l.objects.size()); i++)
                    if (l.objects[size_t(i)].name == name)
                        return i;
                return -1;
            };
            const auto same = [&](const Level& a, const Level& b) {
                a.save("prefab-test/a.level"), b.save("prefab-test/b.level");
                return readText("prefab-test/a.level") == readText("prefab-test/b.level");
            };
            Level chest;
            chest.objects = {named("Chest", -1, 0), named("Lid", 0, 1), named("Lock", 1, 2), named("Foot", 0, 3), named("Foot", 0, 4)};
            savePrefab(chest, 0, file);
            Level l;
            l.objects = {other, land};
            for (int k = 0; k < 3; k++) {
                auto list = loadPrefab(file);
                list[0].name = "Chest " + std::to_string(k), list[0].transform.position.x = float(k) * 10;
                linkPrefab(l, appendObjects(l, list), file);
            }
            const int first = 2, second = 7, third = 12;
            CHECK(prefabChanges(l, first).empty())
            l.save(place);
            CHECK(readText(place).find("PREFABS") == std::string::npos) // As before, without changes.
            l.objects[size_t(first + 1)].transform.position.y = 9, l.objects[size_t(first + 1)].name = "Red lid";
            l.objects[size_t(first + 1)].material.color = {1, 0, 0};
            l.objects[size_t(first + 4)].visible = false; // The second of two with one name.
            l.objects[size_t(second)].components = {{"Move", {{"x", 1}}}};
            auto kinds = ground;
            kinds.kinds[0].object = second + 1; // The land grows copies of the second lid.
            l.objects[1].terrain = std::make_shared<Terrain>(kinds);
            auto sword = named("Sword", first + 1, 5);
            sword.model = "@sphere";
            l.objects.push_back(sword);
            removeObjects(l, {third + 1, third + 2}); // The third has no lid.
            const auto changes = prefabChanges(l, first);
            CHECK((changes == std::vector<std::string>{"Red lid: name, position, material", "Foot: visible", "Sword: added"}))
            CHECK((prefabChanges(l, third) == std::vector<std::string>{"Lid: removed", "Lock: removed"}))
            l.save(place);
            auto again = Level::load(place);
            CHECK(prefabChanges(again, first) == changes && same(again, l))
            CHECK(same(Level::load(place, true), l)) // Also a scene that AQUA recovers.
            fs::rename(file, "prefab-test/away");
            CHECK(same(Level::load(place), l)) // Nothing is lost while the file is missing.
            fs::rename("prefab-test/away", file);
            // The file changes: another order, a new part, a moved lid, no first foot, and a hinge on the lid.
            chest.objects = {named("Chest", -1, 0), named("Gem", 0, 6), named("Lid", 0, 7), named("Lock", 2, 8), named("Hinge", 2, 9), named("Foot", 0, 4)};
            chest.objects[2].cast = false, chest.objects[0].material.color = {0, 1, 0};
            savePrefab(chest, 0, file);
            for (auto* from : {"the saved level", "the open level"}) {
                auto now = from[4] == 's' ? Level::load(place) : l;
                refreshPrefabs(now, false);
                auto& o = now.objects;
                const int lid = find(now, "Red lid"), gem = find(now, "Gem"), blade = find(now, "Sword");
                CHECK(lid >= 0 && o[size_t(lid)].transform.position.x == 1 && o[size_t(lid)].transform.position.y == 9 && !o[size_t(lid)].cast && o[size_t(lid)].material.color.g == 0)
                CHECK(gem >= 0 && o[size_t(gem)].transform.position.x == 6 && blade >= 0 && o[size_t(blade)].parent == lid && o[size_t(blade)].model == "@sphere")
                CHECK(o[size_t(find(now, "Lock"))].transform.position.x == 8 && o[size_t(find(now, "Hinge"))].parent == lid)
                const int two = find(now, "Chest 1"), three = find(now, "Chest 2");
                CHECK(o[size_t(two)].components.size() == 1 && o[size_t(two)].material.color.g == 1 && o[size_t(two)].transform.position.x == 10)
                CHECK(o[1].terrain->plants == ground.plants && o[size_t(o[1].terrain->kinds[0].object)].name == "Lid" && o[size_t(o[1].terrain->kinds[0].object)].parent == two)
                CHECK((prefabChanges(now, three) == std::vector<std::string>{"Lid: removed", "Lock: removed", "Hinge: removed"}))
                CHECK(familyOf(now, three).size() == 3 && familyOf(now, two).size() == 6 && familyOf(now, find(now, "Chest 0")).size() == 7)
                auto twice = now;
                refreshPrefabs(twice, false);
                CHECK(same(twice, now))
                now.objects[size_t(three)].parts.reset(); // Reset to prefab.
                refreshPrefabs(now, false);
                CHECK(prefabChanges(now, three).empty() && familyOf(now, three).size() == 6)
            }
            // A moved file is no change. The files of an own model and of an added object count as used.
            auto renamed = l;
            renamed.objects[size_t(first + 2)].model = (assets / "beacon.glb").string();
            renamed.save(place);
            const auto users = findDependents("prefab-test", assets / "beacon.glb");
            CHECK(users.size() == 1 && users[0].filename() == "own.level")
            const auto count = prefabChanges(renamed, first).size();
            mapFiles(renamed, [](const fs::path& p) { return p.string() + "x"; });
            CHECK(prefabChanges(renamed, first).size() == count)
            // The instance has the lid in the gem, and then the file has the gem in the lid.
            Level circle;
            linkPrefab(circle, appendObjects(circle, loadPrefab(file)), file);
            circle.objects[2].parent = 1;
            chest.objects = {named("Chest", -1, 0), named("Lid", 0, 7), named("Gem", 1, 6)};
            savePrefab(chest, 0, file);
            refreshPrefabs(circle, false);
            CHECK(circle.objects.size() == 3 && circle.objects[size_t(find(circle, "Lid"))].parent == 0 && circle.objects[size_t(find(circle, "Gem"))].parent == find(circle, "Lid"))
        }
        { // A prefab inside a prefab: its file changes, and that comes to the outer file and to levels that only know the outer one.
            const fs::path wheel = "prefab-test/wheel.prefab", cart = "prefab-test/cart.prefab", yard = "prefab-test/yard.level";
            const auto named = [](const char* name, int parent, float x) {
                Object o;
                o.name = name, o.parent = parent, o.transform.position.x = x;
                return o;
            };
            Level small, big, world;
            small.objects = {named("Wheel", -1, 0), named("Hub", 0, 1)};
            savePrefab(small, 0, wheel);
            big.objects = {named("Cart", -1, 0)};
            for (float x : {-2.f, 2.f}) {
                const int at = appendObjects(big, loadPrefab(wheel));
                big.objects[size_t(at)].parent = 0, big.objects[size_t(at)].transform.position.x = x;
                linkPrefab(big, at, wheel);
            }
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
            CHECK(hubs(Level::load(yard), {1, 1}, {1, 9}, 5) && assetDependencies(cart) == std::vector{fs::absolute(wheel).lexically_normal()})
            small.objects[1].transform.position.x = 3, small.objects.push_back(named("Tire", 0, 0));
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
            loop.objects = {named("Wheel", -1, 0)};
            const int at = appendObjects(loop, loadPrefab(cart));
            loop.objects[size_t(at)].parent = 0;
            linkPrefab(loop, at, cart);
            CHECK(rejects([&] { savePrefab(loop, 0, wheel); }) && hubs(Level::load(yard), {4, 4}, {5, 9}, 7))
        }
        fs::remove_all("prefab-test");
        std::cout << "Prefabs passed\n";
    }
    {
        // A full level of boxes, edge to edge.
        Level pile;
        Object floor, box;
        floor.model = box.model = "@box";
        floor.body = Body::Fixed, box.body = Body::Dynamic;
        floor.transform.position = {5, -.5f, 5}, floor.transform.scale = {40, 1, 40};
        pile.objects = {floor};
        for (int i = 0; i < 1000; i++) {
            box.transform.position = {float(i % 10), i / 100 + .5f, float(i / 10 % 10)};
            pile.objects.push_back(box);
        }
        Physics physics(pile);
        for (int i = 0; i < 60; i++)
            physics.step(1.f / 120);
        CHECK(std::abs(physics.position(1000).y - 9.5f) < .1f)
        // Every kind of file reference.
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
        mapFiles(all, [&](const std::filesystem::path& p) { return seen += p.stem().string(), "new-" + p.string(); });
        std::sort(seen.begin(), seen.end());
        CHECK(seen == "abcdefghijk" && all.objects[0].model == "new-a.glb#mesh0.0" && all.objects[0].sound.file == "new-d" && all.objects[1].model == "@terrain")
        std::cout << "Full level physics and file references passed\n";
    }
    {
        // Stable asset IDs: references survive moves that carry the .meta sidecar.
        namespace fs = std::filesystem;
        auto root = fs::absolute("id-test");
        fs::remove_all(root);
        for (auto d : {"levels", "models", "textures", "materials"})
            fs::create_directories(root / d);
        fs::copy_file(assets / "crystal.obj", root / "models/rock.obj");
        fs::copy_file(assets / "grid.ppm", root / "textures/tiles.ppm");
        fs::copy_file(assets / "grid.ppm", root / "textures/loose.ppm");
        Material tiled;
        tiled.texture = (root / "textures/tiles.ppm").string();
        saveMaterial(tiled, root / "materials/tiled.material");
        Level scene;
        Object rock, plain;
        rock.model = (root / "models/rock.obj").string();
        rock.materialFile = (root / "materials/tiled.material").string();
        rock.material = tiled;
        plain.material.texture = (root / "textures/loose.ppm").string();
        scene.objects = {rock, plain};
        scene.save(root / "levels/scene.level");
        auto id = assetId(root / "models/rock.obj");
        CHECK(id.size() == 32 && id == assetId(root / "models/rock.obj") && fs::exists(root / "models/rock.obj.meta"))
        fs::create_directories(root / "art/props");
        moveAsset(root / "models/rock.obj", root / "art/props/boulder.obj"); // Studio's rename.
        fs::rename(root / "textures", root / "art/textures");                // A file manager move, with .meta.
        fs::rename(root / "art/textures/loose.ppm.meta", root / "loose.meta.bak"); // This one loses its ID.
        moveAsset(root / "art/props/boulder.obj", root / "art/props/Boulder.obj"); // Only the case changes.
        CHECK(fs::canonical(root / "art/props/boulder.obj").filename() == "Boulder.obj")
        CHECK(rejects([&] { moveAsset(root / "art/props/Boulder.obj", root / "levels/scene.level"); }))
        moveAsset(root / "art/props/Boulder.obj", root / "art/props/boulder.obj");
        auto found = Level::load(root / "levels/scene.level");
        CHECK(fs::path(found.objects[0].model) == root / "art/props/boulder.obj")
        CHECK(fs::path(found.objects[0].material.texture) == root / "art/textures/tiles.ppm")
        CHECK(!fs::exists(found.objects[1].material.texture)) // No .meta: not found, the path stays.
        CHECK(findAssets(root).size() == 3 && // rock, tiles and the material file
               findAssets(root).at(id) == root / "art/props/boulder.obj")
        {
            // Missing files that share only the drive with the level do not start a search of the drive, for each of them.
            Level lost;
            for (int i = 0; i < 5; i++) {
                auto file = root / std::format("gone{}.obj", i);
                fs::copy_file(root / "art/props/boulder.obj", file);
                lost.objects.emplace_back().model = file.string();
            }
            lost.save(root / "levels/lost.level");
            std::ifstream in(root / "levels/lost.level");
            std::string text(std::istreambuf_iterator<char>(in), {});
            for (size_t at; (at = text.find("\"../gone")) != text.npos;)
                text.replace(at, 8, "\"" + fs::path(root.root_path() / "not-a-folder/gone").generic_string());
            std::ofstream(root / "levels/lost.level") << text;
            for (int i = 0; i < 5; i++)
                for (auto end : {"", ".meta"})
                    fs::remove(root / std::format("gone{}.obj{}", i, end));
            auto start = std::chrono::steady_clock::now();
            CHECK(!fs::exists(Level::load(root / "levels/lost.level").objects[4].model))
            CHECK(std::chrono::steady_clock::now() - start < std::chrono::seconds(1))
        }
        std::ofstream(root / "art/props/boulder.obj.meta") << "ASSET1 nothex";
        bool rejected = false;
        try {
            assetId(root / "art/props/boulder.obj");
        } catch (const std::exception&) {
            rejected = true;
        }
        CHECK(rejected)
        fs::remove_all(root);
        std::cout << "Asset IDs passed\n";
    }
    {
        // Previews: one-asset scenes and a camera that frames them.
        auto rock = previewLevel(assets / "crystal.obj");
        auto cam = previewCamera(rock);
        float dx = cam.eye.x - cam.target.x, dy = cam.eye.y - cam.target.y, dz = cam.eye.z - cam.target.z;
        float dist = std::sqrt(dx * dx + dy * dy + dz * dz);
        CHECK(rock.objects.size() == 1 && dist > .1f && dist < 50 && cam.nearPlane < dist && cam.farPlane > dist)
        auto ball = previewLevel(assets / "steel.material");
        CHECK(ball.objects[0].model == "@sphere" && ball.objects[0].material.metallic == 1)
        auto sphereCam = previewCamera(ball); // Unit sphere: radius about 0.87 (half the box diagonal).
        CHECK(std::abs(sphereCam.target.x) < 1e-4f && std::abs(sphereCam.target.y) < 1e-4f)
        CHECK(previewLevel(assets / "steel-crate.prefab").objects.size() == 2 && !previewLevel(assets / "beacon.glb").objects.empty())
        bool refused = false;
        try {
            previewLevel(assets / "grid.ppm");
        } catch (const std::exception&) {
            refused = true;
        }
        CHECK(refused)
        std::cout << "Previews passed\n";
    }
    {
        // Dependencies: direct references only, and the reverse lookup.
        namespace fs = std::filesystem;
        auto root = fs::absolute("deps-test");
        fs::remove_all(root);
        fs::create_directories(root / "levels");
        fs::copy_file(assets / "grid.ppm", root / "tiles.ppm");
        fs::copy_file(assets / "crystal.obj", root / "rock.obj");
        Material tiled;
        tiled.texture = (root / "tiles.ppm").string();
        saveMaterial(tiled, root / "tiled.material");
        Level kit;
        Object rock;
        rock.model = (root / "rock.obj").string();
        rock.materialFile = (root / "tiled.material").string();
        kit.objects = {rock};
        savePrefab(kit, 0, root / "rock.prefab");
        Level scene;
        Object instance, part, own;
        instance.model = "";
        instance.prefab = (root / "rock.prefab").string();
        part = rock; // A stored part of the instance: belongs to the prefab.
        part.parent = 0;
        own.material.texture = (root / "tiles.ppm").string();
        scene.objects = {instance, part, own};
        scene.save(root / "levels/scene.level");
        auto deps = assetDependencies(root / "levels/scene.level");
        auto has = [&](auto& list, fs::path p) { return std::find(list.begin(), list.end(), p) != list.end(); };
        CHECK(deps.size() == 2 && has(deps, root / "rock.prefab") && has(deps, root / "tiles.ppm"))
        auto prefabDeps = assetDependencies(root / "rock.prefab");
        CHECK(prefabDeps.size() == 2 && has(prefabDeps, root / "rock.obj") && has(prefabDeps, root / "tiled.material"))
        CHECK(assetDependencies(root / "tiled.material") == std::vector<fs::path>{root / "tiles.ppm"})
        auto users = findDependents(root, root / "tiles.ppm");
        CHECK(users.size() == 2 && has(users, root / "tiled.material") && has(users, root / "levels/scene.level"))
        CHECK(findDependents(root, root / "rock.obj") == std::vector<fs::path>{root / "rock.prefab"})
        CHECK(assetDependencies(root / "rock.obj").empty())
        fs::copy_file(root / "tiled.material", root / "LOUD.MATERIAL");
        CHECK(assetDependencies(root / "LOUD.MATERIAL").size() == 1 && findDependents(root, root / "tiles.ppm").size() == 3)
        // A .gltf uses the files that hold its geometry.
        std::ofstream(root / "my rock.bin") << "data";
        std::ofstream(root / "model.gltf") << R"({"asset":{"version":"2.0"},"buffers":[{"uri":"my%20rock.bin","byteLength":4}]})";
        CHECK(findDependents(root, root / "my rock.bin") == std::vector<fs::path>{root / "model.gltf"})
        fs::remove_all(root);
        std::cout << "Dependencies passed\n";
        // A packed level stands alone: its files move with it, and nothing points at where they came from.
        {
            namespace fs = std::filesystem;
            auto base = fs::temp_directory_path() / "engine-pack-test";
            fs::remove_all(base);
            fs::create_directories(base / "from/one"), fs::create_directories(base / "from/two");
            std::ofstream(base / "from/one/a.ppm") << "one";
            std::ofstream(base / "from/two/a.ppm") << "two"; // The same name as another file.
            const float triangle[9]{0, 0, 0, 1, 0, 0, 0, 1, 0};
            std::ofstream(base / "from/geometry.bin", std::ios::binary).write(reinterpret_cast<const char*>(triangle), sizeof(triangle));
            std::ofstream(base / "from/part.gltf")
                << R"({"asset":{"version":"2.0"},"buffers":[{"uri":"geometry.bin","byteLength":36}],"bufferViews":[{"buffer":0,"byteLength":36}],)"
                << R"("accessors":[{"bufferView":0,"componentType":5126,"count":3,"type":"VEC3","min":[0,0,0],"max":[1,1,0]}],)"
                << R"("meshes":[{"primitives":[{"attributes":{"POSITION":0}}]}],"nodes":[{"mesh":0}],"scenes":[{"nodes":[0]}],"scene":0})";
            Material shared;
            shared.texture = (base / "from/two/a.ppm").string(), shared.roughness = .25f;
            saveMaterial(shared, base / "from/shared.material");
            Level level;
            level.objects.resize(3);
            level.objects[0].material.texture = (base / "from/one/a.ppm").string();
            level.objects[1].material = shared, level.objects[1].materialFile = (base / "from/shared.material").string();
            level.objects[2].model = (base / "from/part.gltf").string() + "#mesh0.0";
            CHECK(packLevel(level, base / "to") == 3)
            fs::remove_all(base / "from");
            fs::rename(base / "to", base / "moved");
            auto back = Level::load(base / "moved/game.level");
            auto text = [](const std::string& file) {
                std::string s;
                std::ifstream(file) >> s;
                return s;
            };
            CHECK(text(back.objects[0].material.texture) == "one" && text(back.objects[1].material.texture) == "two")
            CHECK(back.objects[1].materialFile.empty() && back.objects[1].material.roughness == .25f)
            CHECK(readModel(back.objects[2].model).size() == 3)
            std::ifstream saved(base / "moved/game.level");
            std::string all{std::istreambuf_iterator<char>(saved), {}};
            saved.close();
            CHECK(all.find("from") == all.npos && all.find(":/") == all.npos && all.find(":\\") == all.npos)
            bool failed = false;
            try {
                packLevel(level, base / "again"); // Its files are gone.
            } catch (const std::exception&) {
                failed = true;
            }
            CHECK(failed)
            releaseImports();
            fs::remove_all(base);
            std::cout << "Packed level passed\n";
        }
    }
    {
        // Projects: templates, the project file and the recent list.
        namespace fs = std::filesystem;
        auto root = fs::absolute("project-test");
        fs::remove_all(root);
        auto game = createProject(root / "My Game", "My Game", true, assets);
        CHECK(fs::exists(root / "My Game/My Game.aqua-proj") && fs::exists(root / "My Game/Assets/Models/crystal.obj.meta") &&
              fs::exists(root / "My Game/Assets/Textures/grid.ppm") && fs::exists(root / "My Game/Assets/Materials/steel.material"))
        CHECK(assetId(root / "My Game/Assets/Models/crystal.obj") == assetId(assets / "crystal.obj")) // IDs travel.
        { // The copied prefab now points at the copied material in its own folder.
            auto crate = loadPrefab(root / "My Game/Assets/Prefabs/steel-crate.prefab");
            CHECK(fs::path(crate[0].materialFile).lexically_normal() ==
                  (game.folder / "Assets/Materials/steel.material").lexically_normal())
            CHECK(assetFolder("a/b.GLB") == "Models" && assetFolder("x.png") == "Textures" && assetFolder("n.txt").empty())
        }
        auto loaded = Project::load(root / "My Game");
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
            CHECK(imageSizes(Level::load(root / "sizes/game.level").objects[0].material.texture).size() == 6)
            writePack(root / "sizes", root / "sizes.pack");
            openPack(root / "sizes.pack", root / "packed");
            CHECK(imageSizes(Level::load(root / "packed/game.level").objects[0].material.texture).size() == 6)
        }
        auto empty = createProject(root / "Blank", "Blank", false, assets);
        CHECK(Level::load(empty.folder / empty.level).objects.empty() && fs::is_empty(empty.folder / "Assets/Models") &&
              fs::is_directory(empty.folder / "Assets/Prefabs"))
        auto refused = [&](auto action) {
            try {
                action();
            } catch (const std::exception&) {
                return true;
            }
            return false;
        };
        CHECK(refused([&] { createProject(root / "My Game", "Again", false, assets); })) // Folder not empty.
        CHECK(refused([&] { createProject(root / "Bad", "a/b", false, assets); }))
        CHECK(refused([&] { Project::load(root); }))
        CHECK(Project::load(game.file).folder == game.folder && Project::load(root / "My Game").file == game.file)
        { // A save that fails keeps the old file. A folder in the way stands for a full disk.
            auto project = Project::load(root / "My Game");
            fs::create_directory(project.file.string() + ".tmp");
            project.level = "Levels/Other.level";
            bool failed = false;
            try {
                project.save();
            } catch (const std::exception&) {
                failed = true;
            }
            CHECK(failed && Project::load(root / "My Game").level != "Levels/Other.level")
            fs::remove(project.file.string() + ".tmp");
            project.level = Project::load(root / "My Game").level;
            project.save();
            CHECK(!fs::exists(project.file.string() + ".tmp") && Project::load(root / "My Game").level == project.level)
        }
        { // A project from before .aqua-proj opens, and saving renames its file.
            fs::rename(empty.file, root / "Blank/project.engine");
            auto old = Project::load(root / "Blank");
            CHECK(old.name == "Blank" && old.file.filename() == "project.engine")
            old.save();
            CHECK(!fs::exists(root / "Blank/project.engine") && projectFile(root / "Blank") == empty.file && Project::load(empty.file).name == "Blank")
        }
        std::ofstream(empty.file) << "PROJECT1 \"Blank\" \"../outside.level\"";
        CHECK(refused([&] { Project::load(root / "Blank"); }))
        { // Launch files.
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
                CHECK(refused([&] { launch(bad); }))
        }
        auto list = touchRecent({}, game);
        list = touchRecent(list, empty);
        list = touchRecent(list, game); // Moves to the front, no duplicate.
        writeRecent(root / "hub/Projects.txt", list);
        auto back = readRecent(root / "hub/Projects.txt");
        CHECK(back.size() == 2 && back[0].name == "My Game" && back[0].folder == game.folder && back[1].name == "Blank" &&
              back[0].opened > 1700000000)
        CHECK(readRecent(root / "missing.txt").empty())
        fs::remove_all(root);
        std::cout << "Projects passed\n";
    }
    {
        // Character: falls to the floor, climbs a step, stops at a wall, loses a floor that is switched off.
        Level l;
        auto box = [&](Vec3 p, Vec3 s) {
            Object o;
            o.body = Body::Fixed;
            o.transform.position = p;
            o.transform.scale = s;
            l.objects.push_back(o);
        };
        box({0, -.5f, 0}, {20, 1, 20});
        box({0, .15f, 4}, {4, .3f, 4});
        box({0, 2, 8}, {10, 4, 1});
        Physics physics(l);
        Character c(physics, {0, 1, 0});
        auto walk = [&](Vec3 v, int ticks) {
            for (int i = 0; i < ticks; i++) {
                c.move({v.x, c.grounded() ? v.y : -4, v.z}, 1.f / 60);
                physics.step(1.f / 60);
            }
        };
        walk({}, 60);
        CHECK(c.grounded() && c.floor() == 0u && std::abs(c.feet().y) < .05f)
        walk({0, 0, 3}, 60);
        CHECK(c.floor() == 1u && std::abs(c.feet().y - .3f) < .05f)
        walk({0, 0, 3}, 180);
        CHECK(c.feet().z > 7 && c.feet().z < 7.25f && c.feet().y < .1f)
        physics.enable(2, false);
        walk({0, 0, 3}, 60);
        CHECK(c.feet().z > 9)
        physics.enable(0, false);
        walk({}, 60);
        CHECK(!c.grounded() && c.feet().y < -2)
        physics.place(1, {50, 0, 0});
        CHECK(physics.raycast({50, 5, 0}, {0, -1, 0}, 10)->object == 1u)
        {
            // A jump under a low roof falls at once. Without a roof it goes higher.
            float tops[2]{};
            for (int open : {0, 1}) {
                Level room;
                for (int i = 0; i < 2; i++) {
                    auto& o = room.objects.emplace_back();
                    o.body = Body::Fixed;
                    o.transform.scale = {20, 1, 20};
                    o.transform.position.y = i ? (open ? 50.f : 2.5f) : -.5f;
                }
                Physics world(room);
                Character who(world, {0, .02f, 0});
                Vec3 v{};
                int air = 0;
                for (int i = 0; i < 90; i++) {
                    v = engine::walk(who, v, {}, i == 20, 1 / 60.f);
                    world.step(1 / 60.f);
                    tops[open] = std::max(tops[open], who.feet().y);
                    air += i > 20 && who.feet().y > .05f;
                }
                CHECK(open ? air > 30 : air < 15)
            }
            CHECK(tops[0] > .15f && tops[0] < .3f && tops[1] > .9f)
        }
        std::cout << "Character controller passed\n";
    }
    {
        Skeleton s{{{"hip", -1, {0, 1, 0}}, {"l_knee", 0, {0, -.5f, 0}}, {"l_foot", 1, {0, -.5f, 0}}}};
        auto clips = Clip::parse("clip swing 2 loop\nkey 0\nhip 0 0 0\nkey 1\nhip 90 0 0\nclip once 1\nkey 0\nroot 0 0 0\nkey 1\nroot 0 2 0\n");
        CHECK(clips.size() == 2)
        auto w = solve(s, clips["swing"].sample(s, 1));
        CHECK(length(w.points[2] - Vec3{0, 1, -1}) < 1e-3f) // A quarter turn swings the leg back.
        CHECK(length(solve(s, clips["swing"].sample(s, 3)).points[2] - w.points[2]) < 1e-3f)
        CHECK(std::abs(clips["once"].sample(s, 9).root.y - 2) < 1e-4f && std::abs(clips["once"].sample(s, .5f).root.y - 1) < 1e-3f)
        Pose p = Pose::rest(s);
        reach(s, p, {3, 0, 0}, Quat::euler({0, 40, 0}), 2, {3.2f, .4f, .3f}, {0, 0, 1});
        w = solve(s, p, {3, 0, 0}, Quat::euler({0, 40, 0}));
        CHECK(length(w.points[2] - Vec3{3.2f, .4f, .3f}) < 2e-3f && w.points[1].z > .1f)
        Skin skin{{LitVertex{{0, 0, 0}, {0, 0, 1}}}, {{2, 0, 0, 0}}, {{1, 0, 0, 0}}};
        std::vector<LitVertex> out;
        deform(skin, solve(s, Pose::rest(s)), w, out);
        CHECK(length(out[0].pos - w.points[2]) < 1e-4f)
        auto mirrored = Clip::parse("clip walk 1 loop mirror\nkey 0\nl_knee 40 5 0\n")["walk"];
        CHECK(mirrored.tracks.at("r_knee")[0].time == .5f && mirrored.tracks.at("r_knee")[0].value.y == -5)
        CHECK(rejects([&] { Clip::parse("clip a 1\nkey 2\n"); }) && rejects([&] { Clip::parse("clip a 1\n"); }))
        std::cout << "Animation passed\n";
    }
    { // Shapes (morph targets), in a file without bones. The file has them in full, sparse and empty.
        auto file = (assets / "face.glb").string();
        Level level;
        level.objects = importGltf(file);
        CHECK(level.objects.size() == 5 && level.objects[0].components.size() == 1 && level.objects[4].model.ends_with("face.glb#pose0.2"))
        auto rig = Rig::load(file);
        CHECK(rig->shapes.at(0) == std::vector<std::string>({"smile", "open", "blink"}) && rig->has("blink") && !rig->has("frown") && rig->find("talk")->length == 3)
        std::vector<Rig::Node> now;
        rig->solve({{{"talk", 1, 0, true, 2.45f, 1}}}, &now);
        CHECK(std::abs(now[0].shapes[2] - .5f) < 1e-4f && now[0].shapes[0] == 0)
        auto height = [&](int part, std::vector<float> shapes, bool facing = false) -> float { // Between the lowest and the highest corner.
            auto skin = RigSkin::load(level.objects[part].model);
            std::vector<LitVertex> out;
            deform(skin, rig->solve(), out, shapes);
            float low = 9, high = -9;
            for (size_t i = 0; i < out.size(); i++) {
                low = std::min(low, out[i].pos.y), high = std::max(high, out[i].pos.y);
                CHECK(std::abs(length(out[i].normal) - 1) < 1e-4f && (!facing || std::abs(out[i].normal.y) > .5f || out[i].pos.z > -.2f || std::abs(out[i].pos.y - .365f) < .003f))
            }
            return high - low;
        };
        CHECK(std::abs(height(3, {0, 0, 0}) - .068f) < 1e-4f && std::abs(height(3, {0, 0, 1}, true) - .00816f) < 1e-4f && std::abs(height(3, {1, 1, 0}) - .068f) < 1e-4f)
        CHECK(std::abs(height(4, {0, 0, 0}) - .024f) < 1e-4f && std::abs(height(4, {0, 1, 0}) - .078f) < 1e-4f && height(4, {1, 0, 0}) > .05f)
        CHECK(std::abs(height(2, {0, 0, 0}) - .6f) < 1e-4f && std::abs(height(2, {0, 1, 0}) - .63f) < 1e-4f && std::abs(height(2, {0, .5f, 0}) - .615f) < 1e-4f)
        // The component goes over the clip and comes back.
        level.objects[0].components = {{"Animate", {}}, {"Shape", {{"channel", 3}, {"fade", .5f}}, "", "smile"}, {"Shape", {{"value", .3f}}, "", "blink"}, {"Shape", {}, "", "frown"}};
        Physics physics(level);
        Components parts(level, physics);
        CHECK(parts.running() == 3) // There is no frown.
        parts.step(1 / 60.f);
        auto& shapes = parts.motions().at(0).shapes;
        CHECK(!shapes.contains("smile") && shapes.at("blink").value == .3f && shapes.at("blink").weight == 1 && parts.motions().at(0).moves())
        parts.send(3, true);
        for (int i = 0; i < 15; i++)
            parts.step(1 / 60.f);
        CHECK(std::abs(shapes.at("smile").weight - .5f) < .01f)
        for (int i = 0; i < 20; i++)
            parts.step(1 / 60.f);
        CHECK(shapes.at("smile").weight == 1)
        parts.send(3, false);
        for (int i = 0; i < 40; i++)
            parts.step(1 / 60.f);
        CHECK(!shapes.contains("smile") && rejects([&] { parts.shape(0, "frown", 1); }))
        std::cout << "Shapes passed\n";
    }
    { // A character from a glTF file.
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
            Vec3 low{9, 9, 9}, high{-9, -9, -9}, sum{};
            for (auto& p : v) {
                Vec3 q{p.pos.x, p.pos.y, -p.pos.z};
                low = {std::min(low.x, q.x), std::min(low.y, q.y), std::min(low.z, q.z)}, high = {std::max(high.x, q.x), std::max(high.y, q.y), std::max(high.z, q.z)};
                sum += q;
                CHECK(std::abs(length(p.normal) - 1) < 1e-4f)
            }
            CHECK(length(low - b.low) < 1e-4f && length(high - b.high) < 1e-4f && length(sum * (1.f / float(v.size())) - b.mean) < 1e-4f)
        }
        // The same bones as a Skeleton, moved by the other skinning code.
        {
            auto rest = rig->solve();
            Motion quarter{{{"walk", 1, 0, true, .25f, 1}}};
            auto now = rig->solve(quarter);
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
                    CHECK(length(a[i].pos - Vec3{b[i].pos.x, b[i].pos.y, -b[i].pos.z}) < 1e-4f && (moving || length(a[i].pos - skins[0].vertices[i].pos) < 1e-4f))
            }
        }
        { // Fewer triangles still follow the bones: the error of a bent mesh stays below three times that of a mesh at rest.
            for (auto& s : skins) {
                auto less = withDetail(s.vertices, boneCenters(s));
                CHECK(less.levels.size() > 2 && less.from.size() == less.vertices.size() - s.vertices.size())
                std::vector<LitVertex> v;
                for (size_t l = 1; l < less.levels.size(); l++) {
                    float worst = 0;
                    for (auto clip : {"walk", "wave"})
                        for (float t = 0; t < 1; t += .25f) {
                            deform(s, rig->solve({{{clip, 1, 0, true, t, 1}}}), v);
                            auto measure = [&](const std::vector<LitVertex>& all) { // From each point of the full mesh to the nearest triangle.
                                float most = 0;
                                for (auto& p : all) {
                                    float best = INFINITY;
                                    for (uint32_t k = 0; k < less.levels[l].count; k += 3) {
                                        auto at = [&](int n) { return all[less.from[less.levels[l].first - all.size() + k + n]].pos; };
                                        Vec3 a = at(0), b = at(1), c = at(2), ab = b - a, ac = c - a, ap = p.pos - a; // Ericson: closest point.
                                        float d1 = dot(ab, ap), d2 = dot(ac, ap);
                                        Vec3 q;
                                        Vec3 bp = p.pos - b, cp = p.pos - c;
                                        float d3 = dot(ab, bp), d4 = dot(ac, bp), d5 = dot(ab, cp), d6 = dot(ac, cp);
                                        float vc = d1 * d4 - d3 * d2, vb = d5 * d2 - d1 * d6, va = d3 * d6 - d5 * d4;
                                        if (d1 <= 0 && d2 <= 0) q = a;
                                        else if (d3 >= 0 && d4 <= d3) q = b;
                                        else if (vc <= 0 && d1 >= 0 && d3 <= 0) q = a + ab * (d1 / (d1 - d3));
                                        else if (d6 >= 0 && d5 <= d6) q = c;
                                        else if (vb <= 0 && d2 >= 0 && d6 <= 0) q = a + ac * (d2 / (d2 - d6));
                                        else if (va <= 0 && d4 - d3 >= 0 && d5 - d6 >= 0) q = b + (c - b) * ((d4 - d3) / ((d4 - d3) + (d5 - d6)));
                                        else { float n = 1 / (va + vb + vc); q = a + ab * (vb * n) + ac * (vc * n); }
                                        best = std::min(best, length(p.pos - q));
                                    }
                                    most = std::max(most, best);
                                }
                                return most;
                            };
                            worst = std::max(worst, measure(v));
                        }
                    CHECK(worst < 3 * less.levels[l].error)
                }
            }
        }
        Rig small;
        small.rest.resize(1), small.parents = {-1}, small.order = {0};
        small.clips = {{"curve", 2, {{0, Rig::Part::Move, false, true, {0, 2}, {{}, {0}, {1}, {-1}, {4}, {}}}}}, {"step", 2, {{0, Rig::Part::Move, true, false, {0, 1, 2}, {{0}, {5}, {9}}}}}};
        auto x = [&](const char* clip, float time, bool loop) { return small.solve({{{clip, 1, 0, loop, time, 1}}})[0].m[12]; };
        CHECK(std::abs(x("curve", 1, true) - 2.5f) < 1e-4f && x("curve", 9, false) == 4 && x("step", .9f, true) == 0 && x("step", 1.5f, true) == 5 && x("step", 3.5f, true) == 5)
        // Components blend without a jump, also when a clip starts in the middle of a blend.
        Object button;
        button.name = "Button", button.body = Body::Fixed;
        level.objects.push_back(button);
        level.objects[0].components[0].values = {{"other", 1.f}, {"channel", 3.f}, {"fade", .5f}};
        level.save("walker.level");
        auto loaded = Level::load("walker.level");
        std::filesystem::remove("walker.level");
        std::set<std::string> files;
        mapFiles(loaded, [&](const std::filesystem::path& f) { files.insert(f.filename().string()); return f.string(); });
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
                CHECK(length(now[k].pos - before[k].pos) < .04f)
            before = now;
            auto& layers = parts.motions().at(0).layers;
            for (auto [at, count] : {std::pair{59, 1u}, {75, 2u}, {100, 3u}, {135, 2u}, {155, 1u}}) // The covered ones go away.
                CHECK(i != at || layers.size() == count)
        }
        CHECK(parts.motions().at(0).layers[0].clip == "idle")
        CHECK(rejects([&] { parts.animate(0, "run"); }) && rejects([&] { parts.animate(4, "idle"); }))
        CHECK(rejects([&] { RigSkin::load(file + "#pose0.0"); }) && rejects([&] { RigSkin::load(file + "#pose99.0"); }))
        // Walk: the clip and its speed follow the object, which turns to where it goes.
        auto actor = [&](std::map<std::string, float> walk, std::map<std::string, float> move) {
            Level l = loaded;
            l.objects[0].transform = {};
            l.objects[0].components = {{"Move", std::move(move)}, {"Walk", std::move(walk)}};
            return l;
        };
        {
            auto l = actor({}, {{"x", 6}, {"y", 0}, {"seconds", 4}, {"wait", 2}});
            Physics sim(l);
            Components act(l, sim);
            std::string story;
            for (int i = 0; i < 120 * 11; i++) {
                act.step(1 / 120.f);
                auto& top = act.motions().at(0).layers.back();
                if (story.empty() || !story.ends_with(top.clip + " "))
                    story += top.clip + " ";
                if (i == 240) // Halfway it is fastest.
                    CHECK(top.clip == "walk" && top.speed > 1.2f && std::abs(act.object(0).transform.rotation.y + pi / 2) < .05f)
                if (i == 120 * 8)
                    CHECK(std::abs(act.object(0).transform.rotation.y - pi / 2) < .05f)
            }
            CHECK(story == "idle walk idle walk idle " && std::abs(act.object(0).transform.position.y) < 1e-4f)
        }
        {
            auto l = actor({{"stand", 1}, {"walk", 1}, {"run", 0}, {"pace", 1}, {"sprint", 3}, {"face", 0}}, {{"x", 0}, {"y", 0}, {"z", 12}, {"seconds", 4}});
            Physics sim(l);
            Components act(l, sim);
            bool ran = false;
            for (int i = 0; i < 480; i++) {
                act.step(1 / 120.f);
                ran |= act.motions().at(0).layers.back().clip == "idle";
            }
            CHECK(ran && act.motions().at(0).layers.back().clip == "walk" && act.object(0).transform.rotation.y == 0)
        }
        for (auto wrong : {std::map<std::string, float>{{"walk", 9}}, {{"run", 1}, {"pace", 5}, {"sprint", 4}}}) {
            auto l = actor(wrong, {});
            Physics sim(l);
            CHECK(Components(l, sim).running() == 1)
        }
        { // A body that rolls takes its character along.
            Level l = loaded;
            l.objects[0].model = "@sphere", l.objects[0].body = Body::Dynamic, l.objects[0].transform = {{0, .5f, 0}};
            l.objects[0].components = {{"Walk", {}}};
            Object floor;
            floor.model = "@box", floor.body = Body::Fixed, floor.transform = {{0, -.5f, 0}, {}, {60, 1, 60}};
            l.objects.push_back(floor);
            Physics sim(l);
            Components act(l, sim);
            for (int i = 0; i < 60; i++)
                act.step(1 / 120.f);
            CHECK(act.motions().at(0).layers.back().clip == "idle")
            sim.impulse(0, {2 * l.objects[0].mass, 0, 0});
            for (int i = 0; i < 60; i++)
                act.step(1 / 120.f);
            CHECK(act.motions().at(0).layers.back().clip == "walk")
        }
        { // The player's character: a clip in the air, once, and back on the ground.
            Level l = loaded;
            l.objects[0].body = Body::None, l.objects[0].transform = {};
            l.objects[0].components = {{"Avatar", {}}, {"Walk", {{"walk", 0}, {"jump", 1}}}};
            Object floor;
            floor.model = "@box", floor.body = Body::Fixed, floor.transform = {{0, -.5f, 0}, {}, {60, 1, 60}};
            l.objects.push_back(floor);
            Physics sim(l);
            Components act(l, sim);
            Character walker(sim, {5, 0, 5});
            Vec3 speed{};
            auto go = [&](int steps, bool jump) {
                for (int i = 0; i < steps; i++)
                    speed = walk(walker, speed, {}, jump && !i, 1 / 120.f), act.step(1 / 120.f, &walker);
                return act.motions().at(0).layers.back();
            };
            CHECK(go(60, false).clip == "idle")
            auto high = go(40, true);
            CHECK(high.clip == "walk" && !high.loop && act.object(0).transform.position.y > .3f && go(240, false).clip == "idle")
        }
        { // Keys: only near, while down or until the next press, and not one that was down before.
            Level l;
            Object floor, lever;
            floor.model = "@box", floor.body = Body::Fixed, floor.transform = {{0, -.5f, 0}, {}, {60, 1, 60}};
            lever.transform = {{0, 1, 0}}, lever.components = {{"Press", {{"channel", 4}}}, {"Press", {{"channel", 5}, {"stay", 1}}}, {"Press", {{"channel", 6}, {"key", 1}, {"near", 0}}}};
            l.objects = {floor, lever};
            Physics sim(l);
            Components act(l, sim);
            Character close(sim, {1, 0, 0}), away(sim, {9, 0, 0});
            auto now = [&](const Character* who, bool use, bool attack) {
                act.press(Act::Use, use), act.press(Act::Attack, attack);
                act.step(1 / 120.f, who), act.step(1 / 120.f, who);
                return std::array{act.on(4), act.on(5), act.on(6)};
            };
            using On = std::array<bool, 3>;
            CHECK(now(&close, true, true) == On({false, false, false}) && now(&close, false, false) == On({false, false, false}))
            CHECK(now(&close, true, false) == On({true, true, false}) && now(&away, true, false) == On({true, true, false}))
            CHECK(now(&away, false, false) == On({false, true, false}) && now(&away, true, true) == On({false, true, true}))
            CHECK(now(nullptr, true, true) == On({false, true, false}) && now(&close, false, false) == On({false, true, false}))
            CHECK(now(&close, true, false) == On({true, false, false}))
            // The hint: with the key, only near, of the nearest one, and one for everywhere last.
            Object other = lever;
            other.transform.position = {2.5f, 1, 0}, other.components = {{"Press", {{"channel", 7}}}};
            lever.components.resize(1), lever.components[0].text = "Open", other.components[0].text = "Read";
            floor.components = {{"Press", {{"channel", 8}, {"key", 1}, {"near", 0}}}}, floor.components[0].text = "Wave";
            l.objects = {floor, lever, other};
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
        { // Vibration: from the moment the channel goes on, weaker with time and distance, and only for a player.
            Level l;
            Object floor, box;
            floor.model = "@box", floor.body = Body::Fixed, floor.transform = {{0, -.5f, 0}, {}, {60, 1, 60}};
            box.components = {{"Rumble", {{"strong", 1}, {"weak", .5f}, {"seconds", .5f}, {"channel", 3}}}, {"Rumble", {{"strong", 0}, {"weak", 1}, {"seconds", 0}, {"near", 4}, {"channel", 4}}}};
            l.objects = {floor, box};
            Physics sim(l);
            Components act(l, sim);
            Character close(sim, {2, 0, 0}), away(sim, {9, 0, 0});
            auto after = [&](int steps, const Character* who) {
                while (steps--)
                    act.step(1 / 120.f, who);
                return std::array{act.rumble().strong, act.rumble().weak};
            };
            using Both = std::array<float, 2>;
            CHECK(after(1, &close) == Both{})
            act.send(3, true);
            CHECK(after(1, &close) == Both({1, .5f}))
            auto half = after(30, &close);
            CHECK(std::abs(half[0] - .5f) < .01f && std::abs(half[1] - .25f) < .01f && after(40, &close) == Both{})
            act.send(4, true);
            auto kept = after(300, &close);
            CHECK(kept[0] == 0 && std::abs(kept[1] - .5f) < .02f && after(1, &away) == Both{} && after(1, nullptr) == Both{})
            act.send(4, false);
            CHECK(after(1, &close) == Both{})
            const auto memory = act.memory({0, 1});
            Physics later(l);
            Components back(later, {}, &memory); // The channel is still on, and nothing starts again.
            Character same(later, {2, 0, 0});
            back.send(3, true), back.step(1 / 120.f, &same);
            CHECK(back.on(3) && back.rumble().strong == 0)
        }
        { // Tracks in the snow: depth, height, new snow, and a map that goes along.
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
            CHECK(std::abs(t.depth({1.1f, 0, 1}) - .5f) < .03f)
            t.center({200, 0, 0}), t.center({0, 0, 0});
            CHECK(t.depth({1.1f, 0, 1}) == 0)
            // In a level: steps with room between them, one line of a box that slides, and nothing without snow.
            for (bool snowy : {true, false}) {
                Level l;
                Object floor, sky, box, lift;
                floor.model = box.model = lift.model = "@box", floor.body = Body::Fixed, floor.transform = {{0, -.5f, 0}, {}, {60, 1, 60}};
                box.body = Body::Dynamic, box.transform.position = {5, .5f, 0}, box.friction = 0;
                lift.body = Body::Fixed, lift.transform.position = {-5, 2, 0}, lift.components = {{"Move", {{"x", 0}, {"y", 0}, {"z", 3}, {"seconds", 1}}}};
                if (snowy)
                    sky.components = {{"Weather", {{"rain", 0}, {"snow", 1}}}};
                l.objects = {floor, sky, box, lift};
                Physics sim(l);
                Components act(l, sim);
                Character who(sim, {0, 0, 0});
                sim.impulse(2, {0, 0, 4 * box.mass});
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
        }
        { // A state graph: the speed, a channel from any state, the end of a clip, a kept number, and more ways in one step.
            using When = StateGraph::When;
            StateGraph g;
            g.add("idle", 0, 0), g.add("walk", 200, 0).pace = 1.5f, g.add("walk", 0, 100).loop = false, g.add("idle", 5, 5), g.add("walk", 9, 9);
            g.ways = {{1, 2, 0, false, {{When::Faster, .5f}, {When::Ground}}}, {2, 1, 0, false, {{When::Slower, .3f}}}, {0, 3, 0, false, {{When::On, 5}}}, {3, 1, 0, true}, {1, 4, 0, false, {{When::Least, 3, "coins"}}}, {4, 5, 0}, {5, 4, 0}};
            const auto text = g.text();
            CHECK(StateGraph::parse(text).text() == text && StateGraph::parse(text).ways[4].conditions[0].name == "coins")
            { // Swim has two states of its own. A way to it goes to the first, one from it leaves both, and its own ways come last.
                std::filesystem::create_directories("graph-test/water");
                StateGraph inner, outer;
                inner.add("float", 0, 0), inner.add("crawl", 0, 0);
                inner.ways = {{1, 2, .1f, false, {{When::Faster, 1, ""}}}, {0, 1, .3f, false, {{When::Slower, 1, ""}}}};
                inner.save("graph-test/water/Swim.states");
                outer.add("idle", 0, 0), outer.add("water/Swim.states", 0, 0), outer.add("fall", 0, 0);
                outer.ways = {{1, 2, .2f, false, {{When::On, 1, ""}}}, {2, 1, .4f, false, {{When::Off, 1, ""}}}, {0, 3, .5f, false, {{When::Air, 1, ""}}}};
                outer.save("graph-test/Hero.states");
                const auto all = StateGraph::load("graph-test/Hero.states").flat("graph-test/Hero.states");
                CHECK(all.states.size() == 4 && all.states[1].clip == "float" && all.states[2].clip == "crawl" && all.states[2].top == 2 && all.states[3].top == 3)
                const int floats = all.states[1].id, crawls = all.states[2].id;
                auto goes = [&](int from, std::set<When> true_) {
                    auto* w = all.next(from, 9, [&](auto& c) { return true_.contains(c.when); });
                    return w ? w->to : 0;
                };
                CHECK(goes(1, {When::On}) == floats && goes(floats, {When::Faster}) == crawls && goes(crawls, {When::Slower}) == floats && goes(floats, {When::Slower}) == 0)
                CHECK(goes(crawls, {When::Off, When::Slower}) == 1 && goes(crawls, {When::Off, When::Air}) == 3 && goes(3, {When::Air, When::Faster}) == 0)
                CHECK(assetDependencies("graph-test/Hero.states").size() == 1)
                Level game;
                game.objects.resize(1), game.objects[0].components = {{"StateGraph", {}, std::filesystem::absolute("graph-test/Hero.states").string()}};
                packLevels({{"Game.level", game}}, "graph-test/out");
                const auto shipped = Level::load("graph-test/out/Game.level").objects[0].components[0].file;
                CHECK(StateGraph::load(shipped).text() == all.text() && shipped.find("out") != shipped.npos)
                inner.states[0].clip = "Swim.states";
                inner.save("graph-test/water/Swim.states");
                CHECK(rejects([&] { outer.flat("graph-test/Hero.states"); }))
                std::filesystem::remove_all("graph-test");
            }
            for (auto wrong : {"", "states 2", "states 1", "states 1 state 1 0 0 \"A\" \"a\" 1 1", "states 1 state 1 0 0 \"A\" \"a\" 0 1 0", "states 1 state 1 0 0 \"A\" \"a\" 1 1 0 way 1 2 0 0", "states 1 state 1 0 0 \"A\" \"a\" 1 1 0 way 1 1 0 0",
                               "states 1 state 1 0 0 \"A\" \"a\" 1 1 0 when on 1 \"\"", "states 1 state 1 0 0 \"A\" \"a\" 1 1 0 way 0 1 0 0 when on 65 \"\"", "states 1 state 1 0 0 \"A\" \"a\" 1 1 0 way 0 1 0 0 when moon 1 \"\""})
                CHECK(rejects([&] { StateGraph::parse(wrong); }))
            const auto path = std::filesystem::absolute("graph-test.states").string();
            g.save(path);
            Level l = loaded;
            l.objects[0].body = Body::None, l.objects[0].transform = {};
            l.objects[0].components = {{"Avatar", {}}, {"StateGraph", {}, path}};
            Object floor;
            floor.model = "@box", floor.body = Body::Fixed, floor.transform = {{0, -.5f, 0}, {}, {60, 1, 60}};
            l.objects.push_back(floor);
            Physics sim(l);
            Components act(l, sim);
            CHECK(act.running() == 2)
            Character walker(sim, {5, 0, 5});
            Vec3 speed{};
            auto go = [&](int steps, Vec3 wish = {}) {
                for (int i = 0; i < steps; i++)
                    speed = walk(walker, speed, wish, false, 1 / 120.f), act.step(1 / 120.f, &walker);
                return act.motions().at(0).layers.back();
            };
            CHECK(go(60).clip == "idle")
            const auto on = go(120, {2, 0, 0});
            CHECK(on.clip == "walk" && on.loop && on.speed > 1.1f && on.speed < 1.5f && go(120).clip == "idle")
            act.send(5, true), go(2), act.send(5, false);
            const int whole = int(std::lround(Rig::load(file)->find("walk")->length * 120));
            CHECK(go(whole - 10).clip == "walk" && !go(1).loop && go(20).clip == "idle")
            std::vector<size_t> all{0, 1};
            act.send(5, true), go(2), act.send(5, false);
            const auto memory = act.memory(all);
            {
                Physics later(l);
                Components again(l, later, {}, &memory);
                Character other(later, {5, 0, 5});
                again.step(1 / 120.f, &other);
                CHECK(again.motions().at(0).layers.back().clip == "walk")
            }
            go(whole + 20);
            act.keep("coins", 3); // 4 and 5 go round for ever, but not in one step.
            CHECK(go(3).loop && act.running() == 2)
            // It does not run with a clip that is not there, or next to Walk.
            l.objects[0].components.push_back({"Walk", {}});
            Physics both(l);
            CHECK(Components(l, both).running() == 2)
            l.objects[0].components.pop_back();
            g.states[1].clip = "swim", g.save(path);
            Physics none(l);
            CHECK(Components(l, none).running() == 1)
            std::filesystem::remove(path);
        }
        { // One state with a clip for each speed: between two speeds both play, at the same part of their round, and the feet follow the ground.
            using When = StateGraph::When;
            StateGraph g;
            auto& go = g.add("walk", 0, 0); // The order in the file does not count.
            go.pace = 1.5f, go.mixes = {{0, "idle"}, {4, "wave"}};
            g.add("idle", 200, 0);
            g.ways = {{1, 2, .2f, false, {{When::On, 5}}}};
            const auto text = g.text();
            CHECK(StateGraph::parse(text).text() == text && StateGraph::parse(text).states[0].mixes[1].clip == "wave")
            for (auto wrong : {"states 1 mix 1 \"a\"", "states 1 state 1 0 0 \"A\" \"a\" 1 1 0 mix -1 \"a\"", "states 1 state 1 0 0 \"A\" \"a\" 1 1 0 mix 1"})
                CHECK(rejects([&] { StateGraph::parse(wrong); }))
            const auto path = std::filesystem::absolute("mix-test.states").string();
            g.save(path);
            Level l;
            l.objects = {loaded.objects[0], loaded.objects[1], loaded.objects[2]};
            l.objects[0].body = Body::None, l.objects[0].transform = {}, l.objects[0].components = {{"StateGraph", {}, path}};
            Physics sim(l);
            Components act(l, sim);
            CHECK(act.running() == 1)
            float x = 0;
            auto run = [&](float speed, int steps) {
                for (int i = 0; i < steps; i++)
                    act.move(0, {x += speed / 120, 0, 0}, {}), act.step(1 / 120.f);
                return act.motions().at(0).layers.back();
            };
            const float idle = rig->find("idle")->length, stride = rig->find("walk")->length, wave = rig->find("wave")->length;
            auto near = [](float a, float b) { return std::abs(a - b) < .02f * std::max(1.f, std::abs(b)); };
            auto one = run(0, 60);
            CHECK(one.clip == "idle" && one.also.size() == 2 && one.also[0].clip == "walk" && one.also[0].part == 0 && one.also[1].part == 0 && one.speed == 1)
            one = run(.75f, 240);
            CHECK(near(one.also[0].part, .5f) && one.also[1].part == 0 && near(one.speed, idle / ((idle + stride) / 2)))
            one = run(2.75f, 240);
            CHECK(one.also[0].part == 1 && near(one.also[1].part, .5f) && near(one.speed, idle * 2.75f / ((1.5f * stride + 4 * wave) / 2)))
            one = run(8, 240);
            CHECK(one.also[1].part == 1 && near(one.speed, idle * 2 / wave) && act.motions().at(0).layers.size() == 1)
            // The pose: at a point only its clip, between two of them the bones are half way.
            auto hand = [&](const Motion::Layer& layer) {
                Motion m;
                m.layers = {layer};
                std::vector<Rig::Node> nodes;
                rig->solve(m, &nodes);
                return nodes[size_t(std::find(rig->names.begin(), rig->names.end(), "r_arm") - rig->names.begin())].turn;
            };
            auto apart = [](Quat a, Quat b) { return 1 - std::abs(a.x * b.x + a.y * b.y + a.z * b.z + a.w * b.w); };
            const auto walks = hand({"walk", 1, 0, true, stride * 1.3f}), waves = hand({"wave", 1, 0, true, wave * .3f});
            CHECK(apart(walks, waves) > .001f)
            CHECK(apart(hand({"idle", 1, 0, true, idle * 2.3f, 1, {{"walk", 1}, {"wave", 0}}}), walks) < 1e-5f && apart(hand({"idle", 1, 0, true, idle * 2.3f, 1, {{"walk", 1}, {"wave", 1}}}), waves) < 1e-5f)
            CHECK(apart(hand({"idle", 1, 0, true, idle * 2.3f, 1, {{"walk", 1}, {"wave", .5f}}}), slerp(walks, waves, .5f)) < 1e-5f)
            // The idle of another state blends in, although the first clip is the same.
            act.send(5, true), run(8, 2);
            CHECK(act.motions().at(0).layers.size() == 2 && act.motions().at(0).layers.back().also.empty())
            // Without its clip it does not run.
            g.states[0].mixes[0].clip = "swim", g.save(path);
            Physics none(l);
            CHECK(Components(l, none).running() == 0)
            std::filesystem::remove(path);
        }
        { // Clips cover those of Walk, the lowest one wins, and Walk continues.
            Level l = loaded;
            l.objects[0].body = Body::None, l.objects[0].transform = {};
            l.objects[0].components = {{"Clip", {{"clip", 1}, {"channel", 5}, {"loop", 0}, {"fade", 0}}}, {"Clip", {{"clip", 1}, {"when", 2}, {"fade", 0}}}, {"Avatar", {}}, {"Walk", {{"walk", 0}}}};
            Object floor;
            floor.model = "@box", floor.body = Body::Fixed, floor.transform = {{0, -.5f, 0}, {}, {60, 1, 60}};
            l.objects.push_back(floor);
            // Counts the steps that show "walk", which only a Clip plays here.
            auto count = [&](const Level& from, int steps, int jump, int on, int off) {
                Physics sim(from);
                Components act(from, sim);
                CHECK(act.running() == from.objects[0].components.size())
                Character walker(sim, {5, 0, 5});
                Vec3 speed{};
                int shown = 0;
                for (int i = 0; i < steps; i++) {
                    if (i == on || i == off)
                        act.send(5, i == on);
                    speed = walk(walker, speed, {}, i == jump, 1 / 120.f), act.step(1 / 120.f, &walker);
                    shown += act.motions().at(0).layers.back().clip == "walk";
                }
                CHECK(act.motions().at(0).layers.back().clip == "idle")
                return shown;
            };
            const int whole = int(std::lround(Rig::load(file)->find("walk")->length * 120));
            CHECK(count(l, 60, -1, -1, -1) == 0)
            CHECK(std::abs(count(l, whole * 2 + 60, -1, 10, 20) - whole) <= 2)          // One time to its end, also when the channel went off
            CHECK(std::abs(count(l, whole * 2 + 60, -1, 10, whole * 3) - whole) <= 2) // and when it stays on.
            const int fall = count(l, 400, 30, -1, -1);
            l.objects[0].components[1].values["when"] = 1;
            const int rise = count(l, 400, 30, -1, -1);
            CHECK(fall > 10 && rise > 10 && std::abs(fall - rise) < 30)
            l.objects[0].components[1].values["when"] = 3;
            CHECK(std::abs(count(l, 400 + whole, 30, -1, -1) - whole) <= 2)
            l.objects[0].components = {{"Clip", {{"clip", 1}, {"channel", 5}, {"fade", 0}}}, {"Animate", {}}};
            CHECK(count(l, 60, -1, 10, 30) == 20)
            l.objects[0].components.insert(l.objects[0].components.begin() + 1, {"Clip", {{"clip", 0}, {"channel", 5}}});
            CHECK(count(l, 60, -1, 10, 30) == 0)
            for (auto wrong : {std::map<std::string, float>{{"clip", 9}, {"channel", 1}}, {}, {{"when", 3}}}) {
                l.objects[0].components = {{"Animate", {}}, {"Clip", wrong}};
                Physics sim(l);
                CHECK(Components(l, sim).running() == 1)
            }
        }
        { // A Clip for one bone moves that arm and nothing else. It blends in and out, and the walk goes on.
            Level l = loaded;
            l.objects[0].components = {{"Animate", {{"clip", 1}}}, {"Clip", {{"clip", 2}, {"channel", 5}, {"fade", .5f}}, "", "r_arm"}, {"Clip", {{"clip", 2}, {"channel", 5}}, "", "tail"}};
            Physics sim(l);
            Components act(l, sim);
            CHECK(act.running() == 2) // There is no tail.
            auto& names = rig->names;
            auto node = [&](const char* name) { return size_t(std::find(names.begin(), names.end(), name) - names.begin()); };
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
                CHECK(i == 0 || std::abs(up - last) < .05f)
                CHECK((i != 9 && i != 200) || up == 0)
                CHECK(i != 100 || up > .4f)
                last = up;
            }
        }
        std::cout << "glTF character passed\n";
    }
    {
        auto q = Sequence::parse("length 10\nfade 0 1\nfade 2 0\nshot 0 eye 0 0 0 look 0 0 1 fov 40\nmove 4 eye 8 0 0 look 0 0 1 fov 60\n"
                                 "shot 5 eye 0 9 0 look 0 0 1 fov 30\nmark 0 a at 0 0 0 face 0 play idle\nmark 4 a at 4 0 0 face 90 play walk\n"
                                 "mark 6 a at 4 0 0 face 90 play idle\nsay 1 2 Ann Hello there\nevent 0 begin\nevent 3 bang\n");
        CHECK(q.length() == 10 && q.sample(0).black == 1 && std::abs(q.sample(1).black - .5f) < 1e-4f && q.sample(3).black == 0)
        CHECK(std::abs(q.sample(2).camera->eye.x - 4) < 1e-3f && std::abs(q.sample(4.9f).camera->eye.x - 8) < 1e-3f)
        CHECK(q.sample(5).camera->eye.y == 9 && q.sample(5).shot == 1 && q.sample(2).shot == 0)
        auto a = q.sample(2).actors.at("a");
        CHECK(std::abs(a.position.x - 2) < 1e-4f && a.clip == "walk" && a.before == "idle" && std::abs(a.yaw - pi / 2) < 1e-3f)
        CHECK(q.sample(7).actors.at("a").clip == "idle")
        CHECK(q.sample(1.5f).line && q.sample(1.5f).line->text == "Hello there" && !q.sample(3.5f).line)
        CHECK(q.events(-1, 0).size() == 1 && q.events(0, 3).size() == 1 && q.events(3, 10).empty())
        CHECK(rejects([&] { Sequence::parse("length 5\nevent 9 late\n"); }) && rejects([&] { Sequence::parse("shot 0 eye 0 0 0\n"); }))
        // Editing: the text form loads back to the same timeline and keeps comments.
        auto file = Sequence::parse("# Opening\n" + q.text() + "# The end\n");
        auto again = Sequence::parse(file.text());
        CHECK(again.text() == file.text() && again.views.size() == file.views.size() && again.notes.size() == file.notes.size() && !file.notes.empty())
        for (float t = 0; t < file.length(); t += .37f) {
            auto x = file.sample(t), y = again.sample(t);
            CHECK(length(x.camera->eye - y.camera->eye) < 1e-3f && x.black == y.black && (x.line ? x.line->text : "") == (y.line ? y.line->text : "") &&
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
        std::filesystem::remove("test.sequence");
        std::cout << "Sequences passed\n";
    }
    {
        // Gameplay components.
        auto thing = [](const char* name, Vec3 at, Vec3 scale, Body body, std::vector<Component> parts = {}) {
            Object o;
            o.name = name;
            o.transform.position = at, o.transform.scale = scale;
            o.body = body;
            o.components = std::move(parts);
            return o;
        };
        auto near = [](Vec3 a, Vec3 b, float by = .03f) { return std::hypot(a.x - b.x, a.y - b.y, a.z - b.z) < by; };
        auto at = [](const Matrix& m) { return Vec3{m.m[12], m.m[13], m.m[14]}; };
        auto run = [](Components& parts, int steps, Character* who = nullptr) {
            for (int i = 0; i < steps; i++) {
                if (who)
                    who->move(Vec3{0, who->grounded() ? 0.f : -3.f, 0} + who->floorVelocity(), 1 / 60.f);
                parts.step(1 / 60.f, who);
            }
        };
        {
            // A ball on a plate lifts a box that sleeps on a platform. Without the ball the platform comes back.
            Level l;
            l.objects = {thing("Floor", {0, -.5f, 0}, {40, 1, 40}, Body::Fixed),
                         thing("Lift", {0, .5f, 0}, {2, .2f, 2}, Body::Fixed, {{"Move", {{"x", 1}, {"y", 3}, {"seconds", 2}, {"channel", 4}}}}),
                         thing("Box", {0, 1.1f, 0}, {1, 1, 1}, Body::Dynamic),
                         thing("Plate", {8, .5f, 0}, {1, 1, 1}, Body::Fixed, {{"Switch", {{"channel", 4}}}}),
                         thing("Ball", {8, 12, 0}, {.5f, .5f, .5f}, Body::Dynamic)};
            l.objects[3].trigger = true;
            l.objects[4].model = "@sphere";
            Physics sim(l);
            Components parts(l, sim);
            CHECK(parts.running() == 2)
            run(parts, 60);
            CHECK(!parts.on(4) && near(at(sim.matrices()[1]), {0, .5f, 0}))
            run(parts, 400); // The ball sleeps by then and still holds the plate down.
            CHECK(parts.on(4) && near(at(sim.matrices()[1]), {1, 3.5f, 0}) && near(sim.position(2), {1, 4.1f, 0}, .1f))
            sim.impulse(4, {5000, 0, 0});
            run(parts, 200);
            CHECK(!parts.on(4) && near(at(sim.matrices()[1]), {0, .5f, 0}) && near(sim.position(2), {0, 1.1f, 0}, .15f))
            // The same with a solid plate.
            l.objects[3].trigger = false;
            l.objects[3].transform.scale.y = .2f;
            l.objects[4].model = "@box";
            Physics solid(l);
            Components again(l, solid);
            run(again, 500);
            CHECK(again.on(4) && near(solid.position(2), {1, 4.1f, 0}, .1f))
        }
        {
            // The player works a switch, rides, and falls through a platform that vanishes and comes back.
            Level l;
            l.objects = {thing("Ride", {0, 0, 0}, {2, .2f, 2}, Body::Fixed, {{"Move", {{"x", 4}, {"y", 0}, {"seconds", 2}, {"wait", 30}}}}),
                         thing("Zone", {4, 1, 0}, {.5f, 1, .5f}, Body::Fixed, {{"Switch", {{"channel", 1}, {"stay", 1}}}}),
                         thing("Trap", {20, 0, 0}, {2, .2f, 2}, Body::Fixed, {{"Vanish", {{"delay", .5f}, {"back", 1}}}}),
                         thing("Flag", {0, 1, 0}, {1, 1, 1}, Body::None)};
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
        {
            // Spin turns a group with its child. Push throws a ball to a height of v^2 / 2g.
            Level l;
            l.objects = {thing("Hub", {0, 5, 0}, {1, 1, 1}, Body::None, {{"Spin", {{"y", 90}}}}), thing("Arm", {2, 0, 0}, {1, 1, 1}, Body::None),
                         thing("Pad", {0, 0, 0}, {2, .2f, 2}, Body::Fixed, {{"Push", {{"y", 7}}}}), thing("Ball", {0, 2, 0}, {.5f, .5f, .5f}, Body::Dynamic),
                         thing("Mixer", {9, 1, 0}, {4, .5f, .5f}, Body::Fixed, {{"Spin", {}}}), thing("Hit", {9, 1, 2}, {.5f, .5f, .5f}, Body::Dynamic),
                         thing("Shelf", {9, .25f, 2}, {1, 1, 1}, Body::Fixed)};
            l.objects[0].model.clear();
            l.objects[1].parent = 0;
            l.objects[3].bounce = l.objects[2].bounce = 0;
            l.objects[3].mass = 5;
            Physics sim(l);
            Components parts(l, sim);
            float top = 0;
            for (int i = 0; i < 60; i++)
                run(parts, 1), top = i > 40 ? std::max(top, sim.position(3).y) : 0;
            CHECK(near(at(sim.matrices()[1]), {0, 5, -2}) || near(at(sim.matrices()[1]), {0, 5, 2}))
            for (int i = 0; i < 60; i++)
                run(parts, 1), top = std::max(top, sim.position(3).y);
            CHECK(top > 2.6f && top < 3) // .35 + 2.5
            CHECK(!near(sim.position(5), {9, 1, 2}, .2f)) // The arm hit it.
        }
        {
            // A program's own type: the order of its callbacks, an error, and what the registry refuses.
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
            ComponentType type{"Diary", "", {{"limit", 100, 0, 100, true}}, ComponentType::Needs::Nothing,
                               [](const Component& c) -> std::unique_ptr<Behaviour> { return std::make_unique<Diary>(c); }};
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
            CHECK(scriptTemplate("Bounce").find("Script script({\"Bounce\",") != std::string::npos && rejects([] { scriptTemplate("two words"); }))
            {
                std::ifstream file(assets / "../tests/script.cpp"); // Compiled into this program, so a new script compiles and runs.
                std::string sample((std::istreambuf_iterator<char>(file)), {});
                CHECK(sample == scriptTemplate("Sample"))
                Level l;
                l.objects = {thing("Lift", {0, 3, 0}, {1, 1, 1}, Body::Fixed, {{"Sample", {{"height", 1}}}})};
                Physics sim(l);
                Components parts(l, sim);
                for (int i = 0; i < 60; i++) // A quarter of a round.
                    parts.step(1 / 120.f);
                CHECK(parts.running() == 1 && std::abs(sim.position(0).y - 4) < .05f)
            }
            Level l;
            l.objects = {thing("Floor", {0, -.5f, 0}, {9, 1, 9}, Body::Fixed, {{"Diary", {{"limit", 2.4f}}}, {"Nowhere", {{"a", 1}}}}),
                         thing("Box", {0, .5f, 0}, {1, 1, 1}, Body::Dynamic, {{"Spin", {}}})};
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
            CHECK(rejects([&] { Level::load("parts.level"); }))
            std::filesystem::remove("parts.level"), std::filesystem::remove("part.prefab");
            for (auto bad : {Component{"a b", {}}, Component{"Spin", {{"y", NAN}}}, Component{"Spin", {{"", 1}}}}) {
                l.objects[0].components = {bad};
                CHECK(rejects([&] { l.validate(); }))
            }
            l.objects[0].components.assign(9, {"Spin", {}});
            CHECK(rejects([&] { l.validate(); }))
        }
        {
            // Motors, springs and breaking joints. The axis of a hinge or slider is Y.
            using Type = BodyJoint::Type;
            auto held = [&](Type type, std::vector<Component> with, float mass = 2) {
                Level l;
                l.objects = {thing("Arm", {0, 5, 0}, {2, .2f, .2f}, Body::Dynamic, std::move(with)), thing("Plate", {50, 0, 0}, {1, 1, 1}, Body::Fixed, {{"Switch", {{"channel", 4}}}}),
                             thing("Key", {50, 8, 0}, {.5f, .5f, .5f}, Body::Dynamic)};
                l.objects[1].trigger = true, l.objects[0].mass = mass;
                l.objects[0].joints = {{.type = type}};
                return l;
            };
            auto angle = [](Physics& sim) { auto m = sim.matrices()[0]; return std::atan2(-m.m[2], m.m[0]); };
            {
                auto l = held(Type::Hinge, {{"Motor", {{"turn", 90}, {"channel", 4}, {"back", 1}}}});
                l.objects[0].joints[0].limited = true, l.objects[0].joints[0].low = -.5f, l.objects[0].joints[0].high = 1;
                l.save("motor.level");
                l = Level::load("motor.level");
                std::filesystem::remove("motor.level");
                Physics sim(l);
                Components parts(l, sim);
                CHECK(parts.running() == 2)
                run(parts, 12); // 0.2 s. The channel is off: back.
                CHECK(std::abs(std::abs(angle(sim)) - .314f) < .03f)
                const float sign = angle(sim) < 0 ? 1.f : -1.f; // Of the picture's angle against the joint's.
                run(parts, 60);
                CHECK(std::abs(angle(sim) * sign + .5f) < .03f)
                Component same = l.objects[0].components[0];
                same.values["channel"] = 0;
                l.objects[0].components = {same};
                Physics other(l);
                Components on(l, other);
                run(on, 30);
                CHECK(std::abs(angle(other) * sign - .785f) < .04f)
                run(on, 600); // Against the limit, until it sleeps.
                CHECK(std::abs(angle(other) * sign - 1) < .03f)
            }
            {
                auto l = held(Type::Slider, {{"Motor", {{"slide", 2}, {"force", 200}}}});
                Physics sim(l);
                Components parts(l, sim);
                run(parts, 60);
                CHECK(std::abs(sim.position(0).y - 7) < .1f)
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
                CHECK(std::abs(angle(sim)) < .03f)
                l = held(Type::Rope, {{"Spring", {{"bounces", 1}, {"damping", 1}}}});
                Physics elastic(l);
                Components hung(l, elastic);
                run(hung, 600);
                CHECK(std::abs(5 - elastic.position(0).y - 9.81f / (4 * pi * pi)) < .03f) // g / (2 pi f)^2
            }
            {
                // It hangs with 20 N. A jerk breaks it, and it stays broken after a load.
                auto l = held(Type::Rope, {{"Break", {{"force", 60}}}});
                Physics sim(l);
                Components parts(l, sim);
                run(parts, 15); // Before it sleeps.
                CHECK(std::abs(sim.strain(0) - 2 * 9.81f) < 1 && sim.joints().size() == 1 && std::abs(sim.position(0).y - 5) < .02f)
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
                Physics loose(l);
                CHECK(Components(l, loose).running() == 1) // Only the switch.
            }
        }
        {
            // An exit and what goes along with the player: a remembered channel and a script's own value.
            namespace fs = std::filesystem;
            fs::create_directories("exit-test/sub");
            Level cave;
            cave.objects = {thing("Floor", {0, -.5f, 0}, {9, 1, 9}, Body::Fixed), thing("Player start", {1, 0, 0}, {1, 1, 1}, Body::Fixed),
                            thing("Player start 2", {2, 0, 3}, {1, 1, 1}, Body::Fixed, {{"Remember", {}}}), thing("Memory", {}, {1, 1, 1}, Body::None, {{"Remember", {{"channel", 3}}}})};
            cave.objects[2].transform.rotation.y = 1;
            cave.save("exit-test/sub/cave.level");
            Level l;
            l.objects = {thing("Floor", {0, -.5f, 0}, {9, 1, 9}, Body::Fixed), thing("Gate", {0, 1, 4}, {2, 2, 2}, Body::Fixed, {{"Exit", {{"start", 2}, {"stay", 1}}, "exit-test/sub/cave.level"}}),
                         thing("Plate", {0, .1f, 0}, {2, .2f, 2}, Body::Fixed, {{"Switch", {{"channel", 3}}}, {"Remember", {{"channel", 3}}}}),
                         thing("Lost", {0, 1, -4}, {1, 1, 1}, Body::Fixed, {{"Exit", {}}})};
            l.objects[1].trigger = l.objects[2].trigger = true;
            l.save("exit-test/main.level");
            l = Level::load("exit-test/main.level");
            CHECK(l.objects[1].components[0].file == fs::absolute("exit-test/sub/cave.level").string() && l.objects[2].components[1].file.empty())
            CHECK(assetDependencies("exit-test/main.level").size() == 1)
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
            CHECK(start && near(start->position, {2, 0, 3}) && std::abs(start->yaw + 1) < .01f && near(playerStart(next)->position, {1, 0, 0}))
            CHECK(next.objects[1].body == Body::None && !next.objects[2].visible && next.objects[2].components.empty())
            Physics after(next);
            Components arrived(next, after, parts.kept());
            CHECK(arrived.on(3) && arrived.kept("coins") == 7)
            {
                Physics again(l); // A player who arrives inside an exit stays.
                Components back(l, again);
                Character inside(again, {0, .1f, 4});
                run(back, 60, &inside);
                CHECK(!back.leaving())
            }
            std::vector<std::pair<std::string, Level>> both;
            l.objects[1].components[0].file = fs::absolute("exit-test/game/level1.level").string();
            l.objects.pop_back();
            both.emplace_back("game.level", l), both.emplace_back("level1.level", cave);
            CHECK(packLevels(both, "exit-test/game") == 0)
            { // One file with a folder in it. The folder does not have to be there, and other files stay as they are.
                fs::create_directories("exit-test/game/Sub");
                fs::copy_file(assets / "beacon.gltf", "exit-test/game/Sub/Beacon.gltf");
                fs::copy_file(assets / "chime.mp3", "exit-test/game/chime.mp3");
                std::ofstream("exit-test/game/empty.txt");
                auto objects = Level::load("exit-test/game/game.level").objects.size();
                writePack("exit-test/game", "exit-test/all.pack");
                openPack("exit-test/all.pack", "exit-test/away");
                CHECK(Level::load("exit-test/away/game.level").objects.size() == objects)
                CHECK(loadSound("exit-test/away/chime.mp3").samples.size() == loadSound(assets / "chime.mp3").samples.size())
                CHECK(readModel("exit-test/away/sub/BEACON.gltf#mesh0.0").size() == readModel((assets / "beacon.gltf").string() + "#mesh0.0").size())
                CHECK(readFile("exit-test/away/x/../empty.txt").empty() && rejects([] { readFile("exit-test/away/none.txt"); }))
                CHECK(readFile("exit-test/game/game.level") == readFile("exit-test/away/game.level"))
                uintmax_t loose = 0;
                for (auto& e : fs::recursive_directory_iterator("exit-test/game"))
                    loose += e.is_regular_file() ? e.file_size() : 0;
                auto whole = readFile("exit-test/all.pack");
                std::cout << "Packed " << loose << " bytes into " << whole.size() << "\n";
                CHECK(whole.size() < loose * 9 / 10)
                { // The bytes of a damaged file do not come out.
                    auto bad = whole;
                    std::fill(bad.begin() + bad.size() / 20, bad.end(), '\xff');
                    std::ofstream("exit-test/bad.pack", std::ios::binary) << bad;
                    openPack("exit-test/bad.pack", "exit-test/away");
                    CHECK(rejects([] { readFile("exit-test/away/game.level"); }))
                    openPack("exit-test/all.pack", "exit-test/away");
                }
                for (size_t size : {size_t(0), size_t(7), size_t(20), whole.size() - 1}) {
                    std::ofstream("exit-test/cut.pack", std::ios::binary) << whole.substr(0, size);
                    CHECK(rejects([] { openPack("exit-test/cut.pack", "exit-test/away"); }))
                }
                fs::remove_all("exit-test/game/Sub"), fs::remove("exit-test/game/chime.mp3"), fs::remove("exit-test/game/empty.txt");
            }
            fs::rename("exit-test/game", "exit-test/moved");
            CHECK(fs::exists(Level::load("exit-test/moved/game.level").objects[1].components[0].file))
            std::ofstream("exit-test/main.level", std::ios::app) << "FILES 1\n1 4 \"x\"\n";
            CHECK(rejects([] { Level::load("exit-test/main.level"); }))
            fs::remove_all("exit-test");
        }
        {
            // A region comes, is changed, goes, and is the same when it comes back. Another object that stands in it waits.
            namespace fs = std::filesystem;
            fs::create_directories("world-test");
            Level r;
            r.objects = {thing("Floor", {0, -.5f, 0}, {20, 1, 20}, Body::Fixed), thing("Crate", {0, .5f, 0}, {1, 1, 1}, Body::Dynamic),
                         thing("Plate", {5, .5f, 5}, {1, 1, 1}, Body::Fixed, {{"Switch", {{"channel", 9}, {"stay", 1}}}}),
                         thing("Coin", {-5, .5f, 5}, {1, 1, 1}, Body::Fixed, {{"Vanish", {}}}), thing("Shine", {0, 1, 0}, {.2f, .2f, .2f}, Body::None),
                         thing("Lift", {-5, .2f, -5}, {1, .2f, 1}, Body::Fixed, {{"Move", {{"y", 4}, {"seconds", 1}, {"channel", 9}}}}),
                         thing("Lamp", {5, 6, -5}, {.5f, .5f, .5f}, Body::Dynamic), thing("Pad", {8, .5f, 8}, {1, 1, 1}, Body::Fixed, {{"Switch", {{"channel", 11}}}}),
                         thing("Weight", {8, .25f, 8}, {.5f, .5f, .5f}, Body::Dynamic), thing("Fan", {0, 4, 0}, {}, Body::None, {{"Spin", {}}})};
            for (int i : {2, 3, 7})
                r.objects[i].trigger = true;
            r.objects[4].parent = 3, r.objects[9].transform.scale = {1, 1, 1};
            r.objects[6].joints = {{.type = BodyJoint::Type::Rope, .rope = {0, 2, 0}}};
            r.save("world-test/r.level");
            Level l;
            l.objects = {thing("Floor", {0, -.5f, 0}, {20, 1, 20}, Body::Fixed), thing("A", {100, 0, 0}, {1, 1, 1}, Body::None, {{"Region", {{"distance", 40}}, "world-test/r.level"}}),
                         thing("Guest", {92, 3, 0}, {1, 1, 1}, Body::Dynamic), thing("B", {-100, 0, 0}, {1, 1, 1}, Body::None, {{"Region", {{"distance", 40}}, "world-test/r.level"}}),
                         thing("Bad", {0, 0, 900}, {1, 1, 1}, Body::None, {{"Region", {{"distance", 9}}, "world-test/none.level"}})};
            l.objects[1].model = l.objects[3].model = l.objects[4].model = "";
            l.validate();
            Jobs jobs;
            Physics sim(l);
            Components parts(l, sim);
            Sounds sounds(l, false);
            Regions world(l, sim, parts, sounds, jobs);
            CHECK(hasRegions(l) && !world.update({}, true) && world.loaded() == 0 && l.objects.size() == 5)
            CHECK(world.update({70, 0, 0}, true) && world.loaded() == 1 && l.objects.size() == 15 && l.objects[9].parent == 8)
            const size_t crate = 6, plate = 7, coin = 8, lift = 10, lamp = 11, fan = 14;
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
            CHECK(near(sim.position(2), guestAt, .02f)) // It did not fall.
            CHECK(!sim.raycast({100, 9, 0}, {0, -1, 0}, 50))
            // Another region takes the same places. Both have the same file, but not the same changes.
            CHECK(world.update({-100, 0, 0}, true) && l.objects.size() == 15 && near(sim.position(crate), {-100, .5f, 0}) && parts.hidden().empty())
            CHECK(world.update({160, 0, 0}) && world.update({100, 0, 0}, true) && world.loaded() == 1 && l.objects.size() == 15)
            CHECK(near(sim.position(crate), crateAt, .02f) && parts.hidden() == std::set<size_t>({coin, coin + 1}) && sim.position(lift).y > 4 && near(at(sim.matrices()[fan]), at(fanAt)))
            CHECK(near({sim.matrices()[fan].m[0], 0, sim.matrices()[fan].m[2]}, {fanAt.m[0], 0, fanAt.m[2]}))
            for (int i = 0; i < 60; i++) {
                run(parts, 1);
                CHECK(parts.on(9) && parts.on(11) && sim.position(lift).y > 4)
            }
            auto rope = sim.joints();
            CHECK(rope.size() == 1 && near(rope[0].other, {105, 8, -5}, .05f) && length(rope[0].on - rope[0].other) < 2.05f) // It hangs where it hung.
            CHECK(sim.raycast({100, 9, 5}, {0, -1, 0}, 50) && near(sim.position(2), guestAt, .1f))
            {
                // The player stops in region B, while A with its changes and the guest is away, and goes on in a new program.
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
                p.save("world-test/new/p.txt");
                CHECK(parts.running() == had && !fs::exists("world-test/new/p.txt.new"))
                auto back = Progress::load("world-test/new/p.txt");
                CHECK(back.game == "1" && back.level == p.level && near(back.feet, {1, 2, 3}) && near(back.home, {4, 5, 6}) && back.yaw == .5f && back.kept == p.kept && back.regions.size() == 3)
                CHECK(back.left.size() == 2 && back.left[0].level == "b.level" && back.left[0].own.poses.size() == 5 && back.left[0].regions.size() == 3 && back.left[0].copies == p.left[0].copies && back.left[0].own.memory.saved == p.own.memory.saved && back.left[1].level == "empty.level" && back.copies.empty())
                CHECK(back.own.memory.clips.size() == 1 && back.own.memory.clips.at(2).clip == "walk \"fast\"" && back.own.memory.clips.at(2).time == 3.5f && !back.own.memory.clips.at(2).loop && back.own.memory.clips.at(2).also.at(0).part == .5f && back.left[0].own.memory.clips.empty())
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
                CHECK(near(sim2.position(2), guestAt, .02f)) // Its floor is not there, and it did not fall.
                CHECK(world2.update({100, 0, 0}, true) && near(sim2.position(crate), crateAt, .02f) && sim2.position(lift).y > 4)
                CHECK(parts2.hidden() == std::set<size_t>({coin, coin + 1})) // Vanished for ever, which is endless in the file.
                run(parts2, 60);
                CHECK(parts2.on(9) && parts2.on(11) && near(sim2.position(2), guestAt, .1f))
                back.regions.pop_back();
                CHECK(rejects([&] { world2.restore(back.regions); }))
                auto text = readText("world-test/new/p.txt");
                for (size_t cut : {size_t(0), size_t(5), text.size() / 3, text.size() / 2, text.size() - 5}) {
                    std::ofstream("world-test/new/cut.txt") << text.substr(0, cut);
                    CHECK(rejects([] { Progress::load("world-test/new/cut.txt"); }))
                }
                CHECK(world.update({160, 0, 0}) && world.update({100, 0, 0}, true))
            }
            sim.impulse(2, {0, 4, 0}), run(parts, 5);
            CHECK(sim.position(2).y > guestAt.y + .1f) // The guest is awake again.
            world.update({0, 0, 900}, true);
            CHECK(world.loaded() == 0 && !world.update({0, 0, 900}, true)) // A missing file is reported once, and the game goes on.
            releaseImports();
            fs::remove_all("world-test");
        }
        {
            // A day of 24 seconds: the sun rises at +X, the moon follows, the night channel turns on a lamp, and rain comes with a channel.
            Level l;
            l.objects = {thing("Sky", {}, {1, 1, 1}, Body::None, {{"Day", {{"hour", 12}, {"minutes", .4f}, {"channel", 7}}}, {"Weather", {{"channel", 7}, {"fade", 1}, {"rain", .5f}}}})};
            l.lights = {{.intensity = 9, .shadows = true, .channel = 7}, {.intensity = 5}};
            l.sunColor = 0xfff0e0;
            l.save("sky-test.level");
            auto back = Level::load("sky-test.level");
            CHECK(back.lights[0].shadows && back.lights[0].channel == 7 && !back.lights[1].shadows && std::abs(back.sunColor.b - 224 / 255.f) < 1e-5f)
            auto bad = l;
            bad.lights[0].channel = 65;
            CHECK(rejects([&] { bad.validate(); }))
            std::filesystem::remove("sky-test.level");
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
            CHECK(now.sun.y > .9f && now.sunlight < .3f && now.zenith.b < .3f && now.lights[0].intensity == 9 && parts.on(7) && std::abs(air->rain - .5f) < 1e-4f && now.look.fog > 0)
            run(parts, 60 * 8); // 8:00
            air = parts.light(now);
            CHECK(air->wet > .2f && air->wet < .5f && now.sun.x > 0 && now.lights[0].intensity == 0 && air->rain == 0 && now.look.fog == l.look.fog && std::abs(air->hour - 8) < .05f)
            CHECK(startAir(l).hour == 12 && startAir(l).rain == 0)
            l.objects[0].components[1].values["channel"] = 0;
            CHECK(startAir(l).rain == .5f && startAir(l).wet == .5f && startAir(l).clouds == 0)
            l.objects[0].components[1].values = {{"channel", 7}, {"fade", 1}, {"rain", 0}, {"snow", 1}};
            {
                Physics winter(l);
                Components snowy(l, winter);
                run(snowy, 60 * 19); // 7:00, after 12 seconds of snow
                const float most = snowy.light(now)->white;
                run(snowy, 60 * 5); // 12:00
                CHECK(most > .13f && most < .23f && snowy.light(now)->white < most - .03f && snowy.light(now)->wet == 0)
            }
            l.objects[0].components[1].values = {{"rain", 0}, {"snow", 1}};
            CHECK(startAir(l).white == 1 && startAir(l).wet == 0)
            l.objects[0].components[1].values = {{"rain", 0}, {"clouds", 1}};
            CHECK(startAir(l).clouds == 1 && startAir(l).rain == 0)
            auto clear = l;
            setAir(now, l, startAir(l)), setAir(clear, l, {.hour = 12});
            CHECK(now.sunlight == clear.sunlight && now.look.fog == clear.look.fog)
            setAir(now, l, startAir(l)), setAir(now, l, {}); // The editor's way back.
            CHECK(now.sun.y == l.sun.y && now.zenith.r == l.zenith.r && now.look.fog == l.look.fog && startAir({}).hour < 0)
            l.objects.clear(), l.lights.pop_back(), l.lights[0].channel = 0;
            Physics none(l);
            CHECK(!Components(l, none).light(now))
        }
        {
            // A cutscene waits for a channel, moves its actor, gives a channel, and does not come again. Then a player seen from behind.
            std::ofstream("film-test.sequence") << "length 2\nfade 0 1\nfade 1 0\nshot 0 eye 1 2 3 look 0 1 0 fov 40\nmark 0 Hero at 0 0 4 face 90 play none\n"
                                                   "mark 2 Hero at 4 0 4 face 90 play none\nsay 0.5 1 Hero Words\nevent 1 5\nevent 2 6\nevent 2 door\n";
            Level l;
            l.objects = {thing("Floor", {0, -.5f, 0}, {40, 1, 40}, Body::Fixed, {}), thing("Hero", {9, 0, 9}, {1, 1, 1}, Body::None, {{"Avatar", {{"distance", 4}}}}),
                         thing("Film", {}, {1, 1, 1}, Body::None, {{"Cutscene", {{"channel", 3}}, "film-test.sequence"}}), thing("Wall", {0, 2, -8}, {40, 4, 1}, Body::Fixed, {})};
            Physics sim(l);
            Components parts(sim);
            Character walker(sim, {0, 0, 0});
            auto go = [&](Components& p, int steps, Vec3 speed = {}) {
                for (int i = 0; i < steps; i++)
                    walker.move(speed + Vec3{0, -1, 0}, 1 / 120.f), p.step(1 / 120.f, &walker);
            };
            CHECK(parts.running() == 2 && !parts.film() && !parts.view(nullptr, 0, 0, 70))
            go(parts, 10);
            auto camera = *parts.view(&walker, 0, 0, 70);
            CHECK(length(parts.object(1).transform.position - walker.feet()) < .05f && std::abs(camera.eye.z + 4) < .05f && camera.fov == 70)
            go(parts, 60, {3, 0, 0});
            CHECK(std::abs(wrap(parts.object(1).transform.rotation.y + pi / 2)) < .1f) // bx turns the other way.
            walker.place({0, 0, -6});
            go(parts, 1);
            CHECK(parts.view(&walker, 0, 0, 70)->eye.z > -7.5f) // In front of the wall.
            parts.send(3, true);
            go(parts, 65);
            CHECK(parts.film() && parts.film()->line && parts.film()->black > .4f && parts.film()->black < .6f && parts.view(&walker, 0, 0, 70)->fov == 40)
            CHECK(parts.acts(1) && std::abs(parts.object(1).transform.position.x - 1) < .1f && !parts.on(5))
            std::vector<size_t> all{0, 1, 2, 3};
            auto middle = parts.memory(all);
            go(parts, 70);
            CHECK(parts.on(5) && !parts.on(6))
            parts.skip();
            go(parts, 2);
            CHECK(!parts.film() && parts.on(6) && !parts.acts(1) && length(parts.object(1).transform.position - walker.feet()) < .05f)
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
            std::filesystem::remove("film-test.level"), std::filesystem::remove("film-test.level.meta"), std::filesystem::remove("film-test.sequence"), std::filesystem::remove("film-test.sequence.meta");
        }
        {
            // Built-in shapes: closed bounds, normals that point out, and a body that rests on the floor.
            const std::map<std::string, size_t> budgets{
                {"@box", 12}, {"@sphere", 360}, {"@bean", 256}, {"@cylinder", 80}, {"@cone", 40},
                {"@pyramid", 6}, {"@ramp", 8}, {"@ring", 384}, {"@circle", 80}, {"@square", 12}, {"@sheet", 2}};
            for (auto& s : builtInShapes) {
                auto mesh = readModel(s.model);
                CHECK(mesh.size() <= 3 * budgets.at(s.model))
                for (size_t i = 0; i < mesh.size(); i += 3)
                    CHECK(length(cross(mesh[i + 1].pos - mesh[i].pos, mesh[i + 2].pos - mesh[i].pos)) > 1e-8f)
                Vec3 lo{9, 9, 9}, hi{-9, -9, -9};
                for (auto& v : mesh) {
                    lo = {std::min(lo.x, v.pos.x), std::min(lo.y, v.pos.y), std::min(lo.z, v.pos.z)};
                    hi = {std::max(hi.x, v.pos.x), std::max(hi.y, v.pos.y), std::max(hi.z, v.pos.z)};
                    CHECK(std::abs(length(v.normal) - 1) < .001f)
                }
                CHECK(near(hi, -lo) && hi.x == .5f)
                for (auto& v : mesh) // A little way out along the normal is not deeper in the shape.
                    CHECK(std::string(s.model) == "@ring" || dot(v.normal, v.pos - Vec3{0, s.model == std::string("@pyramid") || s.model == std::string("@ramp") ? -.2f : 0, s.model == std::string("@ramp") ? .2f : 0}) > -.51f)
                Level l;
                l.objects = {thing("Floor", {0, -.5f, 0}, {40, 1, 40}, Body::Fixed), thing(s.name, {0, hi.y + .3f, 0}, {1, 1, 1}, Body::Dynamic)};
                l.objects[1].model = s.model;
                Physics sim(l);
                for (int i = 0; i < 300; i++)
                    sim.step(1 / 60.f);
                float y = sim.position(1).y;
                CHECK(y > -.01f && y < 1.2f)
            }
            Level l; // A ramp has a slope, and a cone has a point.
            l.objects = {thing("Ramp", {0, .5f, 0}, {1, 1, 1}, Body::Fixed)};
            l.objects[0].model = "@ramp";
            auto high = Physics(l).raycast({0, 5, .4f}, {0, -1, 0}, 10), low = Physics(l).raycast({0, 5, -.4f}, {0, -1, 0}, 10);
            CHECK(high && low && std::abs(low->distance - high->distance - .8f) < .05f)
            // A lying cylinder rolls down 5 degrees, whatever the number of sides that are drawn.
            l.objects = {thing("Slope", {}, {60, 1, 10}, Body::Fixed), thing("Barrel", {0, 1.02f, 0}, {1, 1, 1}, Body::Dynamic)};
            l.objects[0].transform.rotation = {0, 0, 5 * pi / 180}, l.objects[1].transform.rotation = {pi / 2, 0, 0};
            l.objects[1].model = "@cylinder";
            Physics slope(l);
            for (int i = 0; i < 600; i++)
                slope.step(1.f / 120);
            CHECK(std::abs(slope.position(1).x) > 2)
            // A picture becomes blocks: 2 x 1 pixels, one of them clear.
            const unsigned char png[]{137, 80, 78, 71, 13, 10, 26, 10, 0, 0, 0, 13, 73, 72, 68, 82, 0, 0, 0, 2, 0, 0, 0, 1, 8, 6, 0, 0, 0, 244, 34, 127, 138, 0, 0, 0, 17, 73, 68, 65, 84, 120, 156, 99, 248, 207, 192, 240, 159, 129, 129, 129, 1, 0, 12, 252, 1, 255, 253, 45, 119, 109, 0, 0, 0, 0, 73, 69, 78, 68, 174, 66, 96, 130};
            std::ofstream("dots.png", std::ios::binary).write(reinterpret_cast<const char*>(png), sizeof(png));
            auto dots = readModel("dots.png");
            CHECK(dots.size() == 36) // One block.
            for (auto& v : dots)
                CHECK(v.pos.x <= 0 && v.u == .25f)
            std::filesystem::remove("dots.png");
        }
        {
            // Keyframes: text, ways between keys, setting a key, and the component.
            auto k = Keyframes::parse("length 2 # two\nkey 0 move 0 0 0 turn 0 0 0 scale 1 1 1 straight\nkey 1 move 2 0 0 turn 0 90 0 scale 2 1 1 hold\nkey 2 move 0 0 0 turn 0 360 0 scale 1 1 1 smooth\n");
            CHECK(Keyframes::parse(k.text()).text() == k.text())
            CHECK(near(k.sample(.5f).move, {1, 0, 0}) && k.sample(1.9f).move.x == 2 && std::abs(k.sample(5).turn.y - 2 * pi) < .001f)
            auto ease = [](const char* way, float time) { return Keyframes::parse(std::string("length 1\nkey 0 move 0 0 0 turn 0 0 0 scale 1 1 1 ") + way + "\nkey 1 move 1 0 0 turn 0 0 0 scale .01 1 1 hold\n").sample(time); };
            CHECK(ease("in", .5f).move.x == .25f && ease("out", .5f).move.x == .75f && ease("over", .7f).move.x > 1.05f && ease("over", .7f).scale.x > 0 && std::abs(ease("bounce", 1 / 2.75f).move.x - 1) < .001f && std::abs(ease("bounce", 1.5f / 2.75f).move.x - .75f) < .001f)
            CHECK(std::abs(ease("curve .42 0 .58 1", .5f).move.x - .5f) < .001f && std::abs(ease("curve .25 .1 .25 1", .5f).move.x - .8024f) < .001f && ease("curve 0 2 1 2", .5f).move.x > 1.5f) // As CSS has them.
            CHECK(rejects([&] { ease("curve 2 0 1 1", 0); }) && rejects([&] { ease("curve .1 0", 0); }) && Keyframes::parse("length 1\nkey 0 move 0 0 0 turn 0 0 0 scale 1 1 1 curve .1 -1 .9 2\n").text().ends_with("curve 0.1 -1 0.9 2\n"))
            for (auto way : {"in", "out", "over", "bounce", "smooth", "curve .4 0 .2 1"})
                CHECK(std::abs(ease(way, 0).move.x) < .001f && std::abs(ease(way, .9999f).move.x - 1) < .01f)
            Transform home{{1, 1, 1}, {0, .5f, 0}, {2, 2, 2}};
            auto p = k.pose(home, 1);
            CHECK(near(p.position, {3, 1, 1}) && near(p.scale, {4, 2, 2}))
            CHECK(k.set(home, 1.5f, {{1, 4, 1}, {0, .5f + pi / 2, 0}, {2, 2, 2}}) == 2 && k.keys.size() == 4 && near(k.sample(1.5f).move, {0, 3, 0}))
            CHECK(k.set(home, 1.503f, home) == 2 && k.keys.size() == 4 && near(k.keys[2].move, {}))
            for (auto bad : {"key 0 move 0 0 0 turn 0 0 0 scale 1 1 1 hold", "length 0", "length 1\nkey 2 move 0 0 0 turn 0 0 0 scale 1 1 1 hold", "length 1\nkey 0 move 0 0 0 turn 0 0 0 scale 0 1 1 hold", "length 1\nkey 0 move 0 0 0 turn 0 0 0 scale 1 1 1 fast", "length 1 2"})
                CHECK(rejects([&] { Keyframes::parse(bad); }))
            Keyframes::parse("length 1\nkey 0 move 0 0 0 turn 0 0 0 scale 1 1 1 straight\nkey 1 move 0 4 0 turn 0 0 0 scale 3 1 1 straight\n").save("lift.anim");
            Level l;
            l.objects = {thing("Loop", {0, 0, 0}, {1, 1, 1}, Body::None, {{"Animator", {}, "lift.anim"}}), thing("Once", {5, 0, 0}, {1, 1, 1}, Body::Fixed, {{"Animator", {{"loop", 0}, {"channel", 3}}, "lift.anim"}})};
            Physics sim(l);
            Components parts(sim);
            CHECK(parts.running() == 2)
            run(parts, 90);
            CHECK(std::abs(parts.object(0).transform.position.y - 2) < .1f && std::abs(parts.object(0).transform.scale.x - 2) < .1f && parts.object(1).transform.position.y == 0)
            parts.send(3, true), run(parts, 90);
            CHECK(std::abs(parts.object(1).transform.position.y - 4) < .01f && std::abs(sim.matrices()[1].m[0] - 3) < .01f)
            parts.send(3, false), run(parts, 30);
            CHECK(std::abs(parts.object(1).transform.position.y - 2) < .1f)
            l.save("lift.level");
            CHECK(assetDependencies("lift.level").size() == 1)
            for (auto file : {"lift.level", "lift.level.meta", "lift.anim", "lift.anim.meta"})
                std::filesystem::remove(file);
        }
        { // One animation for a group: an arm, and the hand in it. A name can have spaces.
            auto k = Keyframes::parse("length 1\nkey 0 move 0 0 0 turn 0 0 0 scale 1 1 1 straight\nkey 1 move 2 0 0 turn 0 0 0 scale 1 1 1 hold\n"
                                      "object Left arm\nkey 0 move 0 0 0 turn 0 0 0 scale 1 1 1 straight\nkey 1 move 0 4 0 turn 0 0 0 scale 1 1 1 hold\n"
                                      "object Left arm/Hand\nkey 0 move 0 0 0 turn 0 0 0 scale 1 1 1 straight\nkey 1 move 0 0 6 turn 0 0 0 scale 1 1 1 hold\nobject Gone\nkey 0 move 9 9 9 turn 0 0 0 scale 1 1 1 hold\n");
            CHECK(k.parts.size() == 3 && k.parts[1].path == "Left arm/Hand" && Keyframes::parse(k.text()).text() == k.text())
            CHECK(rejects([&] { Keyframes::parse("length 1\nobject A\nobject A\n"); }) && rejects([&] { Keyframes::parse("length 1\nobject\n"); }))
            k.save("group.anim");
            Level l;
            l.objects = {thing("Hand", {}, {1, 1, 1}, Body::None, {}), thing("Robot", {1, 0, 0}, {1, 1, 1}, Body::None, {{"Animator", {}, "group.anim"}}), thing("Left arm", {0, 1, 0}, {1, 1, 1}, Body::None, {}), thing("Hand", {0, 1, 0}, {1, 1, 1}, Body::None, {})};
            l.objects[2].parent = 1, l.objects[3].parent = 2;
            Physics sim(l);
            Components parts(sim);
            run(parts, 30);
            const auto hand = parts.position(3);
            CHECK(parts.running() == 1 && std::abs(hand.x - 2) < .05f && std::abs(hand.y - 4) < .1f && std::abs(hand.z - 3) < .1f && length(parts.position(0)) == 0)
            for (auto file : {"group.anim", "group.anim.meta"})
                std::filesystem::remove(file);
        }
        { // A level that was saved with the old name of a script.
            Level l;
            l.objects = {thing("Coin", {}, {1, 1, 1}, Body::None, {{"Collect", {{"need", 3}}}, {"Unknown", {}}})};
            l.save("old.level");
            const auto now = Level::load("old.level").objects[0].components;
            CHECK(now[0].type == "CollectibleComponent" && now[0].values.at("need") == 3 && now[1].type == "Unknown")
            for (auto file : {"old.level", "old.level.meta"})
                std::filesystem::remove(file);
        }
        {
            // The scripts that come with the engine, with a player and without one.
            Level l;
            l.objects = {thing("Floor", {0, -.5f, 0}, {80, 1, 80}, Body::Fixed),
                         thing("Follow", {0, 1, 8}, {1, 1, 1}, Body::None, {{"FollowComponent", {}}}),
                         thing("Look", {5, 1, 0}, {1, 1, 1}, Body::None, {{"LookAtComponent", {}}}),
                         thing("Orbit", {10, 1, 0}, {1, 1, 1}, Body::None, {{"OrbitComponent", {}}}),
                         thing("Pulse", {12, 1, 0}, {1, 1, 1}, Body::None, {{"PulseComponent", {{"size", 2}}}}),
                         thing("Shake", {14, 1, 0}, {1, 1, 1}, Body::None, {{"ShakeComponent", {}}}),
                         thing("Blink", {16, 1, 0}, {1, 1, 1}, Body::Fixed, {{"BlinkComponent", {}}}),
                         thing("Coin", {.5f, 0, 0}, {1, 1, 1}, Body::None, {{"CollectibleComponent", {{"channel", 7}, {"need", 2}}}}),
                         thing("Coin", {-20, 1, 0}, {1, 1, 1}, Body::Dynamic, {{"CollectibleComponent", {{"channel", 7}, {"need", 2}}}}),
                         thing("Door", {0, 1, -2}, {1, 2, .2f}, Body::Fixed, {{"DoorHingeComponent", {}}}),
                         thing("Timer", {}, {1, 1, 1}, Body::None, {{"TimerComponent", {{"seconds", 1}, {"lasts", .5f}, {"channel", 9}}}})};
            l.objects[7].parent = 5, l.objects[7].transform.position = {-13.5f, 0, 0}; // Under a parent: the place counts, not the numbers.
            Physics sim(l);
            Components parts(sim);
            CHECK(parts.running() == 10)
            run(parts, 75);
            CHECK(near(parts.object(1).transform.position, {0, 1, 8}) && parts.object(9).transform.position.y == 1 && parts.hidden() == std::set<size_t>{6})
            CHECK(parts.object(4).transform.scale.x > 1 && parts.object(4).transform.scale.x < 2 && std::abs(length(parts.object(3).transform.position - Vec3{10, 1, 0}) - 2) < .01f)
            CHECK(parts.on(9) && length(parts.object(5).transform.position - Vec3{14, 1, 0}) < .1f)
            Character walker(sim, {0, 0, 0});
            run(parts, 300, &walker);
            CHECK(std::abs(parts.object(1).transform.position.z - 1.5f) < .05f && !parts.on(9))
            CHECK(std::abs(wrap(parts.object(2).transform.rotation.y - pi / 2)) < .05f) // It looks to -X.
            CHECK(std::abs(parts.object(9).transform.position.y - 3.5f) < .01f && parts.hidden().contains(7) && parts.kept("taken 7") == 1 && !parts.on(7))
            walker.place({-20, 0, 0});
            run(parts, 60, &walker);
            CHECK(parts.on(7) && parts.kept("taken 7") == 2 && parts.object(9).transform.position.y == 1)
        }
        {
            // The same for those that change the player, with what the Player does in each step.
            Level l;
            l.objects = {thing("Floor", {0, -.5f, 0}, {200, 1, 200}, Body::Fixed),
                         thing("Hero", {0, 2, 0}, {1, 1, 1}, Body::None, {{"CharacterMovementComponent", {{"speed", 5}, {"jump", 3}, {"gravity", 25}}}}),
                         thing("Pad", {10, .05f, 0}, {2, .1f, 2}, Body::Fixed, {{"JumpPadComponent", {{"height", 6}}}}),
                         thing("Crate", {10.5f, .8f, 0}, {.5f, .5f, .5f}, Body::Dynamic),
                         thing("Gate A", {20, .5f, 0}, {2, 1, 2}, Body::Fixed, {{"TeleportComponent", {}, "", "Gate B"}}),
                         thing("Gate B", {30, .5f, 0}, {2, 1, 2}, Body::Fixed, {{"TeleportComponent", {}, "", "Gate A"}}),
                         thing("Guard", {0, 1, 50}, {1, 1, 1}, Body::None, {{"PatrolComponent", {{"speed", 5}, {"wait", .5f}}, "", "Post"}}),
                         thing("Post", {5, 1, 50}, {1, 1, 1}, Body::None), thing("Post", {5, 1, 45}, {1, 1, 1}, Body::None),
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
            Character who(sim, {0, 0, 0});
            Vec3 velocity, home{0, 0, 0};
            float top = 0;
            auto play = [&](int steps, Vec3 wish = {}, bool jump = false) {
                top = 0;
                for (int i = 0; i < steps; i++) {
                    velocity = walk(who, velocity, wish, jump && !i, 1 / 120.f, parts.stride());
                    parts.step(1 / 120.f, &who);
                    parts.settle(who, velocity, home);
                    top = std::max(top, who.feet().y);
                }
            };
            auto go = [&](Vec3 to) { who.place(to), velocity = {}; };
            play(120, {5, 0, 0});
            CHECK(who.feet().x > 4 && near(parts.object(1).transform.position, who.feet() + Vec3{0, 1, 0}) && std::abs(wrap(parts.object(1).transform.rotation.y + pi / 2)) < .05f)
            CHECK(near(parts.object(6).transform.position, {4.95f, 1, 50}, .1f))
            play(180, {}, true);
            CHECK(std::abs(top - 3) < .1f && who.grounded())
            CHECK(near(parts.object(6).transform.position, {5, 1, 45}, .1f)) // After a wait at the first post.
            CHECK(sim.position(3).y > .3f)
            go({10, .2f, 0}), play(100);
            CHECK(std::abs(top - 6.1f) < .15f)
            go({20, 1.1f, 0}), play(60);
            CHECK(near(who.feet(), {30, 1, 0}, .1f)) // And it stays there.
            go({0, 0, 0}), play(30), go({30, 1.1f, 0}), play(60);
            CHECK(near(who.feet(), {20, 1, 0}, .1f))
            go({40, .2f, 0}), play(40);
            CHECK(parts.kept("health") == 60)
            play(120);
            CHECK(parts.kept("health") == 100 && near(who.feet(), home, .1f)) // Three times 40.
            go({50, 0, 0});
            for (int i = 0; i < 2; i++) {
                CHECK(!parts.hidden().contains(10))
                parts.press(Act::Attack, false), play(5), parts.press(Act::Attack, true), play(20);
            }
            CHECK(parts.hidden().contains(10) && parts.on(4))
            go({60, 1.2f, 0}), play(40);
            CHECK(who.feet().y > 1)
            play(100);
            CHECK(who.feet().y < .5f && parts.object(11).transform.position.y < .9f)
            play(120);
            CHECK(parts.object(11).transform.position.y == 1 && !parts.hidden().contains(11))
            go({70, 0, 0}), play(60);
            CHECK(near(parts.object(12).transform.position, {70, .9f, 0}, .05f))
        }
        {
            // Those that shoot, bring, carry and count.
            auto text = [](const char* type, std::map<std::string, float> values, const char* words) { return Component{type, std::move(values), "", words}; };
            Level l;
            l.objects = {thing("Floor", {0, -.5f, 0}, {400, 1, 400}, Body::Fixed),
                         thing("Hero", {0, 1, 0}, {1, 1, 1}, Body::None, {{"CharacterMovementComponent", {}}, {"DoubleJumpComponent", {}}, {"StaminaComponent", {{"seconds", 1}, {"rest", 1}}}, {"HealthComponent", {}}, text("WeaponComponent", {{"every", .1f}}, "Shot")}),
                         thing("Shot", {0, -9, 0}, {.2f, .2f, .2f}, Body::Dynamic, {{"ProjectileComponent", {}}}),
                         thing("Shot", {0, -9, 0}, {.2f, .2f, .2f}, Body::Dynamic, {{"ProjectileComponent", {}}}),
                         thing("Target", {0, 1, 12}, {2, 2, .3f}, Body::Fixed, {{"DestructibleComponent", {{"hits", 2}, {"channel", 5}}}}),
                         thing("Score", {}, {1, 1, 1}, Body::None, {text("CounterComponent", {{"channel", 5}, {"amount", 10}, {"goal", 10}, {"done", 6}}, "score")}),
                         thing("Bridge", {0, 1, 60}, {1, 1, 1}, Body::Fixed, {{"VisibilityComponent", {{"channel", 6}}}}),
                         thing("Turret", {50, 1, 8}, {1, 1, 1}, Body::Fixed, {text("WeaponComponent", {{"who", 1}, {"every", 5}}, "Shell"), {"PerceptionComponent", {{"channel", 7}, {"angle", 90}}}}),
                         thing("Shell", {0, -9, 0}, {.2f, .2f, .2f}, Body::Dynamic, {{"ProjectileComponent", {{"damage", 30}}}}),
                         thing("Nest", {80, 2, 0}, {1, 1, 1}, Body::None, {text("SpawnerComponent", {{"every", .5f}}, "Egg")}),
                         thing("Egg", {0, -9, 0}, {.5f, .5f, .5f}, Body::Dynamic), thing("Egg", {0, -9, 0}, {.5f, .5f, .5f}, Body::Fixed, {{"DamageDealerComponent", {}}}),
                         thing("Crate", {100, .26f, 1.5f}, {.5f, .5f, .5f}, Body::Dynamic, {{"GrabbableComponent", {}}, {"RespawnComponent", {}}}),
                         thing("Belt", {120, .05f, 0}, {4, .1f, 20}, Body::Fixed, {{"ConveyorBeltComponent", {}}}),
                         thing("Load", {121, .4f, -5}, {.5f, .5f, .5f}, Body::Dynamic),
                         thing("Ladder", {140, 2, .5f}, {1, 4, 1}, Body::Fixed, {{"LadderComponent", {}}}),
                         thing("Drink", {160, 1, 0}, {1, 1, 1}, Body::Fixed, {{"SpeedBoostComponent", {{"speed", 2}, {"seconds", 1}, {"back", 1}}}}),
                         thing("Barrel", {180, .5f, 0}, {1, 1, 1}, Body::Fixed, {{"ExplosionComponent", {{"channel", 9}}}, {"CameraShakeComponent", {{"channel", 9}}}}),
                         thing("Ball", {182, .3f, 0}, {.5f, .5f, .5f}, Body::Dynamic),
                         thing("Sheep", {0, 1, -60}, {1, 1, 1}, Body::None, {{"WanderComponent", {{"wait", 0}, {"speed", 5}}}}),
                         thing("Clock", {}, {1, 1, 1}, Body::None, {{"CountdownTimerComponent", {{"seconds", 3}, {"channel", 10}, {"done", 11}}}}),
                         thing("Rock", {0, -9, 0}, {1, 1, 1}, Body::Fixed), thing("Quarry", {}, {1, 1, 1}, Body::None, {text("SpawnerComponent", {}, "Rock")}),
                         thing("Mine", {190, 1, 0}, {1, 1, 1}, Body::None, {text("SpawnerComponent", {{"every", .5f}, {"wide", 0}, {"deep", 0}}, "Gem")}),
                         thing("Gem", {0, -9, 0}, {.5f, .5f, .5f}, Body::None, {{"CollectibleComponent", {{"channel", 20}, {"need", 9}}}}),
                         thing("Post", {200, 1, 0}, {1, 1, 1}, Body::None, {text("SignComponent", {}, "Hello")})};
            l.objects[1].model = "@bean", l.objects[15].trigger = l.objects[16].trigger = true;
            Physics sim(l);
            Components parts(sim);
            CHECK(parts.running() == 27)
            Character who(sim, {0, 0, 0});
            Vec3 velocity, home{0, 0, 0}, wish, look{0, 0, 1};
            float top = 0;
            bool jump = false;
            auto play = [&](int steps) {
                top = 0;
                for (int i = 0; i < steps; i++) {
                    parts.press(Act::Jump, jump), parts.steer(wish, look);
                    velocity = walk(who, velocity, wish, jump && !i, 1 / 120.f, parts.stride());
                    parts.step(1 / 120.f, &who);
                    parts.settle(who, velocity, home);
                    top = std::max(top, who.feet().y);
                }
            };
            auto go = [&](Vec3 to) { who.place(to), velocity = {}, wish = {}, jump = false, look = {0, 0, 1}; };
            auto health = [&] { return parts.kept("health"); };
            play(2);
            CHECK(parts.hidden().contains(2) && parts.hidden().contains(8) && parts.hidden().contains(6) && parts.hidden().contains(10))
            parts.press(Act::Attack, true), play(90), parts.press(Act::Attack, false);
            CHECK(parts.hidden().contains(4) && parts.kept("score") == 10 && parts.on(6) && !parts.hidden().contains(6))
            play(370);
            CHECK(parts.hidden().contains(2) && parts.hidden().contains(3) && health() == 100) // The bullets are back, and did not hurt the one who fired.
            jump = true, play(25), jump = false, play(5);
            jump = true, play(60);
            CHECK(top > 1.4f && top < 2.1f)
            jump = false, play(120), jump = true, play(90);
            CHECK(std::abs(top - 1) < .1f) // The key stays down: one jump.
            go({0, 0, 20}), play(120), wish = {6.5f, 0, 0}, play(130);
            CHECK(parts.kept("stamina") < 30 && parts.stride().run == parts.stride().speed)
            wish = {}, play(150);
            CHECK(parts.kept("stamina") == 100 && parts.stride().run > 6)
            go({50, 0, 0}), play(100);
            CHECK(health() == 70 && !parts.on(7)) // The turret looks away, and Shoot does not mind.
            go({50, 0, 14}), play(5);
            CHECK(parts.on(7))
            go({80, 0, 5}), play(80);
            CHECK(!parts.hidden().contains(10) && !parts.hidden().contains(11) && sim.position(10).x > 77 && sim.position(10).x < 83)
            go({100, 0, 0}), play(5), parts.press(Act::Use, true), play(60);
            CHECK(sim.position(12).y > .9f && std::abs(sim.position(12).z - 1.6f) < .2f)
            look = {1, 0, 0}, play(60);
            CHECK(std::abs(sim.position(12).x - 101.6f) < .2f)
            parts.press(Act::Attack, true), play(1), parts.press(Act::Attack, false), parts.press(Act::Use, false), play(60);
            CHECK(sim.position(12).x > 103)
            sim.pose(12, {{100, -30, 0}, {0, 0, 0, 1}, {}, {}}), play(2);
            CHECK(near(sim.position(12), {100, .26f, 1.5f}, .1f))
            go({120, .1f, -5}), play(120);
            CHECK(std::abs(who.feet().z + 3) < .3f && sim.position(14).z > -1)
            go({140, 0, 0}), wish = {0, 0, .5f}, play(120);
            CHECK(who.feet().y > 2 && who.feet().y < 2.8f)
            const float high = who.feet().y;
            wish = {}, play(60);
            CHECK(std::abs(who.feet().y - high) < .1f)
            wish = {0, 0, -.1f}, play(60);
            CHECK(who.feet().y < high - 1)
            go({160, 0, 0}), play(10);
            CHECK(parts.stride().speed == 6.4f && parts.hidden().contains(16))
            go({165, 0, 0}), play(130);
            CHECK(parts.stride().speed == 3.2f && parts.hidden().contains(16))
            play(120);
            CHECK(!parts.hidden().contains(16))
            go({180, 0, -2}), play(2);
            const auto calm = parts.view(&who, 0, 0, 70)->eye;
            parts.send(9, true), play(3);
            CHECK(parts.hidden().contains(17) && health() < 70 && health() > 30 && sim.velocity(18).x > 3 && velocity.y > 1 && !near(parts.view(&who, 0, 0, 70)->eye - who.feet(), calm - Vec3{180, 0, -2}, .001f))
            const auto from = parts.object(19).transform.position;
            CHECK(length(from - Vec3{0, 1, -60}) < 5.1f && length(from - Vec3{0, 1, -60}) > 0)
            parts.send(10, true), play(130);
            CHECK(parts.kept("time") == 2 && !parts.on(11))
            play(240);
            CHECK(parts.on(11))
            go({200, 0, 0}), play(2);
            CHECK(!parts.controls().empty())
            go({190, 0, 0}), play(200);
            CHECK(parts.kept("taken 20") >= 3) // The same gem, again and again.
            go({210, 0, 0}), play(2);
            CHECK(parts.controls().empty() && parts.running() == 27)
        }
        {
            // Those that hurt, move, trade and show.
            auto text = [](const char* type, std::map<std::string, float> values, const char* words) { return Component{type, std::move(values), "", words}; };
            const Component life{"HealthComponent", {{"who", 1}, {"most", 50}}};
            Level l;
            l.objects = {thing("Floor", {0, -.5f, 0}, {400, 1, 400}, Body::Fixed),
                         thing("Hero", {0, 1, 0}, {1, 1, 1}, Body::None, {{"CharacterMovementComponent", {}}, {"HealthComponent", {{"shield", 20}, {"armor", 50}, {"after", 1}}}, text("WeaponComponent", {{"every", .1f}, {"magazine", 3}, {"spare", 2}, {"reload", .2f}, {"kick", 2}, {"damage", 20}}, ""), {"DashComponent", {}}, {"JumpAssistComponent", {}}, {"ClimbingComponent", {}}, {"WallRunComponent", {}}, {"KnockbackComponent", {}}}),
                         thing("Foe", {0, 1, 10}, {1, 2, 1}, Body::Fixed, {{"HealthComponent", {{"who", 1}, {"most", 90}, {"points", 30}, {"channel", 5}}, "", "xp"}, text("LootDropComponent", {{"count", 2}}, "Loot"), {"HitFlashComponent", {}}}),
                         thing("Loot", {0, -9, 0}, {.3f, .3f, .3f}, Body::None, {text("PickupComponent", {{"amount", 5}, {"most", 8}}, "coins")}),
                         thing("Loot", {0, -9, 0}, {.3f, .3f, .3f}, Body::Dynamic, {{"LifetimeComponent", {{"seconds", 1}}}}),
                         thing("Rules", {}, {1, 1, 1}, Body::None, {{"ExperienceComponent", {{"first", 20}}}, {"DamageNumberComponent", {}}, text("InventoryComponent", {{"open", 1}}, "coins, sword"), text("MinimapComponent", {}, "Foe, Loot"), {"CameraZoomComponent", {}}, {"LockOnCameraComponent", {}}}),
                         thing("Shop", {30, 1, 2}, {1, 1, 1}, Body::Fixed, {text("TradeComponent", {{"times", 1}, {"channel", 6}}, "coins 5 = sword 1, fame 2.5"), {"HighlightComponent", {}}, text("WorldMarkerComponent", {}, "Shop")}),
                         thing("Block", {60, .75f, 3}, {6, 1.5f, 2}, Body::Fixed),
                         thing("Wall", {80.8f, 5, 20}, {.5f, 10, 60}, Body::Fixed),
                         thing("Hook", {100, 6, 10}, {.5f, .5f, .5f}, Body::None, {{"GrappleComponent", {}}}),
                         thing("Pool", {120, 2, 0}, {10, 4, 10}, Body::Fixed, {{"WaterVolumeComponent", {}}}),
                         thing("Raft", {123, 1, 0}, {1, .5f, 1}, Body::Dynamic),
                         thing("Moon", {140, 5, 0}, {6, 10, 6}, Body::Fixed, {{"GravityZoneComponent", {{"times", .1f}}}}),
                         thing("Stone", {142, 8, 0}, {.5f, .5f, .5f}, Body::Dynamic),
                         thing("Craft", {150, 1.5f, 20}, {1, .4f, 1}, Body::Dynamic, {{"HoverComponent", {}}}),
                         thing("Stop", {0, 5, -40}, {1, 1, 1}, Body::None), thing("Stop", {10, 5, -40}, {1, 1, 1}, Body::None), thing("Stop", {10, 5, -30}, {1, 1, 1}, Body::None),
                         thing("Cart", {0, 5, -40}, {1, 1, 1}, Body::None, {text("SplineFollowerComponent", {{"speed", 10}, {"loop", 0}}, "Stop")}),
                         thing("Fire", {170, .5f, 0}, {2, 1, 2}, Body::Fixed, {{"StatusEffectComponent", {{"damage", 20}, {"speed", .5f}, {"seconds", 2}}}}),
                         thing("Hunter", {-30, 1, 8}, {1, 2, 1}, Body::Fixed, {{"EnemyAIComponent", {{"radius", 0}, {"channel", 7}, {"angle", 360}}}, life}),
                         thing("Hare", {-60, .5f, 3}, {.5f, .5f, .5f}, Body::None, {{"FleeComponent", {}}}),
                         thing("Bird", {-90, 9, 0}, {.3f, .3f, .3f}, Body::None, {{"FlockingComponent", {}}}), thing("Bird", {-92, 9, 1}, {.3f, .3f, .3f}, Body::None, {{"FlockingComponent", {}}}), thing("Bird", {-91, 10, 2}, {.3f, .3f, .3f}, Body::None, {{"FlockingComponent", {}}}),
                         thing("Lamp", {}, {1, 1, 1}, Body::None, {{"TintComponent", {{"channel", 5}, {"seconds", .1f}}}}),
                         thing("Dummy", {-120, 1, 1.5f}, {1, 2, 1}, Body::Fixed, {life}),
                         thing("Gate", {-120, 1, 60}, {1, 2, 1}, Body::Fixed, {text("TradeComponent", {{"channel", 8}}, "sword 1 =")})};
            l.objects[1].model = "@bean", l.objects[10].trigger = l.objects[12].trigger = l.objects[19].trigger = true;
            Physics sim(l);
            Components parts(sim);
            CHECK(parts.running() == 37)
            Character who(sim, {0, 0, 0});
            Vec3 velocity, home{0, 0, 0}, wish, look{0, 0, 1};
            float top = 0, yaw = 0, pitch = 0;
            std::set<Act> keys;
            bool jump = false;
            auto play = [&](int steps) {
                top = 0;
                for (int i = 0; i < steps; i++) {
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
            };
            auto press = [&](Act act, int steps) { keys.insert(act), play(steps), keys.erase(act); };
            auto go = [&](Vec3 to) { who.place(to), velocity = {}, wish = {}, look = {0, 0, 1}; };
            auto kept = [&](const char* name) { return parts.kept(name); };
            auto shows = [&](const std::string& words) {
                (void)parts.view(&who, yawOf(look), std::asin(look.y), 70);
                auto all = parts.controls();
                return std::any_of(all.begin(), all.end(), [&](auto& c) { return c.second->settings.text.find(words) != words.npos; });
            };
            play(2);
            CHECK(kept("ammo") == 3 && kept("spare") == 2 && kept("shield") == 20 && parts.hidden().contains(3) && parts.hidden().contains(4))
            press(Act::Attack, 30);
            CHECK(kept("ammo") == 0 && pitch > .1f && shows("20") && parts.tints().contains(2) && !parts.hidden().contains(2))
            play(30);
            CHECK(kept("ammo") == 2 && kept("spare") == 0)
            press(Act::Attack, 30), play(30);
            CHECK(kept("ammo") == 0 && parts.hidden().contains(2) && parts.on(5) && kept("level") == 2 && kept("xp") == 10 && kept("points") == 1 && kept("next") == 30)
            CHECK(!parts.hidden().contains(3) && parts.tints().contains(25))
            play(120);
            CHECK(parts.hidden().contains(4) && !parts.hidden().contains(3))
            go({0, 0, 10}), play(5);
            CHECK(kept("coins") == 5 && parts.hidden().contains(3) && shows("coins   {coins}"))
            go({30, 0, 0}), play(3), press(Act::Use, 3), play(3);
            CHECK(kept("coins") == 0 && kept("sword") == 1 && kept("fame") == 2.5f && parts.on(6) && !parts.tints().empty())
            play(70);
            CHECK(!parts.on(6))
            // The shield goes first, then half of the rest because of the armor. A dash keeps the player safe.
            go({35, 0, 40}), play(1), parts.hurt(player, 40, {35, 1, 41}), play(2);
            CHECK(kept("shield") == 0 && kept("health") == 90)
            play(60);
            CHECK(who.feet().z < 39.5f) // Knocked back.
            play(330);
            CHECK(kept("shield") == 20)
            go({35, 0, 40}), play(1), wish = {3.2f, 0, 0}, keys.insert(Act::Dash), play(2), parts.hurt(player, 40, {}), play(24), keys.clear();
            CHECK(kept("shield") == 20 && kept("health") == 90 && who.feet().x > 37.5f)
            // Onto the block, which is higher than a jump.
            go({60, 0, 1}), play(5), wish = {0, 0, 3.2f}, keys.insert(Act::Jump), jump = true, play(100), jump = false, keys.clear();
            CHECK(std::abs(who.feet().y - 1.5f) < .1f && who.feet().z > 2)
            // Along the wall without falling, and then off it.
            go({80.1f, 3, 0}), wish = {0, 0, 6.5f}, play(100);
            CHECK(who.feet().y > 2.2f && who.feet().z > 3)
            press(Act::Jump, 20);
            CHECK(who.feet().x < 79.5f && top > 2.8f)
            go({90, 1.5f, 0}), play(40), press(Act::Jump, 60); // The key goes down before the ground.
            go({100, 0, 0}), look = unit(Vec3{0, 5.1f, 10}), play(3), press(Act::Use, 3), play(120);
            CHECK(top > 5)
            go({120, 1, 0}), play(480);
            CHECK(std::abs(who.feet().y - 2.7f) < .25f && std::abs(sim.position(11).y - 4) < .35f) // Both swim.
            CHECK(sim.position(13).y > 0 && std::abs(sim.position(14).y - 1.2f) < .1f)
            CHECK(near(parts.position(18), {10, 5, -30}, .01f))
            go({140, 0, 0}), play(3);
            CHECK(std::abs(parts.stride().gravity - 1.8f) < .01f)
            go({170, 0, 0}), play(270);
            CHECK(kept("shield") == 0 && kept("health") < 90 && std::abs(parts.stride().speed - 1.6f) < .01f)
            go({175, 0, 0}), play(300);
            const float before = kept("health");
            play(60);
            CHECK(kept("health") == before && std::abs(parts.stride().speed - 3.2f) < .01f)
            go({-30, 0, 0}), play(500);
            CHECK(parts.on(7) && length(flat(parts.position(20) - who.feet())) < 2.2f && kept("health") < before)
            go({-60, 0, 0}), play(240);
            CHECK(!parts.hidden().contains(21) && length(parts.position(21) - Vec3{-60, .5f, 0}) > 6)
            play(1300);
            CHECK(!parts.on(7) && length(parts.position(20) - Vec3{-30, 1, 8}) < 1) // Home again.
            for (int i : {22, 23, 24})
                CHECK(length(parts.position(i) - Vec3{-91, 9, 1}) < 16 && length(parts.position(i) - Vec3{-91, 9, 1}) > .01f)
            go({-120, 0, -12}), play(1);
            press(Act::Aim, 20);
            CHECK(parts.view(&who, 0, 0, 70)->fov < 36 && shows("( + )"))
            go({-120, 0, 58}), play(2), press(Act::Use, 2), play(100);
            CHECK(kept("sword") == 0 && parts.on(8) && parts.running() == 37)
        }
        {
            auto at = [&](size_t i) { return thing("Post", {float(i) * 2 - 2, 1, 2}, {.5f, 2, .5f}, Body::Fixed, {{"HealthComponent", {{"who", 1}, {"most", 100}}}}); };
            Level l;
            l.objects = {thing("Floor", {0, -.5f, 0}, {50, 1, 50}, Body::Fixed), at(0), at(1), at(2), thing("Fists", {}, {1, 1, 1}, Body::None, {{"MeleeComboComponent", {{"every", .1f}, {"angle", 60}}}}),
                         thing("Song", {}, {1, 1, 1}, Body::None, {{"MusicManagerComponent", {{"channel", 3}, {"seconds", .5f}}}}), thing("Boots", {}, {1, 1, 1}, Body::None, {{"FootstepAudioComponent", {}}})};
            l.objects[5].sound.file = l.objects[6].sound.file = "a.wav", l.objects[5].sound.loop = true;
            Physics sim(l);
            Components parts(sim);
            Character who(sim, {0, 0, .5f});
            for (int i = 0; i < 120; i++) // Four hits, of which the third counts twice: 125.
                parts.press(Act::Attack, i % 20 > 9 && i < 90), parts.steer({}, {0, 0, 1}), parts.step(1 / 120.f, &who);
            CHECK(!parts.hidden().contains(1) && parts.hidden().contains(2) && !parts.hidden().contains(3))
            parts.sounds(), parts.send(3, true);
            int steps = 0;
            float song = 0;
            Vec3 velocity;
            for (int i = 0; i < 120; i++) { // About 3 meters in a second.
                velocity = walk(who, velocity, {0, 0, -3.2f}, false, 1 / 120.f);
                parts.step(1 / 120.f, &who);
                for (auto& s : parts.sounds())
                    s.object == 5 ? void(song = s.keep ? s.volume : -1) : void(steps++);
            }
            CHECK(song == 1 && steps >= 1 && steps <= 2 && parts.running() == 6)
        }
        std::cout << "Components passed\n";
        {
            // Sounds: files, where they come from, what starts them, and levels.
            namespace fs = std::filesystem;
            auto wav = [](const char* name, int channels, int rate, int bits, int frames, auto value) {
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
                std::ofstream(name, std::ios::binary) << d;
                return d;
            };
            auto flat = [](int, int) { return .5; };
            auto whole = wav("tone.wav", 1, 44100, 16, 44100, flat);
            CHECK(loadSound("tone.wav").samples.size() == 88200 && std::abs(loadSound("tone.wav").samples[999] - 16384) < 3)
            for (int bits : {8, 24, 32}) {
                wav("other.wav", 2, 22050, bits, 1000, [](int, int c) { return c ? -.25 : .5; });
                auto clip = loadSound("other.wav");
                CHECK(clip.samples.size() == 4000 && std::abs(clip.samples[2000] - 16384) < 200 && std::abs(clip.samples[2001] + 8192) < 200)
            }
            { // Half the rate: a tone of 5 kHz keeps its strength also between the samples of the file.
                wav("other.wav", 1, 22050, 16, 2205, [](int i, int) { return .5 * std::sin(i * 2 * 3.14159265 * 5000 / 22050); });
                auto clip = loadSound("other.wav");
                double power[2]{};
                for (size_t i = 100; i + 100 < clip.samples.size() / 2; i++)
                    power[i % 2] += double(clip.samples[i * 2]) * clip.samples[i * 2];
                CHECK(std::sqrt(power[1] / power[0]) > .9) // Straight lines: .76.
            }
            for (auto bad : {std::string(), std::string("RIFF"), whole.substr(0, 30), whole.substr(0, 44), "x" + whole}) {
                std::ofstream("bad.wav", std::ios::binary) << bad;
                CHECK(rejects([] { loadSound("bad.wav"); }))
            }
            std::ofstream("bad.wav", std::ios::binary) << whole.substr(0, 1044); // Cut short: plays what is there.
            CHECK(loadSound("bad.wav").samples.size() == 1000)

            Level l;
            l.objects = {thing("Floor", {0, -.5f, 0}, {40, 1, 40}, Body::Fixed, {}), thing("Radio", {10, 1, 0}, {1, 1, 1}, Body::None, {}),
                         thing("Ball", {-5, 3, 0}, {1, 1, 1}, Body::Dynamic, {}), thing("Plate", {-5, .1f, 6}, {2, .2f, 2}, Body::Fixed, {{"Switch", {{"channel", 7}}}}),
                         thing("Bell", {0, 1, 0}, {1, 1, 1}, Body::None, {})};
            for (auto& o : l.objects)
                o.sound.file = "tone.wav";
            l.objects[0].sound.file.clear();
            l.objects[1].sound.loop = true;
            l.objects[2].sound.start = SoundSource::Start::Touch;
            l.objects[3].sound.file.clear();
            l.objects[4].sound = {"tone.wav", SoundSource::Start::Channel, true, 7, .5f, 0};
            struct Ears {
                float left = 0, right = 0;
            };
            { // Long music does not hold up the level. It begins when it is there.
                wav("long.wav", 2, 44100, 16, 44100 * 60, [](int, int) { return .5; });
                Level tune;
                tune.objects = {thing("Music", {}, {1, 1, 1}, Body::None, {})};
                tune.objects[0].sound = {"long.wav", SoundSource::Start::Play, true, 1, 1, 0};
                Physics sim(tune);
                Components parts(tune, sim);
                const auto began = std::chrono::steady_clock::now();
                Sounds sounds(tune, false);
                const std::chrono::duration<double, std::milli> wait = std::chrono::steady_clock::now() - began;
                std::vector<float> out(1470);
                bool heard = false;
                for (int i = 0; i < 1000 && !heard; i++) {
                    sounds.update(parts, sim.matrices(), {});
                    std::fill(out.begin(), out.end(), 0.f), sounds.mix(out.data(), 735);
                    heard = out[1000] > .3f;
                    std::this_thread::sleep_for(std::chrono::milliseconds(5));
                }
                std::cout << "A minute of music held up the start for " << wait.count() << " ms\n";
                CHECK(heard && sounds.playing() == 1 && wait.count() < 100)
                std::ofstream("long.wav", std::ios::binary) << std::string(2'000'000, 'x'); // Not a sound: the level goes on without it.
                Sounds broken(tune, false);
                for (int i = 0; i < 1000 && broken.playing(); i++)
                    broken.update(parts, sim.matrices(), {}), std::this_thread::sleep_for(std::chrono::milliseconds(5));
                CHECK(broken.playing() == 0)
                fs::remove("long.wav");
            }
            { // Long music that ends, at another rate, and a second sound of the same object. All of the music comes, one time.
                wav("song.wav", 1, 22050, 16, 22050 * 30, [](int, int) { return .5; }), wav("knock.wav", 1, 44100, 16, 4410, [](int, int) { return .2; });
                Level tune;
                tune.objects = {thing("Music", {}, {1, 1, 1}, Body::None, {{"ExtraSound", {{"start", 2}, {"channel", 9}, {"reach", 0}}, "knock.wav"}})};
                tune.objects[0].sound = {"song.wav", SoundSource::Start::Play, false, 1, 1, 0};
                Physics sim(tune);
                Components parts(tune, sim);
                Sounds sounds(tune, false);
                std::vector<float> out(8820);
                size_t loud = 0, both = 0;
                parts.step(1 / 60.f), sounds.update(parts, sim.matrices(), {});
                CHECK(sounds.playing() == 1)
                for (int i = 0; i < 20000 && sounds.playing(); i++) {
                    if (loud > 44100 * 10 && !both)
                        parts.send(9, true), parts.step(1 / 60.f), sounds.update(parts, sim.matrices(), {});
                    std::fill(out.begin(), out.end(), 0.f), sounds.mix(out.data(), 4410);
                    size_t some = 0;
                    for (size_t k = 0; k < out.size(); k += 2)
                        some += out[k] > .3f, both += out[k] > .6f;
                    loud += some;
                    if (some < 4000)
                        std::this_thread::sleep_for(std::chrono::milliseconds(1)); // The reader is behind: this goes much faster than time.
                }
                std::cout << "Music of 30 s played for " << double(loud) / 44100 << " s, with the other sound for " << double(both) / 44100 << " s\n";
                CHECK(std::abs(double(loud) / 44100 - 30) < .2 && std::abs(double(both) / 44100 - .1) < .02 && sounds.playing() == 0)
                fs::remove("song.wav"), fs::remove("knock.wav");
            }
            { // Pitch: twice as fast is over in half the time, and at a third of the way between two samples it has a third of their step.
                wav("ramp.wav", 1, 44100, 16, 44100, [](int i, int) { return i / 44100. * .9; });
                Level l;
                l.objects = {thing("Ramp", {}, {1, 1, 1}, Body::None, {})};
                l.objects[0].sound = {"ramp.wav", SoundSource::Start::Script, false, 1, 1, 0};
                Physics sim(l);
                Components parts(l, sim);
                auto after = [&](Sounds& s, int frames) {
                    std::vector<float> out(size_t(frames) * 2);
                    s.mix(out.data(), frames);
                    return out[size_t(frames) * 2 - 2];
                };
                Sounds sounds(l, false);
                sounds.update(parts, sim.matrices(), {});
                for (float pitch : {.5f, 1.f, 1.5f}) {
                    sounds.play(0, 1, 0, pitch);
                    CHECK(std::abs(after(sounds, 22050) - pitch * .45f) < .001f && sounds.playing() == 1)
                    after(sounds, int(22050 * (2 / pitch - 1)) + 2);
                    CHECK(sounds.playing() == 0)
                }
                parts.play(0, 1, 0, 1), parts.loudness(0, 1, 2); // A script changes the pitch of a sound that plays, and its loudness alone.
                sounds.update(parts, sim.matrices(), {});
                parts.loudness(0, 1);
                sounds.update(parts, sim.matrices(), {});
                CHECK(std::abs(after(sounds, 11025) - .45f) < .001f)
                l.objects[0].sound.vary = .2f;
                std::set<float> heights;
                for (int i = 0; i < 20; i++) {
                    Sounds again(l, false);
                    again.update(parts, sim.matrices(), {});
                    for (int k = 0; k <= i; k++)
                        again.play(0), after(again, 60000);
                    again.play(0);
                    heights.insert(after(again, 22050));
                }
                CHECK(heights.size() > 15 && *heights.begin() > .359f && *heights.rbegin() < .541f && *heights.rbegin() - *heights.begin() > .08f)
                fs::remove("ramp.wav");
            }
            Camera ear;
            ear.eye = {0, 1, 0}, ear.target = {0, 1, 1};
            auto hear = [&](Sounds& s) { // The second block: the first one fades to the new place.
                std::vector<float> out(1470);
                s.mix(out.data(), 735);
                std::fill(out.begin(), out.end(), 0.f);
                s.mix(out.data(), 735);
                return Ears{std::abs(out[1000]), std::abs(out[1001])};
            };
            {
                Physics sim(l);
                Components parts(l, sim);
                Sounds sounds(l, false);
                sounds.update(parts, sim.matrices(), ear);
                CHECK(sounds.playing() == 1)
                auto side = hear(sounds); // 10 m to the right, of 20.
                CHECK(side.right > .1f && side.left < .001f)
                ear.target = {1, 1, 0}; // Now it is ahead.
                sounds.update(parts, sim.matrices(), ear);
                auto ahead = hear(sounds);
                CHECK(std::abs(ahead.left - ahead.right) < .001f && std::abs(ahead.left - .125f) < .003f)
                ear.eye.x = 5;
                sounds.update(parts, sim.matrices(), ear);
                CHECK(hear(sounds).left > ahead.left * 2)
                ear.eye.x = -11;
                sounds.update(parts, sim.matrices(), ear);
                CHECK(hear(sounds).left == 0 && sounds.playing() == 1)
                ear.eye.x = 5;
                sounds.update(parts, sim.matrices(), ear, true);
                CHECK(hear(sounds).left == 0 && sounds.playing() == 1) // Paused.
                sounds.update(parts, sim.matrices(), ear);
                CHECK(hear(sounds).left > .1f)
            }
            { // A knock in a hall is there for 2 s, and 60 dB softer then. Outside there is nothing after it.
                wav("knock-once.wav", 1, 44100, 16, 2205, [](int i, int) { return i * 7919 % 101 / 50. - 1; });
                auto level = [&](float ear, double from) { // How loud it is then, for 50 ms.
                    Level l;
                    l.objects = {thing("Hall", {0, 2, 0}, {10, 6, 10}, Body::None, {{"Echo", {{"seconds", 2}, {"strength", 1}}}}), thing("Knock", {ear + 1, 1, 0}, {1, 1, 1}, Body::None, {})};
                    l.objects[1].sound.file = "knock-once.wav";
                    Physics sim(l);
                    Components parts(l, sim);
                    Sounds sounds(l, false);
                    Camera at;
                    at.eye = {ear, 1, 0}, at.target = {ear, 1, 1};
                    double sum = 0;
                    for (int block = 0; block < int((from + .05) * 60); block++) {
                        sounds.update(parts, sim.matrices(), at);
                        std::vector<float> out(735 * 2);
                        sounds.mix(out.data(), 735);
                        if (block >= int(from * 60))
                            for (float v : out)
                                sum += double(v) * v;
                    }
                    return std::sqrt(sum / (3 * 735 * 2));
                };
                const double early = level(0, .2), late = level(0, 1.2), end = level(0, 2.2);
                std::cout << "Echo of a knock: " << early << ", " << late << " after 1 s and " << end << " after 2 s\n";
                CHECK(early > .005 && late < early / 15 && late > early / 80 && end < early / 300 && level(20, .2) == 0)
                std::filesystem::remove("knock-once.wav");
            }
            { // A wall between the ear and the radio. The other sound has no reach, so it stays.
                Level room;
                room.objects = {thing("Wall", {5, 1, 0}, {.5f, 40, 40}, Body::Fixed, {}), thing("Radio", {10, 1, 0}, {1, 1, 1}, Body::None, {}), thing("Rule", {}, {1, 1, 1}, Body::None, {{"Muffle", {{"through", .25f}}}})};
                wav("buzz.wav", 1, 44100, 16, 44100, [](int i, int) { return i / 4 % 2 ? .5 : -.5; }); // 5.5 kHz.
                auto loudest = [&](bool rule, bool wall, const char* file, float edge = 0) { // edge: how far the wall goes past the way on one side. 0: far.
                    auto l = room;
                    if (edge)
                        l.objects[0].transform.position.z = edge - 20;
                    l.objects[1].sound.file = file, l.objects[1].sound.loop = true;
                    if (!rule)
                        l.objects[2].components.clear();
                    if (!wall)
                        l.objects[0].body = Body::Dynamic;
                    Physics sim(l);
                    Components parts(l, sim);
                    Sounds sounds(l, false);
                    ear.eye = {0, 1, 0}, ear.target = {1, 1, 0};
                    parts.step(1 / 120.f), sounds.update(parts, sim.matrices(), ear);
                    std::vector<float> out(1470);
                    sounds.mix(out.data(), 735), std::fill(out.begin(), out.end(), 0.f), sounds.mix(out.data(), 735);
                    return *std::max_element(out.begin() + 700, out.end());
                };
                const float free = loudest(false, true, "tone.wav"), dull = loudest(true, true, "tone.wav");
                CHECK(std::abs(dull - free / 4) < .003f && std::abs(loudest(true, false, "tone.wav") - free) < .003f)
                CHECK(loudest(true, true, "buzz.wav") < loudest(false, true, "buzz.wav") / 12) // Treble loses more.
                const float end = loudest(true, true, "tone.wav", .1f), near1 = loudest(true, true, "tone.wav", .9f), near2 = loudest(true, true, "tone.wav", 2.1f), past = loudest(true, true, "tone.wav", -.1f);
                std::cout << "sound free/at an end/.9 m/2.1 m/past it/behind the wall " << free << " " << end << " " << near1 << " " << near2 << " " << past << " " << dull << "\n";
                CHECK(end > free * .85f && end < free - .003f && std::abs(near1 - end) < .003f && near2 < near1 - .05f * free && near2 > dull + .05f * free && std::abs(past - free) < .003f) // Around its end.
                fs::remove("buzz.wav");
            }
            {
                Physics sim(l);
                Components parts(l, sim);
                int first = -1;
                float force = 0;
                parts.sounds();
                for (int i = 0; i < 360; i++) {
                    parts.step(1 / 120.f);
                    for (auto& e : parts.sounds())
                        if (e.object == 2 && first < 0)
                            first = i, force = e.volume;
                }
                CHECK(first > 60 && first < 100 && force == 1) // Falls 2.5 m: 7 m/s.
                sim.impulse(2, {0, 1.6f * l.objects[2].mass, 0}); // A small hop makes a softer sound.
                force = 0;
                for (int i = 0; i < 120; i++) {
                    parts.step(1 / 120.f);
                    for (auto& e : parts.sounds())
                        force = std::max(force, e.volume);
                }
                CHECK(force > .15f && force < .5f)
                Sounds sounds(l, false);
                Character walker(sim, {-5, .3f, 6});
                std::string story;
                for (int i = 0; i < 60; i++) {
                    walker.move({0, -1, 0}, 1 / 120.f);
                    parts.step(1 / 120.f, &walker);
                    for (auto& e : parts.sounds())
                        story += std::to_string(e.object) + (e.volume > 0 ? "+ " : "- "), sounds.play(e.object, e.volume);
                    if (i == 30) {
                        CHECK(sounds.playing() == 1 && std::abs(hear(sounds).left - .25f) < .005f)
                        walker.place({20, .3f, 0});
                    }
                }
                hear(sounds);
                CHECK(story == "4+ 4- " && sounds.playing() == 0)
                parts.play(1);
                CHECK(parts.sounds().size() == 1 && rejects([&] { parts.play(0); }))
            }
            { // Many loud sounds stay below the limit, and a missing file leaves only that sound out.
                Level many;
                for (int i = 0; i < 8; i++)
                    many.objects.push_back(thing("Loud", {}, {1, 1, 1}, Body::None, {})), many.objects.back().sound = {"tone.wav", {}, false, 1, 1, 0};
                many.objects[0].sound.file = "missing.wav";
                Physics sim(many);
                Components parts(many, sim);
                Sounds sounds(many, false);
                sounds.update(parts, sim.matrices(), ear);
                CHECK(sounds.playing() == 7 && hear(sounds).left < 1)
                std::vector<float> out(88200);
                sounds.mix(out.data(), 44100);
                CHECK(sounds.playing() == 0) // Each played once.
                sounds.play(1, 1), hear(sounds), hear(sounds);
                const float one = hear(sounds).left;
                sounds.play(1, 1);
                CHECK(sounds.playing() == 2) // The first one goes on to its end.
                hear(sounds);
                CHECK(hear(sounds).left > one * 1.2f)
                for (int i = 0; i < 9; i++)
                    sounds.play(1, 1), hear(sounds), hear(sounds);
                CHECK(sounds.playing() == 4)
                sounds.play(1, 0), hear(sounds);
                CHECK(sounds.playing() == 0)
                parts.play(2), sounds.leave({2}, parts); // An object that goes in the step in which it plays.
                CHECK(sounds.playing() == 1 && hear(sounds).left > .01f)
                sounds.play(2, 1);
                CHECK(sounds.playing() == 1) // What gets its number has no sound of it.
                sounds.mix(out.data(), 44100);
                CHECK(sounds.playing() == 0)
            }
            fs::create_directories("sound-test/a");
            fs::copy_file("tone.wav", "sound-test/a/tone.wav", fs::copy_options::overwrite_existing);
            l.objects[1].sound.file = l.objects[2].sound.file = l.objects[4].sound.file = "sound-test/a/tone.wav";
            l.save("sound-test/s.level");
            auto back = Level::load("sound-test/s.level");
            CHECK(back.objects[4].sound.start == SoundSource::Start::Channel && back.objects[4].sound.loop && back.objects[4].sound.channel == 7 &&
                  back.objects[4].sound.volume == .5f && back.objects[4].sound.reach == 0 && back.objects[0].sound == SoundSource{})
            CHECK(fs::path(back.objects[1].sound.file).lexically_normal() == fs::absolute("sound-test/a/tone.wav").lexically_normal())
            CHECK(assetDependencies("sound-test/s.level").size() == 1 && assetFolder("x.WAV") == "Audio")
            moveAsset("sound-test/a/tone.wav", "sound-test/moved.wav"); // Found again by its ID.
            back = Level::load("sound-test/s.level");
            CHECK(fs::exists(back.objects[2].sound.file))
            savePrefab(back, 2, "sound-test/p.prefab");
            CHECK(loadPrefab("sound-test/p.prefab")[0].sound == back.objects[2].sound)
            CHECK(packLevel(back, "sound-test/game") == 1 && Level::load("sound-test/game/game.level").objects[4].sound.file.find("game") != std::string::npos)
            std::ofstream("sound-test/s.level", std::ios::app) << "SOUNDS 1\n9 \"x.wav\" 0 0 1 1 1\n";
            CHECK(rejects([] { Level::load("sound-test/s.level"); }))
            l.objects[1].sound.volume = NAN;
            CHECK(rejects([&] { l.validate(); }))
            fs::remove_all("sound-test");
            for (auto f : {"tone.wav", "other.wav", "bad.wav"})
                fs::remove(f);
            for (auto f : {"hum.wav", "knock.wav"}) // The samples in the engine.
                CHECK(loadSound(assets / f).samples.size() > 10000)
            // Compressed files: four notes in 2 s, the right side half as loud. On another thread, as in a job.
            for (auto file : {assets / "chime.mp3", assets / "../tests/chime.m4a", assets / "../tests/chime.flac", assets / "../tests/chime.ogg"}) {
                auto clip = std::async(std::launch::async, [&] { return loadSound(file); }).get();
                double left = 0, right = 0;
                for (size_t i = 0; i < clip.samples.size(); i += 2)
                    left += std::abs(clip.samples[i]), right += std::abs(clip.samples[i + 1]);
                CHECK(std::abs(double(clip.samples.size()) / 88200 - 2) < .1 && left / double(clip.samples.size()) > 300 && std::abs(right / left - .5) < .03)
            }
            { // Our own decoder against the sound without loss.
                const auto a = loadSound(assets / "../tests/chime.flac"), b = loadSound(assets / "../tests/chime.ogg");
                double off = 0, all = 0;
                for (size_t i = 0; i < std::min(a.samples.size(), b.samples.size()); i++)
                    off += std::pow(double(a.samples[i]) - b.samples[i], 2), all += std::pow(double(a.samples[i]), 2);
                std::cout << "Vorbis: part of the sound that differs " << off / all << ", lengths " << a.samples.size() << " " << b.samples.size() << "\n";
                CHECK(off < all * .01 && a.samples.size() == b.samples.size())
                std::ifstream in(assets / "../tests/chime.ogg", std::ios::binary);
                const std::string whole{std::istreambuf_iterator<char>(in), {}};
                for (size_t i = 1; i < 60; i++) { // A broken file gives an error or a sound, and nothing worse.
                    auto bad = whole.substr(0, i % 2 ? whole.size() : whole.size() * i / 60);
                    for (size_t k = i * 37; k < bad.size(); k += 997)
                        bad[k] = char(bad[k] ^ char(1 << i % 8));
                    std::ofstream("bad.ogg", std::ios::binary) << bad;
                    try {
                        loadSound("bad.ogg");
                    } catch (const std::runtime_error&) {
                    }
                }
                fs::remove("bad.ogg");
            }
            for (auto f : {"noise.mp3", "noise.flac", "empty.m4a", "noise.ogg"}) {
                std::ofstream(f, std::ios::binary) << (f[0] == 'e' ? "" : "This is a text.");
                CHECK(rejects([&] { loadSound(f); }))
                fs::remove(f);
            }
            CHECK(rejects([] { loadSound("missing.mp3"); }))
            std::cout << "Sounds passed\n";
        }
    }
    {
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
        auto file = std::filesystem::temp_directory_path() / "engine-controls-test.txt";
        auto write = [&](const char* s) { std::ofstream(file) << s; };
        write("jump Enter\n"), a.load(file), a.set(Button::Enter, 1), a.set(Button::Space, 1), a.update();
        CHECK(a.pressed("jump") && a.label("jump") == "Enter" && a.label("steer") == "D")
        for (auto bad : {"jump Banana\n", "jump\n", "jump Enter:2\n", "jump Enter:x\n", "jump Enter:\n", "jump Enter:nan\n",
                         "fly Space\n", "jump Space\njump Enter\n", "jump None\n"}) {
            write(bad);
            bool refused = false;
            try {
                a.load(file);
            } catch (const std::runtime_error&) {
                refused = true;
            }
            CHECK(refused && a.label("jump") == "Enter")
        }
        // A player's own keys, saved and read again. The stick stays.
        a.bind("steer", -1, Button::J), a.bind("steer", 1, Button::L), a.bind("jump", 1, Button::PadX);
        write(a.text().c_str());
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
        for (auto bad : {Button::None, Button::PadLeftX}) {
            bool refused = false;
            try {
                b.bind("jump", 1, bad);
            } catch (const std::invalid_argument&) {
                refused = true;
            }
            CHECK(refused)
        }
        std::filesystem::remove(file);
        a.load(file); // No file is fine.
        std::cout << "Input actions passed\n";
    }
    {
        Terrain t(32, 64);
        CHECK(t.height(3, -7) == 0 && t.mesh().size() == 32 * 32 * 6)
        t.apply({.x = 10, .z = 4, .radius = 8, .amount = 5});
        CHECK(std::abs(t.height(10, 4) - 5) < 1e-4f && t.height(-10, 4) == 0 && t.height(19, 4) == 0)
        t.apply({.kind = Terrain::Brush::Kind::Flatten, .x = 10, .z = 4, .radius = 3, .amount = 1, .height = 2});
        CHECK(std::abs(t.height(10, 4) - 2) < 1e-4f)
        float before = t.height(10, 6);
        t.apply({.kind = Terrain::Brush::Kind::Smooth, .x = 10, .z = 6, .radius = 6, .amount = 1});
        CHECK(t.height(10, 6) != before)
        for (int i = 0; i < 400; i++) // Weak strokes must also finish.
            t.apply({.kind = Terrain::Brush::Kind::Paint, .x = -20, .z = -20, .radius = 5, .amount = .02f, .layer = 2});
        auto painted = t.weights[size_t(6) * 33 + 6];
        CHECK(painted[2] == 255 && painted[0] == 0 && t.weights[size_t(16) * 33 + 16][0] == 255)
        t.validate();
        t.hills(7, 12, 40), t.paintBySlope(), t.validate();
        auto again = Terrain(32, 64);
        again.hills(7, 12, 40);
        CHECK(again.heights == t.heights && *std::max_element(t.heights.begin(), t.heights.end()) > 4)
        // The ray, the height, the triangles and the physics shape must agree.
        Level world;
        world.lights.clear();
        Object o;
        o.name = "Land", o.model = "@terrain", o.body = Body::Fixed;
        o.transform.position = {5, -3, 2}, o.transform.scale = {1.5f, 2, 1.25f};
        t.layers[1].texture = "missing-ground.ppm", t.blend = .625f, t.layers[1].vary = true;
        o.terrain = std::make_shared<Terrain>(t);
        world.objects = {o};
        {
            Physics physics(world);
            auto mesh = t.mesh();
            for (int i = 0; i < 300; i++) {
                float x = std::fmod(i * 7.313f, 62.f) - 31, z = std::fmod(i * 3.717f, 62.f) - 31, h = t.height(x, z);
                auto ray = t.raycast({x, 100, z}, {0, -1, 0});
                CHECK(ray && std::abs(100 - *ray - h) < 1e-3f)
                auto hit = physics.raycast({5 + x * 1.5f, 60, 2 + z * 1.25f}, {0, -1, 0}, 200);
                CHECK(hit && std::abs(hit->point.y - (h * 2 - 3)) < .03f && hit->normal.y > .2f)
                Vec3 eye{-40, 30, -35}, way{x + 40, h - 30, z + 35};
                auto slanted = t.raycast(eye, way); // Meets the point, or a hill in front of it.
                CHECK(slanted && *slanted < 1.001f)
                CHECK(std::abs(eye.y + way.y * *slanted - t.height(eye.x + way.x * *slanted, eye.z + way.z * *slanted)) < .01f)
            }
            for (size_t i = 0; i < mesh.size(); i += 3) {
                auto a = mesh[i].pos, b = mesh[i + 1].pos, c = mesh[i + 2].pos;
                CHECK(std::abs(t.height((a.x + b.x + c.x) / 3, (a.z + b.z + c.z) / 3) - (a.y + b.y + c.y) / 3) < 1e-3f)
            }
            CHECK(!t.raycast({0, 100, 0}, {0, 1, 0}) && !t.raycast({100, 100, 0}, {0, -1, 0}))
            Character walker(physics, {5, 40, 2});
            for (int i = 0; i < 600; i++)
                walker.move({0, walker.grounded() ? -1.f : -12.f, 0}, 1 / 60.f);
            CHECK(walker.grounded() && std::abs(walker.feet().y - (t.height((walker.feet().x - 5) / 1.5f, (walker.feet().z - 2) / 1.25f) * 2 - 3)) < .3f)
        }
        { // A hole: rays, the drawn ground and a body go through it, and nothing else changes.
            auto cut = t;
            cut.kinds = {{0, 3}}, cut.plants = {{0, 0, 0, 1, 0}, {20, 20, 0, 1, 0}};
            cut.apply({Terrain::Brush::Kind::Hole, 0, 0, 5, 1});
            auto open = world;
            open.objects[0].terrain = std::make_shared<Terrain>(cut);
            open.objects[0].terrain = [&] { auto bare = cut; bare.kinds.clear(), bare.plants.clear(); return std::make_shared<Terrain>(bare); }();
            CHECK(cut.heights == t.heights && cut.plants.size() == 1 && cut.plants[0].x == 20)
            CHECK(!cut.raycast({0, 100, 0}, {0, -1, 0}) && cut.raycast({0, 100, 0}, {0, -1, 0}, true) && cut.raycast({20, 100, 20}, {0, -1, 0}))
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
            auto file = std::filesystem::temp_directory_path() / "engine-holes-test.level";
            open.save(file);
            CHECK(Level::load(file).objects[0].terrain->holes == cut.holes)
            std::filesystem::remove(file);
            cut.kinds = {{0, 1}};
            CHECK(cut.plant(0, 0, 0, 2, 4, 1) == 0)
            cut.apply({Terrain::Brush::Kind::Hole, 0, 0, 20, 0});
            CHECK(cut.holes.empty() && cut.raycast({0, 100, 0}, {0, -1, 0}))
            cut.apply({Terrain::Brush::Kind::Hole, .3f, .3f, .01f, 1}); // The smallest brush still reaches a point.
            CHECK(!cut.holes.empty())
        }
        auto file = std::filesystem::temp_directory_path() / "engine-terrain-test.level";
        world.objects.push_back({});
        world.objects.push_back({});
        world.objects.back().impostor = true;
        world.save(file);
        auto back = Level::load(file);
        CHECK(back.objects.size() == 3 && back.objects[2].impostor && !back.objects[1].impostor && !back.objects[0].impostor)
        auto& r = *back.objects.at(0).terrain;
        CHECK(r.heights == t.heights && r.weights == t.weights && r.size == t.size && r.blend == .625f && r.layers[1].vary && !r.layers[2].vary && std::filesystem::path(r.layers[1].texture).filename() == "missing-ground.ppm" &&
              std::filesystem::path(r.layers[1].texture).is_absolute() && r.layers[0] == t.layers[0])
        std::filesystem::remove(file);
        auto refuses = [](auto fn) {
            try {
                fn();
            } catch (const std::exception&) {
                return true;
            }
            return false;
        };
        CHECK(refuses([] { Terrain(33, 64); }) && refuses([] { Terrain(32, 1); }))
        for (int i = 0; i < 5; i++) {
            auto bad = world;
            auto& b = bad.objects[0];
            auto damaged = t;
            if (i == 0) b.terrain = nullptr;
            if (i == 1) b.model = "@box";
            if (i == 2) b.body = Body::Dynamic;
            if (i == 3) b.trigger = true;
            if (i == 4) damaged.heights[5] = NAN, b.terrain = std::make_shared<Terrain>(damaged);
            CHECK(refuses([&] { bad.save(file); }))
        }
        {
            // Plants: spacing, slope, the same result for the same seed, storage, and object indexes that follow edits.
            Terrain land(64, 100);
            land.hills(3, 20, 40);
            land.kinds = {{1, 3, .5f, 2, .4f, 300}, {2, 1, 1, 1, 100, 50}};
            auto twin = land;
            auto count = land.plant(0, 10, 0, 40, 4, 7);
            CHECK(count > 150 && count == land.plants.size() && twin.plant(0, 10, 0, 40, 4, 7) == count && twin.plants == land.plants)
            CHECK(land.plant(1, 0, 0, 5, 1, 1) > 10)
            float step = land.size / land.cells / 2;
            for (size_t i = 0; i < count; i++) {
                auto& p = land.plants[i];
                CHECK(std::hypot(p.x - 10, p.z) <= 40.001f && std::abs(p.x) <= 50 && p.size >= .5f && p.size <= 2)
                CHECK(std::hypot(land.height(p.x + step, p.z) - land.height(p.x - step, p.z), land.height(p.x, p.z + step) - land.height(p.x, p.z - step)) <= .4001f * 2 * step)
                for (size_t k = 0; k < i; k++)
                    CHECK(std::hypot(p.x - land.plants[k].x, p.z - land.plants[k].z) >= 2.999f)
            }
            auto all = land.plants.size(), away = land.clear(1, 0, 0, 100);
            CHECK(away == all - count && land.clear(-1, 10, 0, 10) > 5 && land.plants.size() < count)
            CHECK(land.plant(0, 500, 0, 10, 1, 1) == 0)
            CHECK(refuses([&] { land.plant(2, 0, 0, 5, 1, 1); }) && refuses([&] { land.plant(0, 0, 0, NAN, 1, 1); }))
            Level garden;
            garden.objects.resize(4); // Ground, two patterns and something else.
            garden.objects[0] = o, garden.objects[1].name = "Tree", garden.objects[2].name = "Bush";
            land.plant(1, 20, 20, 5, 1, 2);
            garden.objects[0].terrain = std::make_shared<Terrain>(land);
            garden.save(file);
            auto loaded = Level::load(file);
            CHECK(loaded.objects[0].terrain->plants == land.plants && loaded.objects[0].terrain->kinds == land.kinds)
            auto both = garden;
            auto copies = duplicateObjects(both, {0, 2}); // The copied ground uses the old tree and the copied bush.
            CHECK(both.objects[copies[0]].terrain->kinds[0].object == 1 && both.objects[copies[0]].terrain->kinds[1].object == copies[1])
            CHECK(garden.objects[0].terrain->kinds[1].object == 2)
            removeObjects(loaded, {1});
            auto& left = *loaded.objects[0].terrain;
            CHECK(left.kinds.size() == 1 && left.kinds[0].object == 1 && !left.plants.empty())
            for (auto& p : left.plants)
                CHECK(p.kind == 0 && p.size == 1)
            loaded.save(file);
            for (int i = 0; i < 6; i++) {
                auto bad = garden;
                auto t = land;
                if (i == 0) t.kinds[0].object = 0;
                if (i == 1) t.kinds[0].object = 4;
                if (i == 2) t.plants[0].kind = 2;
                if (i == 3) t.plants[0].x = NAN;
                if (i == 4) t.kinds[0].spacing = 0;
                if (i == 5) t.kinds[0].trunk = -1;
                bad.objects[0].terrain = std::make_shared<Terrain>(t);
                CHECK(refuses([&] { bad.save(file); }))
            }
            std::filesystem::remove(file);
            // Solid plants: a tree of size 2 with a wide crown, on a turned terrain. Its trunk stops, its crown does not.
            Level wood;
            wood.objects.resize(4);
            auto &field = wood.objects[0], &tree = wood.objects[1], &crown = wood.objects[2], &ball = wood.objects[3];
            field.name = "Land", field.model = "@terrain", field.body = Body::Fixed, field.transform.position = {0, 5, 0}, field.transform.rotation.y = -1.5708f;
            tree.name = "Tree", tree.visible = false, tree.transform = {.position = {90, 7, 0}, .scale = {.3f, 2, .3f}};
            crown.name = "Crown", crown.parent = 1, crown.transform = {.position = {0, .5f, 0}, .scale = {10, .5f, 10}};
            ball.name = "Ball", ball.model = "@sphere", ball.body = Body::Dynamic, ball.transform = {.position = {-1.7f, 6, -10}, .scale = {.5f, .5f, .5f}};
            Terrain flatland(32, 64);
            flatland.kinds = {{1, 3}, {1, 3}};
            flatland.plants = {{10, 0, 0, 2, 0}, {-10, 0, 0, 2, 1}}; // The terrain's +X is the world's -Z after the turn.
            auto until = [&](float trunk, float start) -> float { // Where a walk along the world's Z ends.
                flatland.kinds[0].trunk = trunk;
                wood.objects[0].terrain = std::make_shared<Terrain>(flatland);
                wood.save(file);
                auto l = Level::load(file);
                CHECK(l.objects[0].terrain->kinds == flatland.kinds)
                Physics sim(l);
                Character who(sim, {0, 5.05f, start});
                for (int i = 0; i < 600; i++)
                    who.move({0, -1, 1.5f}, 1 / 120.f);
                CHECK(std::abs(who.feet().y - 5) < .1f)
                return who.feet().z;
            };
            CHECK(std::abs(until(0, -14) + 6.5f) < .1f)                   // Through it.
            CHECK(std::abs(until(.25f, -14) - (-10 - .5f - .3f)) < .1f) // Stopped by a trunk of .25 x 2, and by nothing at the crown's edge.
            CHECK(std::abs(until(.25f, 7) - 14.5f) < .1f)                 // The other kind is not solid.
            {
                Physics sim(wood);
                auto hit = sim.raycast({-5, 6, -10}, {1, 0, 0}, 20), over = sim.raycast({-5, 9.8f, -10}, {1, 0, 0}, 20);
                CHECK(!over && hit && hit->object == 3)
                hit = sim.raycast({5, 7.9f, -10}, {-1, 0, 0}, 20); // Bounds: from -2 to 3 for size 2.
                CHECK(hit && hit->object == 0 && std::abs(hit->point.x - .5f) < .02f && hit->normal.x > .99f)
                sim.impulse(3, {4, 0, 0});
                for (int i = 0; i < 240; i++)
                    sim.step(1 / 120.f);
                CHECK(sim.position(3).x < -.7f && sim.position(3).y > 5.2f)
                const auto trunks = solidTrunks(wood.objects[0], wood);
                CHECK(trunks.size() == 1 && trunks[0].at.x == 10 && std::abs(trunks[0].radius - .5f) < .001f && std::abs(trunks[0].half - 2.5f) < .001f && std::abs(trunks[0].middle - .5f) < .001f)
            }
            // Many: the time matters, because each Play makes the shape.
            flatland = Terrain(256, 1000);
            flatland.kinds = {{1, .1f}};
            flatland.kinds[0].trunk = .2f;
            for (int i = 0; i < 100000; i++)
                flatland.plants.push_back({float(i % 400) * 2 - 400, float(i / 400) * 2 - 250, 0, 1, 0});
            wood.objects[0].terrain = std::make_shared<Terrain>(flatland);
            auto began = std::chrono::steady_clock::now();
            Physics sim(wood);
            std::cout << "  100000 solid plants: " << std::chrono::duration<float, std::milli>(std::chrono::steady_clock::now() - began).count() << " ms";
            began = std::chrono::steady_clock::now();
            Character who(sim, {.9f, 5.05f, .9f});
            for (int i = 0; i < 1200; i++)
                who.move({1, -1, .3f}, 1 / 120.f), sim.step(1 / 120.f);
            std::cout << ", a step " << std::chrono::duration<float, std::milli>(std::chrono::steady_clock::now() - began).count() / 1200 << " ms\n";
            std::filesystem::remove(file);
        }
        std::cout << "Terrain passed\n";
        // Fewer triangles: the ground is a height field, so its distance from the full shape can be measured.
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
                auto a = less.vertices[i].pos, b = less.vertices[i + 1].pos, c = less.vertices[i + 2].pos;
                worst = std::max(worst, std::abs(t.height((a.x + b.x + c.x) / 3, (a.z + b.z + c.z) / 3) - (a.y + b.y + c.y) / 3));
            }
            std::cout << "  " << l.count / 3 << " triangles, error " << l.error << ", measured " << worst << "\n";
            CHECK(worst <= l.error * 2 + .01f)
        }
        CHECK(end == less.vertices.size() && withDetail(readModel("@box")).levels.size() == 1)
        std::cout << "Levels of detail passed\n";
    }
    { // What is behind other things: each answer is checked with a ray through each pixel.
        constexpr int w = 160, h = 90;
        Matrix vp; // From the origin along +Z.
        const float tall = 1.5f, wide = tall * h / w;
        std::fill(vp.m, vp.m + 16, 0.f), vp.m[0] = wide, vp.m[5] = tall, vp.m[11] = 1;
        const auto cube = readModel("@box");
        std::mt19937 random(7);
        auto between = [&](float a, float b) { return a + (b - a) * float(random() % 10001) / 10000; };
        auto hit = [&](const Matrix& pose, Vec3 ray) { // The distance along +Z to a unit box. INFINITY: beside it.
            float from = .1f, to = INFINITY;
            for (int k = 0; k < 3; k++) {
                Vec3 side{pose.m[4 * k], pose.m[4 * k + 1], pose.m[4 * k + 2]};
                const float half = dot(side, side) / 2, at = dot(side, {pose.m[12], pose.m[13], pose.m[14]}), way = dot(side, ray);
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
        // The time for a full picture.
        Occlusion full;
        auto begin = std::chrono::steady_clock::now();
        for (int n = 0; n < 20; n++) {
            full.begin(1920, 1080, vp, .1f);
            for (int i = 0; i < 40; i++)
                full.add(cube, Transform{{float(i % 8) * 3 - 10, 0, 6.f + i / 8 * 4}, {0, .3f, 0}, {2.6f, 6, 1}}.matrix());
        }
        auto drawn = std::chrono::steady_clock::now();
        int count = 0;
        for (int i = 0; i < 100000; i++)
            count += full.hides({}, {.5f, .5f, .5f}, Transform{{float(i % 100) * .2f - 10, 0, 30}}.matrix());
        std::cout << std::format("40 walls {:.3f} ms, 1000 tests {:.3f} ms, {} hidden\n", std::chrono::duration<double, std::milli>(drawn - begin).count() / 20,
                                 std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - drawn).count() / 100, count);
    }
    info("test", "value {}", 42);
    auto history = logHistory();
    CHECK(!history.empty() && history.back().text == "value 42" && history.back().channel == "test")
    try {
        ENGINE_ASSERT(1 + 1 == 3);
        return 1;
    } catch (const AssertionError& e) {
        CHECK(std::string(e.what()).find("1 + 1 == 3") != std::string::npos)
    }
    profileFrame(); // Discard the import scopes recorded above.
    {
        ENGINE_PROFILE("sample");
        ENGINE_PROFILE("sample");
    }
    profileFrame();
    auto samples = profileResults();
    CHECK(samples.size() == 1 && samples[0].name == "sample" && samples[0].calls == 2)
    std::cout << "Logging, assertions and profiling passed\n";
    return 0;
}
int main(int argc, char** argv) {
    try {
        return run(argc, argv);
    } catch (const std::exception& e) {
        std::cerr << "Unexpected exception: " << e.what() << "\n";
        return 1;
    }
}
