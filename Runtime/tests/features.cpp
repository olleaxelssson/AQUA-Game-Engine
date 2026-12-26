// Tests of physics materials and the systems that came after them. Core tests are in core.cpp.
#include <chrono>
#include <engine/animation.hpp>
#include <engine/bounce.hpp>
#include <engine/component.hpp>
#include <engine/flat.hpp>
#include <engine/interface.hpp>
#include <engine/navigation.hpp>
#include <engine/brain.hpp>
#include <engine/make.hpp>
#include <engine/playtest.hpp>
#include <engine/math.hpp>
#include <engine/story.hpp>
#include <engine/studio.hpp>
#include <engine/world.hpp>
#include <engine/sound.hpp>
#include <engine/surface.hpp>
#include <engine/terrain.hpp>
#include <engine/words.hpp>
#include <fstream>
#include <iostream>
#include <numeric>
#include <ranges>
using namespace engine;
namespace fs = std::filesystem;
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
static Object thing(const char* name, Vec3 at, Vec3 scale, Body body, std::vector<Component> parts = {}) {
    Object o;
    o.name = name;
    o.transform.position = at, o.transform.scale = scale;
    o.body = body;
    o.components = std::move(parts);
    return o;
}
static int physicsMaterials() {
    const auto root = fs::absolute("feature-test");
    fs::remove_all(root);
    fs::create_directories(root / "from");
    const auto ice = (root / "from/ice.physics").string(), rubber = (root / "from/rubber.physics").string();
    savePhysicsMaterial({0, 0}, ice), savePhysicsMaterial({1.2f, .9f}, rubber);
    CHECK((loadPhysicsMaterial(rubber) == PhysicsMaterial{1.2f, .9f}))
    for (auto text : {"PHYSICS1 3 0", "PHYSICS1 1 -1", "PHYSICS1 nan 0", "PHYSICS1 1", "PHYSICS1 1 0 0", "PHYSICS2 1 0", ""}) {
        std::ofstream(root / "bad.physics") << text;
        CHECK(rejects([&] { loadPhysicsMaterial(root / "bad.physics"); }))
    }
    // A slope of 20 degrees: ice slides away, rubber stays. Balls: rubber jumps back to a part of its height, ice stays down.
    Level l;
    auto ramp = thing("Ramp", {0, 0, 0}, {20, 1, 20}, Body::Fixed);
    ramp.transform.rotation = {0, 0, 20 * pi / 180};
    auto put = [&](Object o, const std::string& file) {
        o.physicsFile = file, o.use(loadPhysicsMaterial(file));
        l.objects.push_back(o);
    };
    put(ramp, rubber);
    const Vec3 up{std::sin(20 * pi / 180), std::cos(20 * pi / 180), 0}; // bx turns the other way.
    for (auto& [z, file] : {std::pair{-3.f, ice}, {3.f, rubber}}) {
        auto box = thing("Box", up * 1.01f + Vec3{0, 0, z}, {1, 1, 1}, Body::Dynamic);
        box.transform.rotation = ramp.transform.rotation;
        put(box, file);
    }
    l.objects.push_back(thing("Floor", {60, -.5f, 0}, {20, 1, 20}, Body::Fixed));
    l.objects[3].bounce = 0;
    for (auto& [z, file] : {std::pair{-3.f, ice}, {3.f, rubber}}) {
        auto ball = thing("Ball", {60, 3, z}, {1, 1, 1}, Body::Dynamic);
        ball.model = "@sphere";
        put(ball, file);
    }
    auto play = [](const Level& level) {
        Physics sim(level);
        const Vec3 from[]{sim.position(1), sim.position(2)};
        std::array<float, 4> out{};
        for (int i = 0; i < 240; i++) {
            sim.step(1 / 120.f);
            if (i > 100) // The first contact is after 0.71 s, step 86.
                for (int k = 0; k < 2; k++)
                    out[2 + k] = std::max(out[2 + k], sim.position(4 + k).y);
        }
        for (int k = 0; k < 2; k++)
            out[k] = length(sim.position(1 + k) - from[k]);
        return out;
    };
    auto first = play(l);
    std::cout << "Slides " << first[0] << " and " << first[1] << " m, balls reach " << first[2] << " and " << first[3] << " m\n";
    CHECK(first[0] > 2 && first[1] < .05f)       // 2 s with g sin 20.
    CHECK(first[2] < .6f && first[3] > 2 && first[3] < 3) // .5 + 2.5 * .9 * .9
    // Round trips: a level, a prefab, a change of the file, a missing file, a packed game.
    l.save(root / "from/slope.level");
    auto back = Level::load(root / "from/slope.level");
    CHECK(fs::path(back.objects[0].physicsFile) == rubber && back.objects[3].physicsFile.empty() && back.objects[2].friction == 1.2f)
    savePrefab(l, 5, root / "from/ball.prefab");
    CHECK(loadPrefab(root / "from/ball.prefab")[0].physicsFile == back.objects[5].physicsFile)
    auto uses = assetDependencies(root / "from/slope.level");
    CHECK(std::find(uses.begin(), uses.end(), fs::path(ice)) != uses.end())
    CHECK(findDependents(root, ice) == std::vector{root / "from/slope.level"})
    copyAssets({{root / "from/slope.level", root / "to/slope.level"}, {ice, root / "to/ice.physics"}});
    CHECK(fs::path(Level::load(root / "to/slope.level").objects[1].physicsFile) == root / "to/ice.physics")
    savePhysicsMaterial({.5f, .1f}, ice);
    CHECK(Level::load(root / "from/slope.level").objects[4].friction == .5f)
    moveAsset(ice, root / "from/snow.physics"); // Found again by its ID.
    CHECK(fs::path(Level::load(root / "from/slope.level").objects[1].physicsFile) == root / "from/snow.physics")
    fs::remove(root / "from/snow.physics");
    auto kept = Level::load(root / "from/slope.level");
    CHECK(kept.objects[1].friction == 0 && !kept.objects[1].physicsFile.empty())
    packLevel(back, root / "game");
    auto packed = Level::load(root / "game/game.level");
    CHECK(packed.objects[0].physicsFile.empty() && packed.objects[0].friction == 1.2f)
    CHECK(play(packed) == first) // The exported game moves the same.
    // A scene from before this feature keeps its own values and its text.
    for (auto& o : l.objects)
        o.physicsFile.clear();
    l.save(root / "old.level");
    CHECK(readText(root / "old.level").find("PHYSICS") == std::string::npos)
    CHECK(play(Level::load(root / "old.level")) == first)
    fs::remove_all(root);
    std::cout << "Physics materials passed\n";
    return 0;
}
static int detailGroups() {
    const auto root = fs::absolute("feature-test");
    fs::remove_all(root);
    fs::create_directories(root);
    std::ofstream(root / "near.obj") << "v 0 0 0\nv 1 0 0\nv 0 1 0\nf 1 2 3\n";
    fs::copy_file(root / "near.obj", root / "far.obj");
    const std::vector<DetailStep> steps{{DetailStep::Show::Mesh, .5f, 2}, {DetailStep::Show::Mesh, .3f, 0, (root / "far.obj").string()}, {DetailStep::Show::Impostor, .1f}, {DetailStep::Show::Nothing, .01f}};
    CHECK((pickDetail(steps, 1, .1f) == DetailPick{0} && pickDetail(steps, .05f, .1f) == DetailPick{3} && pickDetail(steps, 0, .5f) == DetailPick{4} && pickDetail({}, 0, .1f) == DetailPick{0}))
    CHECK((pickDetail(steps, .51f, 0) == DetailPick{0} && pickDetail(steps, .49f, 0) == DetailPick{1}))
    auto half = pickDetail(steps, .5f, .1f);
    CHECK(half.step == 0 && std::abs(half.next - .5f) < .01f)
    // Never a jump, also where the bands of two limits meet.
    float before = 0;
    for (float size = 1; size > 0; size -= .0001f) {
        auto now = pickDetail(steps, size, .3f);
        const float place = float(now.step) + now.next;
        CHECK(place >= before && place < before + .05f && now.next >= 0 && now.next <= 1)
        before = place;
    }
    Level l;
    auto o = thing("Statue", {}, {1, 1, 1}, Body::None);
    o.model = (root / "near.obj").string(), o.details = steps, o.detailBand = .2f, o.impostor = true;
    l.objects = {thing("Before", {}, {1, 1, 1}, Body::None), o};
    l.save(root / "a.level");
    auto back = Level::load(root / "a.level");
    CHECK(back.objects[0].details.empty() && back.objects[1].details == steps && back.objects[1].detailBand == .2f && back.objects[1].impostor)
    savePrefab(l, 1, root / "statue.prefab");
    CHECK(loadPrefab(root / "statue.prefab")[0].details == steps)
    auto uses = assetDependencies(root / "a.level");
    CHECK(std::find(uses.begin(), uses.end(), root / "far.obj") != uses.end())
    packLevel(back, root / "game");
    auto packed = Level::load(root / "game/game.level").objects[1].details;
    CHECK(fs::exists(packed[1].model) && fs::path(packed[1].model).string().starts_with((root / "game").string()))
    for (auto bad : {std::vector<DetailStep>{{DetailStep::Show::Mesh, .2f}, {DetailStep::Show::Mesh, .2f}}, {{DetailStep::Show::Mesh, 0}}, {{DetailStep::Show::Mesh, .5f, 99}}, {{DetailStep::Show::Mesh, NAN}}, std::vector<DetailStep>(8)}) {
        l.objects[1].details = bad;
        CHECK(rejects([&] { l.validate(); }))
    }
    l.objects[1].details.clear();
    l.save(root / "old.level");
    CHECK(readText(root / "old.level").find("DETAILS") == std::string::npos)
    fs::remove_all(root);
    std::cout << "Detail groups passed\n";
    return 0;
}
static int particles() {
    Level l;
    auto smoke = [&](std::map<std::string, float> v) { return Component{"Particles", v}; };
    l.objects = {thing("Smoke", {1, 2, 3}, {1, 1, 1}, Body::None), thing("Sparks", {}, {1, 1, 1}, Body::None), thing("Later", {}, {1, 1, 1}, Body::None)};
    for (auto& o : l.objects)
        o.model.clear();
    l.objects[0].components = {smoke({{"rate", 100}, {"life", 1}, {"vary", 0}, {"speed", 2}, {"cone", 0}, {"most", 60}, {"size", 1}, {"grow", 3}, {"red", 0}, {"opacity", 1}})};
    l.objects[1].components = {smoke({{"rate", 0}, {"burst", 40}, {"loop", 0}, {"life", 1}, {"vary", 0}, {"speed", 5}, {"cone", 180}, {"gravity", 10}, {"glow", 5}})};
    l.objects[2].components = {smoke({{"rate", 100}, {"channel", 3}})};
    l.objects[0].transform.rotation = {0, 0, pi / 2}; // Its up lies along x now.
    l.validate();
    Physics physics(l);
    Components parts(physics);
    auto run = [&](Components& c, float seconds) { for (int i = 0; i < int(seconds * 120 + .5f); i++) c.step(1 / 120.f); return c.particles(); };
    auto early = run(parts, .25f);
    CHECK(early.size() == 2 && early[0].all.size() >= 24 && early[0].all.size() <= 26 && early[1].all.size() == 40 && early[1].glow == 5)
    for (auto& p : early[0].all)
        CHECK(std::abs(p.position.y - 2) < .001f && std::abs(p.position.z - 3) < .001f && std::abs(p.position.x - 1) < .52f)
    float low = 0, high = 0; // All sides, and pulled down by 10 * .25^2 / 2.
    for (auto& p : early[1].all)
        low = std::min(low, p.position.y), high = std::max(high, p.position.y);
    CHECK(low < -1 && high > .5f && high < .95f)
    auto full = run(parts, .7f);
    CHECK(full[0].all.size() == 60 && full[1].all.size() == 40) // The budget.
    auto& old = full[0].all.front();
    CHECK(old.size > 2 && old.color.r > .5f && old.opacity < .5f)
    parts.send(3, true);
    auto late = run(parts, .5f);
    CHECK(late.size() == 2 && late[1].all.size() >= 48) // The sparks are gone for good, the third began.
    parts.send(3, false);
    CHECK(run(parts, 3).size() == 1)
    parts.show(0, false);
    CHECK(run(parts, .1f).empty())
    // The same scene looks the same each time. A burst that is over does not come again after a load.
    Physics again(l);
    Components copy(again);
    auto same = run(copy, .25f);
    CHECK(same[1].all[7].position.x == early[1].all[7].position.x)
    auto memory = parts.memory({0, 1, 2});
    Physics third(l);
    Components back(third, {}, &memory);
    for (auto& e : run(back, .1f))
        CHECK(e.glow == 0)
    { // A trail: it stays where the particle was, as long as it says, without gaps, and it fades to nothing.
        Level l;
        l.objects = {thing("Rocket", {0, 0, 0}, {1, 1, 1}, Body::None)};
        l.objects[0].model.clear();
        l.objects[0].components = {smoke({{"rate", 0}, {"burst", 1}, {"loop", 0}, {"seconds", 1}, {"life", 2}, {"vary", 0}, {"speed", 10}, {"cone", 0}, {"gravity", 10}, {"trail", .4f}, {"opacity", 1}, {"end_opacity", 1}})};
        Physics still(l);
        Components parts(still);
        for (float seconds : {.1f, .7f}) { // At .1 s it is not longer than the way so far. Then .8 s.
            const auto now = run(parts, seconds);
            const auto& trail = now[0].trails;
            const float age = seconds < .5f ? .1f : .8f, tail = std::max(0.f, age - .4f);
            CHECK(now[0].all.size() == 1 && !trail.empty() && trail.size() <= 9 && length(trail[0].from.at - now[0].all[0].position) < .001f && trail[0].from.opacity > .99f)
            for (size_t k = 1; k < trail.size(); k++)
                CHECK(length(trail[k].from.at - trail[k - 1].to.at) < .001f && length(trail[k].from.along - trail[k - 1].to.along) < .001f && trail[k].from.opacity == trail[k - 1].to.opacity && trail[k].to.size < trail[k].from.size)
            const auto end = trail.back().to;
            std::cout << "trail of " << trail.size() << " ends at " << end.at.y << ", opacity " << end.opacity << "\n";
            CHECK(std::abs(end.at.y - (10 * tail - 5 * tail * tail)) < .6f && (age < .4f ? end.opacity > .7f : end.opacity < .01f))
        }
        CHECK(run(parts, 1.5f).empty())
    }
    // On a floor with an edge: they bounce and lie there, and those next to it fall on.
    Level tray;
    tray.objects = {thing("Tap", {0, 3, 0}, {1, 1, 1}, Body::None), thing("Tray", {1, -.5f, 0}, {2, 1, 6}, Body::Fixed)};
    tray.objects[0].model.clear();
    for (bool solid : {false, true}) {
        tray.objects[0].components = {smoke({{"rate", 0}, {"burst", 200}, {"loop", 0}, {"life", 9}, {"vary", 0}, {"speed", 1}, {"cone", 180}, {"gravity", 9.81f}, {"solid", float(solid)}, {"bounce", .5f}})};
        Physics still(tray);
        Components wet(still);
        float up = 0;
        run(wet, .85f); // The first hit comes after .7 s.
        const auto soon = run(wet, .05f);
        for (auto& p : soon[0].all)
            up = std::max(up, p.velocity.y);
        const auto end = run(wet, 2);
        const auto lies = std::count_if(end[0].all.begin(), end[0].all.end(), [](auto& p) { return p.position.y > -.02f && p.position.y < .05f && p.position.x > 0; });
        const auto fell = std::count_if(end[0].all.begin(), end[0].all.end(), [](auto& p) { return p.position.y < -5; });
        CHECK(solid ? up > .3f && lies > 60 && fell > 60 && lies + fell >= 195 : up == 0 && fell == 200)
    }
    // Many of them, as a budget for one step.
    l.objects[0].components = {smoke({{"rate", 2000}, {"life", 10}, {"most", 5000}, {"vary", 0}})};
    { // A cord: from the thing to where its rope hangs. When the thing is nearer, the cord hangs down, as long as the rope.
        Level hung;
        hung.objects = {thing("Bucket", {0, 3, 0}, {1, 1, 1}, Body::Dynamic, {{"Cord", {{"width", .1f}}}})};
        hung.objects[0].joints = {{.type = BodyJoint::Type::Rope, .rope = {3, 0, 0}}};
        Physics ropes(hung);
        Components parts(ropes);
        const auto straight = parts.particles().at(0);
        CHECK(straight.cord && straight.all.size() == 24 && std::abs(straight.all[0].position.x - .0625f) < .01f && std::abs(straight.all[23].position.y - 3) < .01f)
        for (float far : {.01f, 1.5f, 2.9f}) {
            const auto loose = cord(hung.objects[0].components[0], {0, 0, 0}, {far, 0, 0}, 3);
            float all = 0, low = 0;
            for (auto& p : loose.all)
                all += length(p.velocity), low = std::min(low, p.position.y);
            CHECK(low < -.2f && std::abs(all - 3) < .35f)
        }
        ropes.unjoin(0);
        CHECK(parts.particles().empty()) // Broken.
        hung.objects[0].joints[0].type = BodyJoint::Type::Ball;
        Physics other(hung);
        CHECK(Components(other).running() == 0)
    }
    Physics fourth(l);
    Components many(fourth);
    run(many, 3);
    auto begin = std::chrono::steady_clock::now();
    CHECK(run(many, 1)[0].all.size() == 5000)
    std::cout << "5,000 particles take " << std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - begin).count() / 120 << " ms a step\n";
    l.objects[0].components[0].values["trail"] = .5f;
    {
        Physics sim(l);
        Components tails(sim);
        run(tails, 3);
        const auto start = std::chrono::steady_clock::now();
        const auto now = run(tails, 1);
        CHECK(now[0].trails.size() > 40000)
        const auto step = std::chrono::steady_clock::now();
        for (int i = 0; i < 20; i++)
            CHECK(tails.particles()[0].trails.size() > 40000)
        std::cout << "5,000 trails take " << std::chrono::duration<double, std::milli>(step - start).count() / 120 << " ms a step, " << std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - step).count() / 20 << " ms a picture\n";
    }
    l.objects[0].components[0].values["trail"] = 0;
    l.objects[0].components[0].values["solid"] = 1, l.objects[0].components[0].values["gravity"] = 5;
    l.objects.push_back(thing("Floor", {0, -.5f, 0}, {90, 1, 90}, Body::Fixed));
    Physics fifth(l);
    Components rain(fifth);
    run(rain, 3);
    const auto hits = std::chrono::steady_clock::now();
    run(rain, 1);
    std::cout << "5,000 solid particles take " << std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - hits).count() / 120 << " ms a step\nParticles passed\n";
    return 0;
}
static int configurableJoints() {
    using Mode = JointAxis::Mode;
    using Drive = JointAxis::Drive;
    Level l;
    auto joined = [&](const char* name, Vec3 at, auto set) {
        auto o = thing(name, at, {1, 1, 1}, Body::Dynamic);
        BodyJoint j;
        j.type = BodyJoint::Type::Configurable;
        set(j.axes);
        o.joints = {j};
        l.objects.push_back(o);
        return l.objects.size() - 1;
    };
    auto lift = joined("Lift", {0, 5, 0}, [](auto& a) { a[1] = {Mode::Limited, -1, 2}; });
    auto pulled = joined("Pulled", {10, 5, 0}, [](auto& a) { a[1] = {Mode::Limited, -1, 2, Drive::Position, 1.5f, 1e5f, 3, 1}; });
    auto wheel = joined("Wheel", {20, 5, 0}, [](auto& a) { a[4] = {Mode::Free, 0, 0, Drive::Speed, 2, 1e4f}; });
    auto weak = joined("Weak", {30, 5, 0}, [](auto& a) { a[1] = {Mode::Free, 0, 0, Drive::Speed, 1, 5}; });
    auto arm = joined("Arm", {40, 5, 0}, [](auto& a) { a[5] = {Mode::Limited, -.5f, .2f}; });
    l.objects[arm].joints[0].anchor = {-1.5f, 0, 0}; // Hangs out to the side and swings down.
    { // Drives that a channel or a script changes.
        auto moving = l;
        moving.objects[lift].components = {{"JointDrive", {{"axis", 1}, {"target", 1.5f}, {"other", -.5f}, {"force", 1e5f}, {"channel", 3}}}};
        moving.objects[wheel].components = {{"JointDrive", {{"axis", 4}, {"how", 1}, {"target", 90}, {"force", 1e4f}}}};
        moving.objects[weak].components = {{"JointDrive", {{"axis", 0}}}}; // Locked.
        Physics world(moving);
        Components parts(world);
        CHECK(parts.running() == 2)
        auto go = [&] { for (int i = 0; i < 240; i++) parts.step(1 / 120.f); };
        go();
        CHECK(std::abs(world.position(lift).y - 4.438f) < .02f && // The spring of the drive, two bounces a second, gives way 6 cm.
              std::abs(std::abs(world.pose(wheel).spin.y) - pi / 2) < .05f)
        parts.send(3, true), go();
        CHECK(std::abs(world.position(lift).y - 6.438f) < .02f)
        CHECK(world.jointDrive(lift, 1, Drive::None, 0, 0) && !world.jointDrive(lift, 0, Drive::Speed, 1, 1) && rejects([&] { world.jointDrive(lift, 6, Drive::Speed, 1, 1); }))
        go();
        CHECK(std::abs(world.position(lift).y - 4) < .06f) // It falls to its lower limit.
    }
    Physics physics(l);
    auto run = [&](float seconds) { for (int i = 0; i < int(seconds * 120); i++) physics.step(1 / 120.f); };
    physics.impulse(lift, {5, 0, 5});
    run(3);
    auto near = [](Vec3 a, Vec3 b, float most) { return length(a - b) < most; };
    CHECK(near(physics.position(lift), {0, 4, 0}, .03f)) // On its lower limit, and nowhere else.
    CHECK(near(physics.position(pulled), {10, 6.5f, 0}, .06f))
    CHECK(std::abs(std::abs(physics.pose(wheel).spin.y) - 2) < .05f && near(physics.position(wheel), {20, 5, 0}, .02f))
    CHECK(physics.position(weak).y < 0) // Five newton do not hold a kilogram.
    auto end = physics.position(arm);
    const float down = std::atan2(end.y - 5, end.x - 38.5f);
    CHECK(std::abs(std::abs(down) - (down < 0 ? .5f : .2f)) < .03f || std::abs(std::abs(down) - .2f) < .03f)
    physics.impulse(pulled, {0, .01f, 0}), run(.1f); // It slept.
    CHECK(physics.strain(pulled) > 5 && physics.strain(pulled) < 20)
    const auto file = fs::absolute("feature-joints.level");
    l.objects[arm].body = Body::Dynamic;
    l.save(file);
    auto back = Level::load(file);
    for (size_t i = 0; i < l.objects.size(); i++)
        CHECK(back.objects[i].joints == l.objects[i].joints)
    savePrefab(l, int(pulled), "feature-joint.prefab");
    CHECK(loadPrefab("feature-joint.prefab")[0].joints == l.objects[pulled].joints)
    fs::remove(file), fs::remove("feature-joint.prefab");
    for (JointAxis bad : {JointAxis{Mode::Limited, 0, 0}, JointAxis{Mode::Limited, 1, 2}, JointAxis{Mode::Free, 0, 0, Drive::Speed, NAN}, JointAxis{Mode::Free, 0, 0, Drive::Position, 0, -1}}) {
        l.objects[lift].joints[0].axes[1] = bad;
        CHECK(rejects([&] { l.validate(); }))
    }
    std::cout << "Configurable joints passed\n";
    return 0;
}
static int ragdoll(const fs::path& assets) {
    Level l;
    auto figure = importGltf((assets / "walker.glb").string());
    Object floor = thing("Floor", {0, -.5f, 0}, {40, 1, 40}, Body::Fixed), root;
    root.name = "Walker", root.model = "@box", root.visible = true, root.body = Body::Fixed, root.transform.position = {2, 1, 3}, root.transform.rotation = {0, 1, 0}, root.transform.scale = {.5f, 1, .5f};
    root.components = {{"Animate", {{"clip", 1}}}, {"Ragdoll", {{"channel", 3}}}};
    l.objects = {floor, root};
    for (auto o : figure) {
        o.parent = o.parent < 0 ? 1 : o.parent + 2;
        if (o.parent == 1)
            o.transform.position = {0, -.5f, 0}, o.transform.scale = {2, 1, 2}; // Undo the box.
        l.objects.push_back(o);
    }
    l.validate();
    Physics physics(l);
    Components parts(physics);
    auto run = [&](float seconds) { for (int i = 0; i < int(seconds * 120); i++) parts.step(1 / 120.f); };
    run(1);
    CHECK(parts.motions().contains(2)) // The import has its own Animate, which is nearer to the mesh.
    auto& motion = parts.motions().at(2);
    CHECK(motion.nodes.empty() && physics.raycast({2, 5, 3}, {0, -1, 0}, 10)->object == 1)
    size_t mesh = 2;
    while (!isRigModel(l.objects[mesh].model))
        mesh++;
    auto rig = Rig::load(l.objects[mesh].model);
    auto high = [&](const std::vector<Matrix>& nodes) { // The lowest and highest bone in the world.
        std::pair<float, float> out{1e9f, -1e9f};
        for (auto& n : nodes) {
            auto m = parts.pose(mesh);
            float y = n.m[12] * m.m[1] + n.m[13] * m.m[5] + n.m[14] * m.m[9] + m.m[13];
            if (!std::isfinite(y))
                y = 1e9f;
            out = {std::min(out.first, y), std::max(out.second, y)};
        }
        return out;
    };
    const auto standing = high(rig->solve(motion));
    { // A saved game goes on in the middle of the clip.
        std::vector<size_t> all(l.objects.size());
        std::iota(all.begin(), all.end(), size_t(0));
        const auto memory = parts.memory(all);
        const float time = motion.layers.back().time;
        CHECK(memory.clips.contains(2) && time > .9f)
        Physics other(l);
        Components later(other, {}, &memory);
        for (int i = 0; i < 12; i++)
            later.step(1 / 120.f);
        auto& layers = later.motions().at(2).layers;
        CHECK(layers.size() == 1 && layers[0].clip == motion.layers.back().clip && std::abs(layers[0].time - time - .1f * layers[0].speed) < .01f)
    }
    parts.send(3, true);
    run(1 / 60.f);
    const auto start = high(motion.nodes);
    CHECK(std::abs(start.second - standing.second) < .05f && std::abs(start.first - standing.first) < .05f) // It takes over where the clip was.
    run(4);
    const auto lying = high(motion.nodes);
    std::cout << "The highest bone goes from " << standing.second << " to " << lying.second << " m\n";
    CHECK(standing.second > 1.3f && lying.second < .6f && lying.first > -.1f)
    CHECK(!physics.raycast({2, 5, 3}, {0, -1, 0}, 3.5f)) // Its own box is gone. Rays that meet the limbs tell its number.
    bool hit = false;
    for (float x = 0; x < 4; x += .05f)
        for (float z = 1; z < 5; z += .05f)
            if (auto h = physics.raycast({x, 5, z}, {0, -1, 0}, 10))
                hit |= h->object == 1;
    CHECK(hit)
    parts.send(3, false);
    std::vector<float> way{lying.second};
    for (int i = 0; i < 6; i++) // It gets up in half a second, without a jump.
        run(1 / 60.f), way.push_back(high(rig->solve(motion)).second);
    CHECK(!motion.nodes.empty() && motion.held < 1 && std::abs(way[1] - way[0]) < .05f && physics.raycast({2, 5, 3}, {0, -1, 0}, 10)->object == 1)
    parts.send(3, true), run(1 / 60.f); // Down again, from there.
    CHECK(motion.held == 1 && std::abs(high(motion.nodes).second - way.back()) < .1f)
    parts.send(3, false);
    for (int i = 0; i < 24; i++)
        run(1 / 60.f), way.push_back(high(rig->solve(motion)).second);
    CHECK(way.back() > .8f && way.back() < standing.second + .1f)
    run(.2f);
    CHECK(motion.nodes.empty() && high(rig->solve(motion)).second > 1.3f)
    for (size_t i = 8; i < way.size(); i++)
        CHECK(std::abs(way[i] - way[i - 1]) < .25f)
    { // One bone with its own limit: a body that falls bends all others more.
        std::string stiff; // A bone with a body of its own that bends in the free fall.
        auto turned = [&](const Component* limit, const std::string& bone) {
            auto other = l;
            other.objects[1].components[1].values["channel"] = 0;
            if (limit)
                other.objects[1].components.push_back(*limit);
            Physics world(other);
            Components fallen(world);
            for (int i = 0; i < 240; i++)
                fallen.step(1 / 120.f);
            const auto rest = rig->solve(), now = fallen.motions().at(2).nodes;
            const size_t node = size_t(std::find(rig->names.begin(), rig->names.end(), bone) - rig->names.begin());
            auto apart = [&](const std::vector<Matrix>& all) { // Its direction seen from the bone above.
                auto &a = all[node], &b = all[size_t(rig->parents[node])];
                Vec3 v[3];
                for (int k = 0; k < 3; k++)
                    for (int c = 0; c < 3; c++)
                        (&v[k].x)[c] = dot(unit(Vec3{a.m[k * 4], a.m[k * 4 + 1], a.m[k * 4 + 2]}), unit(Vec3{b.m[c * 4], b.m[c * 4 + 1], b.m[c * 4 + 2]}));
                return std::array{v[0], v[1], v[2]};
            };
            const auto x = apart(rest), y = apart(now);
            return std::acos(std::clamp((dot(x[0], y[0]) + dot(x[1], y[1]) + dot(x[2], y[2]) - 1) / 2, -1.f, 1.f)) * 180 / pi;
        };
        float most = 0;
        for (auto& name : rig->names)
            if (const auto k = size_t(&name - rig->names.data()); !name.empty() && rig->parents[k] >= 0)
                if (const float bent = turned(nullptr, name); bent > most)
                    most = bent, stiff = name;
        const Component limit{"BoneLimit", {{"bend", 2}, {"twist", 2}}, "", stiff};
        const float held = turned(&limit, stiff);
        std::cout << "The bone " << stiff << " turns " << most << " degrees, and " << held << " with a limit of 2\n";
        CHECK(most > 20 && held < 6)
    }
    parts.send(3, true);
    run(.5f);
    std::vector<size_t> walker(l.objects.size() - 1);
    std::iota(walker.begin(), walker.end(), size_t(1));
    parts.remove(walker); // A region that goes away takes its limbs along.
    run(.1f);
    CHECK(parts.motions().empty())
    std::cout << "Ragdoll passed\n";
    return 0;
}
static int screens() {
    Level l;
    auto on = [&](const char* name, int parent, Component c) {
        Object o;
        o.name = name, o.model = "", o.parent = parent, o.components = {std::move(c)};
        l.objects.push_back(o);
        return l.objects.size() - 1;
    };
    l.objects.push_back(thing("Floor", {}, {1, 1, 1}, Body::Fixed));
    auto canvas = on("Menu", -1, {"Canvas", {{"key", 1}, {"menu", 1}}});
    auto panel = on("Panel", int(canvas), {"Image", {{"width", 400}, {"height", 400}}});
    auto wide = on("Wide", int(canvas), {"Image", {{"fill_x", 1}, {"width", 10}, {"height", 20}, {"anchor_y", 1}}});
    auto slider = on("Slider", int(panel), {"Slider", {{"anchor_y", 0}, {"y", 40}, {"width", 200}, {"high", 2}, {"value", 1}}, "", "speed"});
    auto toggle = on("Toggle", int(panel), {"Toggle", {{"channel", 4}}, "", "Lamp"});
    auto button = on("Button", int(panel), {"Button", {{"anchor_y", 1}, {"channel", 5}, {"closes", 1}}, "", "Say \"go\"\nnow"});
    on("Words", int(panel), {"Text", {}, "", "{speed} {speed%} {none} {"});
    auto lost = on("Lost", -1, {"Text", {}, "", "No canvas"});
    auto score = on("Score", int(on("Always", -1, {"Canvas", {}})), {"Text", {{"anchor_x", 1}, {"anchor_y", 0}, {"x", -10}, {"width", 100}}, "", "1"});
    l.validate();
    const auto file = fs::absolute("feature-screens.level");
    l.save(file);
    auto back = Level::load(file);
    for (size_t i = 0; i < l.objects.size(); i++)
        CHECK(back.objects[i].components == l.objects[i].components)
    savePrefab(l, int(canvas), "feature-screen.prefab");
    auto prefab = loadPrefab("feature-screen.prefab");
    CHECK(prefab.size() == 7 && prefab[button - canvas].components == l.objects[button].components)
    fs::remove(file), fs::remove("feature-screen.prefab");

    Physics physics(l);
    Components parts(physics);
    Interface screen;
    float width = 1280, height = 720;
    std::vector<ScreenShape> shapes;
    auto frame = [&](ScreenInput in = {}) {
        shapes = screen.frame(parts.controls(), [&](size_t i) { return parts.object(i).parent; }, parts.kept(), in, width, height);
        parts.step(1 / 120.f);
    };
    auto at = [&](size_t object) {
        for (auto& p : screen.places())
            if (p.object == object)
                return p;
        return Interface::Place{};
    };
    auto same = [](float a, float b) { return std::abs(a - b) < .01f; };
    frame();
    CHECK(!at(panel).control && at(score).control && !at(lost).control && !screen.menu())
    CHECK(same(at(score).x, 1170) && same(at(score).y, 0))
    frame({.screen = true});
    CHECK(screen.menu() && screen.closes() && screen.focused() == slider)
    CHECK(same(at(panel).x, 440) && same(at(panel).y, 160) && same(at(slider).x, 540) && same(at(slider).y, 200))
    CHECK(same(at(wide).x, 10) && same(at(wide).w, 1260) && same(at(wide).y, 700))
    CHECK(std::any_of(shapes.begin(), shapes.end(), [](auto& s) { return s.text == "1 100% 0 {"; }))
    for (auto [w, h] : {std::pair{2560.f, 1440.f}, {1920.f, 800.f}, {600.f, 900.f}}) { // Inside the window and in the middle, at any size.
        width = w, height = h;
        frame();
        auto p = at(panel);
        const float scale = std::min(w / 1280, h / 720);
        CHECK(same(p.w, 400 * scale) && same(p.x * 2 + p.w, w) && same(p.y * 2 + p.h, h) && same(at(score).x + at(score).w, w - 10 * scale))
    }
    width = 1280, height = 720;
    { // An Entry takes letters of 1 to 4 bytes up to its number, and what it keeps goes on to the next level and into texts.
        Level form;
        auto put = [&](int parent, Component c) {
            Object o;
            o.name = c.type, o.model = "", o.parent = parent, o.components = {std::move(c)};
            form.objects.push_back(o);
        };
        put(-1, {"Canvas", {{"menu", 1}}}), put(0, {"Entry", {{"most", 6}}, "", "hero"}), put(0, {"Button", {{"y", 80}}, "", "Go"}), put(0, {"Text", {{"y", 160}}, "", "Hello {hero}!"});
        Physics still(form);
        Components page(still);
        Interface view;
        std::vector<ScreenShape> seen;
        auto turn = [&](ScreenInput in = {}) {
            seen = view.frame(page.controls(), [&](size_t i) { return page.object(i).parent; }, page.kept(), in, 1280, 720);
            page.step(1 / 60.f);
        };
        auto says = [&](const std::string& words) { return std::ranges::any_of(seen, [&](auto& s) { return s.text == words; }); };
        turn();
        CHECK(view.typing())
        turn({.typed = "Åsa\r€😀xyz\b\b"}), turn();
        CHECK(says("Hello Åsa€!") && says("Åsa€|") && page.kept("hero") == 4)
        turn({.accept = true}), turn({.typed = "no"}), turn();
        CHECK(!view.typing() && says("Åsa€") && keptWords(page.kept(), "hero") == "Åsa€")
        Components next(still, page.kept());
        CHECK(next.running() == 4 && next.controls()[1].second->typed == "Åsa€")
    }
    { // Boxes that put what is in them in order, and a screen that a channel opens, that stays, fades and closes.
        Level rows;
        auto put = [&](const std::string& name, int parent, Component c) {
            Object o;
            o.name = name, o.model = "", o.parent = parent, o.components = {std::move(c)};
            rows.objects.push_back(o);
            return int(rows.objects.size()) - 1;
        };
        const int canvas = put("Screen", -1, {"Canvas", {{"menu", 1}}});
        const int column = put("Column", canvas, {"Image", {{"width", 300}, {"height", 400}, {"anchor_x", 0}, {"anchor_y", 0}, {"arrange", 1}, {"gap", 10}}});
        const int top = put("Top", column, {"Button", {{"width", 0}, {"fill_x", 1}, {"height", 50}, {"channel", 7}}, "", "Open"});
        const int middle = put("Middle", column, {"Image", {{"width", 0}, {"fill_x", 1}, {"fill_y", 1}, {"arrange", 2}, {"gap", 0}}});
        const int last = put("Last", column, {"Text", {{"height", 40}}, "", "x"});
        const int left = put("Left", middle, {"Image", {{"width", 100}}}), right = put("Right", middle, {"Image", {{"fill_x", 1}}});
        const int grid = put("Grid", canvas, {"Image", {{"width", 320}, {"height", 200}, {"anchor_x", 0}, {"anchor_y", 0}, {"x", 400}, {"arrange", 3}, {"gap", 10}, {"columns", 3}}});
        int cells[5];
        for (int i = 0; i < 5; i++)
            cells[i] = put("Cell", grid, {"Image", {{"height", i == 1 ? 60.f : 40.f}}});
        const int menu = put("Menu", -1, {"Canvas", {{"menu", 1}, {"channel", 7}, {"stays", 1}, {"fade", .5f}, {"order", 1}}});
        const int back = put("Back", menu, {"Button", {{"closes", 1}, {"opacity", .8f}}, "", "Back"});
        Physics still(rows);
        Components page(still);
        Interface view;
        std::vector<ScreenShape> seen;
        auto turn = [&](ScreenInput in = {}) {
            seen = view.frame(page.controls(), [&](size_t i) { return page.object(i).parent; }, page.kept(), in, 1280, 720);
            page.step(1 / 60.f);
        };
        auto is = [&](int object, float x, float y, float w, float h) {
            for (auto& p : view.places())
                if (int(p.object) == object)
                    return same(p.x, x) && same(p.y, y) && same(p.w, w) && same(p.h, h);
            return false;
        };
        auto fadeOf = [&] {
            for (auto& s : seen)
                if (s.text == "Back")
                    return s.opacity;
            return 0.f;
        };
        turn();
        CHECK(is(top, 0, 10, 300, 50) && is(middle, 0, 70, 300, 270) && same(view.places().front().w, 1280))
        CHECK(is(left, 0, 55, 100, 300) && is(right, 100, 55, 200, 300))
        CHECK(is(cells[0], 410, 10, 93.333f, 40) && is(cells[2], 616.667f, 10, 93.333f, 40) && is(cells[3], 410, 80, 93.333f, 40) && is(cells[4], 513.333f, 80, 93.333f, 40))
        CHECK(std::ranges::any_of(view.places(), [&](auto& p) { return int(p.object) == last && same(p.y, 350); }) && fadeOf() == 0)
        for (int round = 0; round < 2; round++) {
            turn({.accept = true}); // The button holds its channel for one step.
            for (int i = 0; i < 10; i++)
                turn();
            CHECK(fadeOf() > .1f && fadeOf() < .5f && view.focused() == size_t(back))
            for (int i = 0; i < 40; i++)
                turn();
            CHECK(std::abs(fadeOf() - .8f) < .001f)
            turn({.accept = true}), turn();
            CHECK(fadeOf() > .5f && fadeOf() < .8f && view.focused() == size_t(top)) // It goes, and takes no clicks.
            for (int i = 0; i < 40; i++)
                turn();
            CHECK(fadeOf() == 0)
        }
    }
    { // A list of 10 buttons in a box for 4. The third column of the test: wheel, keys, and what is cut.
        Level rows;
        auto put = [&](const std::string& name, int parent, Component c) {
            Object o;
            o.name = name, o.model = "", o.parent = parent, o.components = {std::move(c)};
            rows.objects.push_back(o);
        };
        put("Menu", -1, {"Canvas", {{"menu", 1}}}), put("List", 0, {"Image", {{"width", 300}, {"height", 200}, {"scroll", 1}}});
        for (int i = 0; i < 10; i++)
            put(std::format("Row {}", i), 1, {"Button", {{"anchor_y", 0}, {"y", 50.f * float(i)}, {"height", 40}}, "", std::format("Row {}", i)});
        Physics still(rows);
        Components page(still);
        Interface view;
        std::vector<ScreenShape> drawn;
        auto turn = [&](ScreenInput in = {}) {
            drawn = view.frame(page.controls(), [&](size_t i) { return page.object(i).parent; }, page.kept(), in, 1280, 720);
        };
        auto row = [&](size_t i) { return *std::find_if(view.places().begin(), view.places().end(), [&](auto& p) { return p.object == i + 2; }); };
        auto sees = [&](const char* words) { return std::any_of(drawn.begin(), drawn.end(), [&](auto& s) { return s.text == words; }); };
        turn(), turn();
        CHECK(same(row(0).y, 260) && sees("Row 3") && !sees("Row 4") && std::all_of(drawn.begin(), drawn.end(), [](auto& s) { return s.cut[2] > s.cut[0] && s.cut[3] <= 720; }))
        turn({.x = 640, .y = 300, .wheel = -1}), turn();
        CHECK(same(row(0).y, 200) && sees("Row 1") && !sees("Row 0") && sees("Row 5"))
        turn({.x = 640, .y = 240}), turn({.x = 640, .y = 240, .down = true}), turn({.x = 640, .y = 240}); // A row is here, but the list has cut it.
        CHECK(!row(0).control->clicks && !row(1).control->clicks)
        turn({.x = 100, .y = 300, .wheel = -1}), turn();
        CHECK(same(row(0).y, 200)) // Not over the list.
        turn({.x = 640, .y = 300, .wheel = -50}), turn();
        CHECK(same(row(9).y + 40, 460 - 8) && sees("Row 9"))
        for (int i = 0; i < 12; i++)
            turn({.along = 1}), turn();
        turn({.x = 785, .y = 270}), turn({.x = 640, .y = 300, .wheel = 50}), turn(); // The bar: 200 of 500 are seen.
        turn({.x = 785, .y = 270}), turn({.x = 785, .y = 270, .down = true}), turn({.x = 785, .y = 310, .down = true}), turn({.x = 900, .y = 310, .down = true}), turn({.x = 900, .y = 310, .down = true});
        const auto moved = row(0).y;
        CHECK(moved < 180 && moved > 140)
        turn({.x = 900, .y = 310}), turn({.x = 900, .y = 400}), turn();
        CHECK(same(row(0).y, moved) && !row(2).control->clicks)
        for (int i = 0; i < 12; i++)
            turn({.along = 1}), turn();
        const auto at = row(view.focused() - 2);
        CHECK(at.y >= 260 && at.y + 40 <= 460) // The keys take the list along.
    }
    // The keys.
    frame({.across = 1});
    CHECK(same(parts.kept("speed"), 1.1f))
    frame({.along = 1});
    CHECK(screen.focused() == toggle && !parts.on(4))
    frame({.accept = true});
    CHECK(parts.on(4))
    frame({.along = 1});
    CHECK(screen.focused() == button)
    frame({.along = 1});
    CHECK(screen.focused() == slider)
    // The mouse: a drag that leaves the slider, a click, and one that ends elsewhere.
    frame({.x = 640, .y = 210});
    frame({.x = 640, .y = 210, .down = true});
    CHECK(same(parts.kept("speed"), 1))
    frame({.x = 900, .y = 500, .down = true});
    CHECK(same(parts.kept("speed"), 2))
    frame({.x = 900, .y = 500});
    auto t = at(toggle);
    frame({.x = t.x + 5, .y = t.y + 5, .down = true});
    frame({.x = t.x + 5, .y = 5});
    CHECK(parts.on(4))
    frame({.x = t.x + 5, .y = t.y + 5, .down = true});
    frame({.x = t.x + 5, .y = t.y + 5});
    CHECK(!parts.on(4))
    parts.keep("speed", .5f); // From a script.
    frame();
    CHECK(same(at(slider).control->value, .5f))
    std::vector<size_t> all(l.objects.size());
    std::iota(all.begin(), all.end(), size_t(0));
    auto memory = parts.memory(all);
    frame({.accept = true}); // The toggle still has the focus.
    CHECK(parts.on(4))
    frame({.along = 1});
    frame({.accept = true});
    CHECK(parts.on(5)) // For one step.
    frame();
    CHECK(!parts.on(5) && !screen.menu() && parts.on(4))
    frame({.screen = true});
    frame({.back = true});
    frame();
    CHECK(!screen.menu())
    // A saved game has the menu open and the lamp off.
    Physics again(l);
    Components later(again, parts.kept(), &memory);
    auto shown = screen.frame(later.controls(), [&](size_t i) { return later.object(i).parent; }, later.kept(), {}, width, height);
    CHECK(screen.menu() && at(toggle).control->value == 0 && same(at(slider).control->value, .5f))
    l.objects[button].components[0].text = std::string(1001, 'a');
    CHECK(rejects([&] { l.validate(); }))
    std::cout << "Screens passed\n";
    return 0;
}
static int navigation() {
    // Two rooms with a wall between them. The near doorway is at x = 0 and the far one at x = 7.
    Level l;
    auto solid = [&](const char* name, Vec3 at, Vec3 size, std::vector<Component> parts = {}) {
        l.objects.push_back(thing(name, at, size, Body::Fixed, std::move(parts)));
        return l.objects.size() - 1;
    };
    solid("Floor", {0, -.5f, 0}, {20, 1, 20});
    solid("Wall 1", {-5.5f, 1.5f, 0}, {9, 3, .5f}), solid("Wall 2", {3.5f, 1.5f, 0}, {5, 3, .5f}), solid("Wall 3", {9, 1.5f, 0}, {2, 3, .5f});
    auto door = solid("Door", {0, 1.5f, 0}, {2, 3, .3f}, {{"Move", {{"y", 4}, {"seconds", .5f}, {"channel", 1}}}, {"Obstacle", {}}});
    for (int k = 0; k < 5; k++) // Stairs to a platform of 1.5 m, and a hole to an island.
        solid("Stair", {-9 + .5f * k, .15f * (k + 1), 7}, {.5f, .3f * (k + 1), 3});
    solid("Platform", {-5, .75f, 7}, {3, 1.5f, 3}), solid("Island", {0, .75f, 8}, {2, 1.5f, 2});
    Object goal, area;
    goal.name = "Goal", goal.model = "", goal.transform.position = {0, 0, 5};
    area.name = "Area", area.model = "", area.transform.position = {0, 2, 0};
    area.components = {{"Navigation", {{"width", 22}, {"depth", 22}, {"height", 8}}}};
    l.objects.push_back(goal), l.objects.push_back(area);
    auto agent = solid("Agent", {0, .9f, -5}, {.5f, 1.8f, .5f}, {{"Agent", {{"speed", 4}, {"stop", .5f}, {"arrived", 9}}, "", "Goal"}});
    Object link;
    link.name = "Link", link.model = "", link.transform.position = {-3.9f, 1.5f, 7.5f}, link.components = {{"Link", {{"x", 3.7f}, {"z", .5f}, {"channel", 2}}}};
    l.objects.push_back(link);
    l.validate();
    savePrefab(l, int(agent), "feature-agent.prefab");
    CHECK(loadPrefab("feature-agent.prefab")[0].components == l.objects[agent].components)
    fs::remove("feature-agent.prefab");

    Physics physics(l);
    Components parts(physics);
    CHECK(parts.running() == 5)
    auto& nav = *parts.navigation();
    auto run = [&](float seconds) { for (int i = 0; i < int(seconds * 120); i++) parts.step(1 / 120.f); };
    auto span = [](const Route& r) { float d = 0; for (size_t i = 1; i < r.points.size(); i++) d += length(r.points[i].at - r.points[i - 1].at); return d; };
    run(1 / 60.f);
    auto around = nav.route({0, 0, -5}, {0, 0, 5}); // The door is closed.
    CHECK(around.complete && span(around) > 16 && span(around) < 20)
    for (size_t i = 1; i < around.points.size(); i++) // Away from all walls, on the whole way.
        for (float k = 0; k <= 1; k += .02f) {
            auto p = around.points[i - 1].at + (around.points[i].at - around.points[i - 1].at) * k;
            for (auto [low, high] : {std::pair{-10.f, 1.f}, {1.f, 6.f}, {8.f, 10.f}, {-1.f, 1.f}})
                CHECK(std::hypot(std::max({low - p.x, p.x - high, 0.f}), std::max(std::abs(p.z) - (low == -1 ? .15f : .25f), 0.f)) > .3f)
        }
    run(1);
    const auto before = physics.position(agent);
    CHECK(before.x > 2 && !parts.on(9)) // On its way to the far doorway.
    parts.send(1, true);                // The door goes up, and the agent turns around when that is shorter.
    run(.6f);
    auto through = nav.route({0, 0, -5}, {0, 0, 5});
    CHECK(through.complete && std::abs(span(through) - 10) < .2f && through.points.size() == 2)
    parts.send(1, false);
    run(.6f);
    CHECK(span(nav.route({0, 0, -5}, {0, 0, 5})) > 16)
    run(5);
    auto end = physics.position(agent);
    CHECK(length(end - Vec3{0, .9f, 5}) < .65f && parts.on(9))
    parts.move(l.objects.size() - 4, {5, 0, 5}, {}); // The goal goes away.
    run(.5f);
    CHECK(!parts.on(9))
    run(2);
    CHECK(length(physics.position(agent) - Vec3{5, .9f, 5}) < .65f && parts.on(9))
    // Up the stairs, but not up the side. The island needs the link.
    auto up = nav.route({-9, 0, 3}, {-5, 1.5f, 7});
    CHECK(up.complete && std::abs(up.points.back().at.y - 1.5f) < .01f)
    auto lost = nav.route({-9, 0, 3}, {0, 1.5f, 8});
    CHECK(!lost.complete && !lost.points.empty())
    parts.send(2, true);
    run(1 / 60.f);
    auto over = nav.route({-9, 0, 3}, {0, 1.5f, 8});
    CHECK(over.complete && std::count_if(over.points.begin(), over.points.end(), [](auto& p) { return p.link; }) == 1)
    CHECK(nav.route({0, 1.5f, 8}, {-9, 0, 3}).complete && nav.route({0, 30, 0}, {0, 0, 5}).points.empty())
    physics.enable(door, false); // Gone: the way is free.
    run(1 / 60.f);
    CHECK(nav.route({0, 0, -5}, {0, 0, 5}).points.size() == 2)

    // An agent goes to the player, and a loose crate in the only doorway stops it.
    Level n;
    n.objects.push_back(thing("Floor", {0, -.5f, 0}, {12, 1, 12}, Body::Fixed));
    n.objects.push_back(thing("Wall 1", {-3.5f, 1.5f, 0}, {5, 3, .5f}, Body::Fixed)), n.objects.push_back(thing("Wall 2", {3.5f, 1.5f, 0}, {5, 3, .5f}, Body::Fixed));
    n.objects.push_back(thing("Crate", {4, .75f, 4}, {1.8f, 1.5f, 1}, Body::Dynamic, {{"Obstacle", {}}}));
    n.objects.push_back(thing("Area", {0, 2, 0}, {1, 1, 1}, Body::None, {{"Navigation", {{"width", 12}, {"depth", 12}}}}));
    n.objects.push_back(thing("Guard", {0, .9f, -4}, {.5f, 1.8f, .5f}, Body::Fixed, {{"Agent", {{"speed", 4}}, "", "player"}}));
    Physics yard(n);
    Components guard(yard);
    Character walker(yard, {0, 0, 4});
    auto walk = [&](float seconds) { for (int i = 0; i < int(seconds * 120); i++) guard.step(1 / 120.f, &walker); };
    walk(.5f);
    CHECK(guard.navigation()->routes.at(5).complete)
    auto crate = yard.pose(3);
    crate.position = {0, .75f, 0};
    yard.pose(3, crate);
    walk(3);
    CHECK(yard.position(5).z < -.5f && !guard.navigation()->routes.at(5).complete)
    crate.position = {4, .75f, 4}, yard.pose(3, crate);
    walk(3);
    CHECK(std::abs(length(yard.position(5) - Vec3{0, .9f, 4}) - 1) < .1f)

    // One that wants to go past the player goes around, with a map and without.
    for (const char* kind : {"Agent", "Agent off"}) {
        Level path;
        path.objects = {thing("Floor", {0, -.5f, 0}, {12, 1, 12}, Body::Fixed), thing("End", {0, .9f, 4}, {1, 1, 1}, Body::None), thing("Area", {0, 2, 0}, {1, 1, 1}, Body::None, {{"Navigation", {{"width", 12}, {"depth", 12}}}}),
                        thing("Guard", {0, .9f, -4}, {.5f, 1.8f, .5f}, Body::Fixed, {{"Agent", {{"speed", 3}, {"stop", .3f}, {"avoid", kind[5] ? 0.f : 1.f}}, "", "End"}})};
        Physics place(path);
        Components parts(place);
        Character stands(place, {0, 0, 0});
        float nearest = 100;
        for (int i = 0; i < 600; i++) {
            parts.step(1 / 120.f, &stands);
            nearest = std::min(nearest, length(flat(place.position(3))));
        }
        CHECK(length(place.position(3) - Vec3{0, .9f, 4}) < .6f && (kind[5] ? nearest < .1f : nearest > .5f))
    }

    // Terrain: around a steep hill.
    Level land;
    Object ground;
    ground.name = "Ground", ground.model = "@terrain", ground.body = Body::Fixed;
    Terrain hill(64, 32);
    for (int z = 0; z <= 64; z++)
        for (int x = 0; x <= 64; x++)
            hill.heights[size_t(x + z * 65)] = std::max(0.f, 6 - 2 * std::hypot(float(x - 32) / 2, float(z - 32) / 2));
    ground.terrain = std::make_shared<Terrain>(hill);
    land.objects.push_back(ground);
    Physics hills(land);
    auto round = walkMap(hills, land, {}, {"Navigation", {{"width", 30}, {"depth", 30}, {"height", 20}, {"radius", .35f}, {"tall", 1.8f}, {"climb", .4f}, {"slope", 45}, {"cell", .25f}}})->route({-8, 0, 0}, {8, 0, 0}, {});
    CHECK(round.complete && round.points.size() > 2)
    for (auto& p : round.points)
        CHECK(p.at.y < .5f)

    // Slopes, low ceilings, two floors above each other, and the inside of a big block.
    Level m;
    auto put = [&](Vec3 at, Vec3 size, Vec3 turn = {}) {
        auto o = thing("Block", at, size, Body::Fixed);
        o.transform.rotation = turn;
        m.objects.push_back(o);
    };
    put({0, -.5f, 0}, {30, 1, 30});
    put({-8, 1, 0}, {3, .2f, 6}, {30 * pi / 180, 0, 0}), put({-3, 1, 0}, {3, .2f, 6}, {60 * pi / 180, 0, 0});
    put({3, 1.6f, 0}, {3, .2f, 3}), put({8, 3, 0}, {4, .2f, 4}), put({0, 2.5f, 10}, {5, 5, 5});
    Physics blocks(m);
    Component settings{"Navigation", {}};
    for (auto& f : findComponent("Navigation")->fields)
        settings.values[f.name] = f.value;
    auto map = walkMap(blocks, m, {0, 4, 0}, settings);
    CHECK(map->nearest({-8, 1.2f, 0}, .5f) >= 0 && map->nearest({-3, 1.2f, 0}, .5f) < 0)
    CHECK(map->nearest({3, 0, 0}, .5f) < 0 && map->nearest({3, 1.7f, 0}, .5f) >= 0)
    CHECK(map->nearest({8, 0, 0}, .5f) >= 0 && map->nearest({8, 3.1f, 0}, .5f) >= 0)
    CHECK(map->nearest({0, 0, 10}, 1) < 0 && map->nearest({0, 5, 10}, .5f) >= 0)
    CHECK(!map->areas().empty())
    settings.values["cell"] = .05f, settings.values["width"] = 2000, settings.values["depth"] = 2000;
    CHECK(rejects([&] { walkMap(blocks, m, {}, settings); }))
    // A large scene.
    Level big;
    big.objects.push_back(thing("Ground", {0, -.5f, 0}, {100, 1, 100}, Body::Fixed));
    for (int i = 0; i < 300; i++)
        big.objects.push_back(thing("Block", {-46.f + float(i % 20) * 4.8f, 1, -46.f + float(i / 20) * 6.4f}, {3, 2, 1}, Body::Fixed));
    Physics large(big);
    settings.values["cell"] = .25f, settings.values["width"] = 100, settings.values["depth"] = 100;
    auto time = [](auto fn) {
        auto begin = std::chrono::steady_clock::now();
        fn();
        return std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - begin).count();
    };
    std::shared_ptr<WalkMap> field;
    Route far;
    const double made = time([&] { field = walkMap(large, big, {0, 4, 0}, settings); }), found = time([&] { far = field->route({-49, 0, -49}, {49, 0, 49}, {}); });
    CHECK(far.complete)
    std::cout << "100 x 100 m: " << field->size() << " cells in " << made << " ms, a way across in " << found << " ms\nNavigation passed\n";
    return 0;
}
static int stories() {
    using Kind = Story::Kind;
    // The file: all kinds, quotes and lines come back, and wrong files are refused.
    Story s;
    for (int k = 0; k < int(Kind::Count); k++)
        s.add(Kind(k), float(k) * 10, -5);
    s.find(2)->text = "Say \"go\"\nnow {coins}", s.find(1)->ways[0].to = 2, s.find(3)->ways[1].to = 8;
    CHECK(Story::parse(s.text()).text() == s.text() && s.nodes.size() == size_t(Kind::Count) && s.find(9)->ways.empty() && s.find(3)->ways.size() == 2)
    s.remove(10), s.remove(9), s.remove(8);
    CHECK(!s.find(8) && s.find(3)->ways[1].to == 0 && s.add(Kind::Say, 0, 0).id == 8)
    CHECK(rejects([&] { Story::parse("story 1\nnode 1 start 0 0 0 0 \"\" \"\"\nway 2 \"\"\nnode 2 note 0 0 0 0 \"\" \"\"\n"); })) // Nothing goes to a note.
    for (auto text : {"", "story 2\n", "story 1\n", "story 1\nnode 1 start 0 0 0 0 \"\" \"\"\n", "story 1\nnode 1 start 0 0 0 0 \"\" \"\"\nway 7 \"\"\n",
                      "story 1\nnode 1 start 0 0 0 0 \"\" \"\"\nway 0 \"\"\nnode 1 say 0 0 0 0 \"\" \"\"\nway 0 \"\"\n", "story 1\nnode 1 start 0 0 0 0 \"\" \"\"\nway 0 \"\"\nnode 2 wait 0 0 1 99 \"\" \"\"\nway 0 \"\"\n"})
        CHECK(rejects([&] { Story::parse(text); }))
    // A game: words, an answer, a goal that is a checkpoint, a number, a channel, an object that hides.
    Story t;
    for (auto kind : {Kind::Start, Kind::Say, Kind::Choose, Kind::Goal, Kind::Change, Kind::Check, Kind::Change, Kind::Object, Kind::Wait, Kind::Say})
        t.add(kind, 0, 0);
    auto to = [&](int from, int way, int next) { t.find(from)->ways[way].to = next; };
    to(1, 0, 2), to(2, 0, 3), to(3, 0, 10), to(3, 1, 4), to(4, 0, 5), to(5, 0, 6), to(6, 0, 7), to(6, 1, 10), to(7, 0, 8), to(8, 0, 9), to(9, 0, 10);
    t.find(2)->object = "Mira", t.find(2)->text = "Hello";
    t.find(4)->object = "Place", t.find(4)->text = "Go there";
    t.find(5)->mode = 1, t.find(5)->value = 5, t.find(6)->value = 5;
    t.find(7)->mode = 2, t.find(7)->value = 3;
    t.find(8)->mode = 1, t.find(8)->object = "Lamp";
    t.find(9)->value = .5f, t.find(10)->text = "End";
    const auto file = fs::absolute("feature-test.story").string();
    t.save(file);
    Level l;
    l.objects = {thing("Floor", {0, -.5f, 0}, {40, 1, 40}, Body::Fixed), thing("Lamp", {0, 5, 0}, {1, 1, 1}, Body::None), thing("Place", {5, 0, 0}, {1, 1, 1}, Body::None),
                 thing("Tale", {}, {1, 1, 1}, Body::None, {{"Story", {}, file}})};
    CHECK(storyProblem(t, *t.find(4), l).empty() && !storyProblem(t, *t.find(3), l).size())
    t.find(4)->object = "Moon";
    CHECK(storyProblem(t, *t.find(4), l) == "No object named Moon")
    Physics physics(l);
    Character walker(physics, {0, 0, 0});
    Interface screen;
    auto play = [&](Components& parts, int steps, ScreenInput in = {}) {
        std::vector<ScreenShape> shapes;
        for (int i = 0; i < steps; i++) {
            shapes = screen.frame(parts.controls(), [&](size_t k) { return parts.object(k).parent; }, parts.kept(), i ? ScreenInput{} : in, 1280, 720);
            parts.step(1 / 60.f, &walker);
        }
        return shapes;
    };
    auto says = [](const std::vector<ScreenShape>& shapes, const std::string& words) {
        return std::any_of(shapes.begin(), shapes.end(), [&](auto& s) { return s.text.starts_with(words); });
    };
    { // Her voice begins with the words, once, and stops with them.
        auto told = t;
        told.find(2)->voice = "Hello voice";
        CHECK(Story::parse(told.text()).text() == told.text() && storyProblem(told, *told.find(2), l) == "No sound on an object named Hello voice")
        CHECK(rejects([&] { Story::parse("story 1\nvoice \"x\"\nnode 1 start 0 0 0 0 \"\" \"\"\nway 0 \"\"\n"); }))
        const auto spoken = fs::absolute("feature-voice.story").string();
        told.save(spoken);
        auto loud = l;
        loud.objects.back().components[0].file = spoken;
        loud.objects.push_back(thing("Hello voice", {}, {1, 1, 1}, Body::None));
        loud.objects.back().sound = {.file = "hello.wav", .start = SoundSource::Start::Script};
        CHECK(storyProblem(told, *told.find(2), loud).empty())
        Physics other(loud);
        Components parts(other);
        Interface own;
        auto frame = [&](ScreenInput in = {}) {
            own.frame(parts.controls(), [&](size_t k) { return parts.object(k).parent; }, parts.kept(), in, 1280, 720), parts.step(1 / 60.f);
            return parts.sounds();
        };
        std::vector<Components::Heard> heard;
        for (int i = 0; i < 5; i++)
            for (auto& h : frame())
                heard.push_back(h);
        CHECK(heard.size() == 1 && heard[0].object == 4 && heard[0].volume == 1 && heard[0].from == 0)
        { // A saved game goes on in the middle of the words.
            std::vector<size_t> all(loud.objects.size());
            std::iota(all.begin(), all.end(), size_t(0));
            const auto memory = parts.memory(all);
            Physics here(loud);
            Components later(here, parts.kept(), &memory);
            const auto voices = later.sounds();
            CHECK(voices.size() == 1 && voices[0].object == 4 && voices[0].from > .03f && voices[0].from < .1f)
        }
        heard.clear();
        for (int i = 0; i < 4; i++)
            for (auto& h : frame({.accept = i == 0}))
                heard.push_back(h);
        CHECK(heard.size() == 1 && heard[0].volume == 0)
        fs::remove(spoken);
    }
    { // With a picture of Mira, the words are beside it.
        auto seen = l;
        seen.objects.push_back(thing("Mira", {}, {1, 1, 1}, Body::None, {{"Portrait", {}, "mira.png"}}));
        Physics other(seen);
        Components parts(other);
        Interface own;
        std::vector<ScreenShape> shapes;
        for (int i = 0; i < 3; i++)
            shapes = own.frame(parts.controls(), [&](size_t k) { return parts.object(k).parent; }, parts.kept(), {}, 1280, 720), parts.step(1 / 60.f);
        auto find = [&](const char* words) { return *std::find_if(shapes.begin(), shapes.end(), [&](auto& s) { return s.text == words; }); };
        const auto face = find("mira.png"), words = find("Hello");
        CHECK(face.kind == ScreenShape::Kind::Picture && face.w == 128 && face.h == 128 && face.x >= 190 && face.x + face.w < words.x && words.x + words.w <= 1090 && face.y + face.h <= 720)
    }
    Components::Memory memory;
    std::map<std::string, float> kept;
    {
        Components parts(physics);
        auto shapes = play(parts, 3);
        CHECK(screen.menu() && says(shapes, "Mira") && says(shapes, "Hello") && says(shapes, "Continue") && parts.kept("story Tale") == 2)
        for (auto& p : screen.places())
            CHECK(p.x >= 0 && p.y >= 0 && p.x + p.w <= 1280 && p.y + p.h <= 720)
        shapes = play(parts, 3, {.accept = true});
        CHECK(says(shapes, "Yes") && says(shapes, "No"))
        play(parts, 2, {.along = 1});
        shapes = play(parts, 3, {.accept = true});
        CHECK(!screen.menu() && says(shapes, "Go there   5 m") && parts.kept("story Tale") == 4 && !parts.checkpoint())
        std::vector<size_t> all{0, 1, 2, 3};
        memory = parts.memory(all), kept = parts.kept();
    }
    {
        Components parts(physics, kept, &memory); // It goes on where it was.
        CHECK(says(play(parts, 2), "Go there") && parts.kept("story Tale") == 4)
        walker.place({4.5f, 0, 0});
        for (int i = 0; i < 10; i++)
            walker.move({0, -1, 0}, 1 / 60.f), play(parts, 1);
        CHECK(parts.checkpoint() && parts.checkpoint()->x > 4 && parts.kept("coins") == 5 && parts.on(3) && parts.controls().empty())
        CHECK(parts.hidden().contains(1))
        CHECK(says(play(parts, 40), "End"))
        play(parts, 3, {.accept = true});
        CHECK(parts.kept("story Tale") == -1 && !screen.menu() && parts.on(3))
        Components again(physics, parts.kept());
        play(again, 3);
        CHECK(!screen.menu() && again.kept("coins") == 5) // once
    }
    { // Through the Exit of an object, without a touch.
        Story last;
        last.add(Kind::Start, 0, 0).ways[0].to = 2;
        auto& go = last.add(Kind::Object, 0, 0);
        go.mode = 4, go.object = "Lamp";
        CHECK(storyProblem(last, go, l) == "Lamp has no Exit" && Story::parse(last.text()).text() == last.text())
        last.save(file);
        auto with = l;
        with.objects[1].components = {{"Exit", {{"start", 2}}, "Next.level"}}, with.objects[1].body = Body::Fixed, with.objects[1].trigger = true;
        CHECK(storyProblem(last, go, with).empty())
        Physics here(with);
        Components parts(here);
        play(parts, 3);
        CHECK(parts.leaving() && parts.leaving()->level == "Next.level" && parts.leaving()->start == 2 && parts.kept("story Tale") == -1)
    }
    // A story that never waits stops with an error, and the game goes on.
    Story round;
    round.add(Kind::Start, 0, 0).ways[0].to = 2;
    round.add(Kind::Change, 0, 0).ways[0].to = 2;
    round.save(file);
    Components parts(physics);
    play(parts, 3);
    CHECK(parts.controls().empty())
    fs::remove(file);
    std::cout << "Stories passed\n";
    return 0;
}
static int flatLevels() {
    TileMap map;
    CHECK(map.text().empty() || TileMap(map.text()).boxes().empty())
    for (int x = -3; x < 5; x++)
        map.set(x, -1, 1), map.set(x, -2, 4095);
    map.set(2, 3, 70), map.set(9, 9, 5), map.set(9, 9, 0);
    const TileMap again(map.text());
    CHECK(again.at(-3, -1) == 1 && again.at(4, -2) == 4095 && again.at(2, 3) == 70 && !again.at(5, -1) && !again.at(9, 9) && !again.at(-1000, 1000))
    CHECK(again.width == 8 && again.height == 6 && again.left == -3 && again.bottom == -2 && again.text() == map.text())
    int covered = 0;
    for (auto& b : again.boxes())
        covered += b.width * b.height;
    CHECK(covered == 17 && again.boxes().size() == 2)
    CHECK(rejects([] { TileMap("0 0 5000 5000 00"); }) && rejects([] { TileMap("0 0 2 1 00"); }) && rejects([] { TileMap("0 0 1 1 0*"); }) && rejects([] { TileMap("x"); }))
    CHECK(rejects([&] { map.set(1 << 20, 0, 1); }) && map.text() == again.text())

    // A floor of tiles from x = 0 to 20 with a wall at 15, and a player, a ball and a box.
    TileMap floor;
    for (int x = 0; x < 20; x++)
        floor.set(x, -1, 1);
    for (int y = 0; y < 6; y++)
        floor.set(15, y, 1);
    auto make = [&](Plane plane) {
        auto level = flatLevel(plane);
        level.objects.push_back(thing("Ground", {}, {1, 1, 1}, Body::Fixed, {{"Tiles", {{"columns", 8}}, "", floor.text()}}));
        level.objects.push_back(thing("Player", {3, .5f, 0}, {1, 1, 1}, Body::None, {{"Sprite", {{"columns", 8}, {"face", 1}}}, {"SpriteAnimation", {{"first", 2}, {"last", 5}, {"when", 2}}}, {"Player2D", {}}, {"Camera2D", {{"right", 20}}}}));
        level.objects.push_back(thing("Box", {8, 3, 0}, {1, 1, 1}, Body::Dynamic, {{"Sprite", {}}}));
        level.objects.back().transform.rotation = {0, 0, .4f};
        for (auto& o : level.objects)
            o.model = "@square";
        return level;
    };
    auto level = make(Plane::Side);
    const auto file = fs::temp_directory_path() / "aqua-flat.level";
    level.save(file);
    const auto loaded = Level::load(file);
    CHECK(loaded.plane == Plane::Side && loaded.objects[0].components[0].text == floor.text())
    level.plane = Plane::None, level.save(file);
    CHECK(Level::load(file).plane == Plane::None)
    level.plane = Plane::Side;
    fs::remove(file);

    auto marks = level;
    auto start = playerStart(marks);
    CHECK(start && std::abs(start->position.x - 3) < .001f && std::abs(start->position.y) < .01f)
    Physics physics(level);
    Components parts(physics);
    FlatPlayer player(level);
    std::optional<Character> body;
    player.enter(body, physics, physics.standing(start->position));
    Vec3 velocity{};
    float top = 0;
    auto go = [&](int steps, float side, float ahead, bool jump, bool held) {
        for (int i = 0; i < steps; i++) {
            velocity = player.walk(*body, velocity, side, ahead, false, jump && !i, held, 1 / 120.f);
            physics.step(1 / 120.f), parts.step(1 / 120.f, &*body);
            top = std::max(top, body->feet().y);
        }
    };
    go(60, 0, 0, false, false);
    CHECK(body->grounded() && std::abs(body->feet().y) < .05f)
    go(10, 0, 0, false, false), go(90, 0, 0, true, true);
    CHECK(top > 2.9f && top < 3.7f)
    top = 0, go(90, 0, 0, true, false);
    CHECK(top > .3f && top < 2.5f) // A short press.
    go(120, 1, 0, false, false);
    CHECK(body->feet().x > 6 && std::abs(body->feet().z) < .001f && std::abs(body->feet().y) < .05f)
    auto poses = physics.matrices();
    CHECK(std::abs(poses[1].m[12] - body->feet().x) < .1f)
    const auto camera = *parts.view(&*body, 0, 0, 70, 1.f);
    CHECK(camera.ortho > 0 && camera.target.x >= 5.9f && camera.target.x <= 14.1f)
    auto pictures = parts.pictures(poses, camera, 1.f);
    CHECK(pictures.size() == 3)
    CHECK(std::abs(physics.matrices()[2].m[14]) < .001f && std::abs(std::abs(poses[2].m[10]) - 1) < .001f) // The box stays in the plane, and turns only in it.
    CHECK(poses[2].m[13] > .3f && poses[2].m[13] < 1.2f)
    go(900, 1, 0, false, false);
    CHECK(body->feet().x < 15 && body->feet().x > 9) // The wall holds the player, and the box the player pushes.

    auto over = make(Plane::Above);
    Physics field(over);
    Components others(field);
    FlatPlayer walker(over);
    walker.enter(body, field, {3, 2, 0});
    velocity = {};
    for (int i = 0; i < 120; i++) {
        velocity = walker.walk(*body, velocity, 0, 1, false, true, true, 1 / 120.f);
        field.step(1 / 120.f), others.step(1 / 120.f, &*body);
    }
    CHECK(body->feet().y > 5 && std::abs(body->feet().x - 3) < .01f && std::abs(field.matrices()[2].m[13] - 3) < .01f) // Nothing falls.
    for (int i = 0; i < 300; i++)
        velocity = walker.walk(*body, velocity, 0, -1, false, false, false, 1 / 120.f);
    CHECK(body->feet().y > -.1f && body->feet().y < 1.f) // The tiles hold the player here also.

    // Slopes up and down, a floor of OneWay tiles over the end, and a tilted OneWay board far away.
    TileMap hill, deck;
    for (int x = 0; x < 30; x++)
        hill.set(x, -1, 1);
    hill.set(6, 0, 3), hill.set(7, 0, 1), hill.set(7, 1, 3), hill.set(8, 0, 1), hill.set(8, 1, 1), hill.set(9, 0, 1), hill.set(9, 1, 4), hill.set(10, 0, 4);
    for (int x = 14; x < 19; x++)
        deck.set(x, 2, 1);
    auto rough = flatLevel(Plane::Side);
    rough.objects.push_back(thing("Hill", {}, {1, 1, 1}, Body::Fixed, {{"Tiles", {{"columns", 8}, {"rises", 2}, {"falls", 3}}, "", hill.text()}}));
    rough.objects.push_back(thing("Deck", {}, {1, 1, 1}, Body::Fixed, {{"Tiles", {{"columns", 8}}, "", deck.text()}, {"OneWay"}}));
    rough.objects.push_back(thing("Player", {3, .5f, 0}, {1, 1, 1}, Body::None, {{"Sprite"}, {"Player2D"}}));
    rough.objects.push_back(thing("Board", {24, 2, 0}, {4, .2f, 1}, Body::Fixed, {{"OneWay"}}));
    rough.objects.back().transform.rotation = {0, 0, -.35f};
    for (auto& o : rough.objects)
        o.model = "@square";
    const auto ground = SolidTiles(rough.objects[0].components[0]);
    CHECK(ground.slopes.size() == 4 && ground.slopes[0].right == 1 && ground.slopes[1].right == 0)
    CHECK(colliderEdges(rough.objects[0]).size() == 4 * 6 + ground.boxes.size() * 8)
    Physics land(rough);
    Components rest(land);
    FlatPlayer climber(rough);
    climber.enter(body, land, {3, 0, 0});
    velocity = {};
    float highest = 0;
    int flying = 0;
    auto climb = [&](int steps, float side, float ahead, bool jump) {
        highest = -100, flying = 0;
        for (int i = 0; i < steps; i++) {
            velocity = climber.walk(*body, velocity, side, ahead, false, jump && !i, jump, 1 / 120.f);
            land.step(1 / 120.f), rest.step(1 / 120.f, &*body);
            highest = std::max(highest, body->feet().y), flying += !body->grounded();
        }
    };
    climb(120, 1, 0, false);
    CHECK(highest > 1.9f && highest < 2.15f && body->feet().x > 7.5f)
    climb(60, 0, 0, false);
    const auto rests = body->feet();
    climb(120, 0, 0, false);
    CHECK(length(body->feet() - rests) < .02f) // It does not slide.
    climb(120, 1, 0, false);
    CHECK(flying < 12 && body->feet().x > 11 && std::abs(body->feet().y) < .05f) // Down with its feet on the slope.
    body->place({16, 0, 0}), velocity = {}, climb(30, 0, 0, false);
    climb(150, 0, 0, true);
    CHECK(highest > 3.05f && std::abs(body->feet().y - 3) < .05f && body->grounded()) // From below, through it.
    climb(60, 0, -1, false);
    CHECK(std::abs(body->feet().y - 3) < .05f) // Down alone does nothing.
    climb(150, 0, -1, true);
    CHECK(highest < 3.05f && std::abs(body->feet().y) < .05f && body->grounded())
    climb(150, 0, -1, true);
    CHECK(highest > 2 && std::abs(body->feet().y - 3) < .05f) // A solid floor: a jump, and up again.
    body->place({12, 0, 0}), velocity = {}, climb(120, 1, 0, false);
    CHECK(body->feet().x > 17 && std::abs(body->feet().y) < .05f) // Walks below it.
    body->place({24, 0, 0}), velocity = {}, climb(30, 0, 0, false);
    climb(150, 0, 0, true);
    CHECK(highest > 2.1f && body->feet().y > 2 && body->feet().y < 2.6f && body->grounded())
    climb(150, 0, -1, true);
    CHECK(std::abs(body->feet().y) < .05f)

    { // Slopes over two tiles, one tile high.
        TileMap low;
        for (int x = 0; x < 30; x++)
            low.set(x, -1, 1);
        low.set(6, 0, 3), low.set(7, 0, 4), low.set(8, 0, 1), low.set(9, 0, 5), low.set(10, 0, 6);
        auto gentle = flatLevel(Plane::Side);
        gentle.objects = {rough.objects[0], rough.objects[2]};
        gentle.objects[0].components[0] = {"Tiles", {{"columns", 8}, {"gentle_rises", 2}, {"gentle_falls", 4}}, "", low.text()};
        const auto solid = SolidTiles(gentle.objects[0].components[0]);
        CHECK(solid.slopes.size() == 4 && solid.slopes[0].corners().size() == 3 && solid.slopes[1].corners().size() == 4 && solid.slopes[1].left == .5f && solid.slopes[2].left == 1)
        CHECK(colliderEdges(gentle.objects[0]).size() == 2 * (3 + 4 + 4 + 3) + solid.boxes.size() * 8)
        Physics hills(gentle);
        FlatPlayer hiker(gentle);
        std::optional<Character> feet;
        hiker.enter(feet, hills, {4, 0, 0});
        Vec3 way{};
        float most = 0, worst = 0;
        int off = 0;
        for (int i = 0; i < 180; i++) {
            way = hiker.walk(*feet, way, 1, 0, false, false, false, 1 / 120.f), hills.step(1 / 120.f);
            const auto at = feet->feet();
            most = std::max(most, at.y), off += !feet->grounded();
            if (at.x > 6.5f && at.x < 7.5f) // Half as steep as the other slopes. Its body is wide, so it stands a little higher.
                worst = std::max(worst, std::abs(at.y - (at.x - 6) / 2));
        }
        CHECK(most > .98f && most < 1.1f && worst < .2f && off < 12 && feet->feet().x > 11 && std::abs(feet->feet().y) < .05f)
    }

    // Pictures 9 to 11, 17 to 19 and 25 to 27 of a sheet with 8 columns are a block with edges.
    Component edged{"Tiles", {{"columns", 8}, {"edges", 9}, {"rises", 3}}};
    TileMap island;
    for (int y = 0; y < 3; y++)
        for (int x = 0; x < 4; x++)
            island.set(x, y, 19);
    island.set(-1, 2, 4), island.set(6, 0, 10), island.set(8, 0, 6), island.set(9, 0, 28);
    auto expect = [&](std::initializer_list<std::array<int, 3>> all) {
        for (auto [x, y, tile] : all)
            if (island.at(x, y) != tile + 1)
                return false;
        return true;
    };
    island.fitEdges(edged);
    CHECK(expect({{0, 2, 10}, {1, 2, 10}, {3, 2, 11}, {0, 1, 17}, {2, 1, 18}, {3, 1, 19}, {0, 0, 25}, {1, 0, 26}, {3, 0, 27}, {6, 0, 10}, {-1, 2, 3}, {8, 0, 5}, {9, 0, 10}}))
    island.set(1, 2, 0), island.set(1, 1, 0), island.fitEdges(edged);
    CHECK(expect({{0, 2, 11}, {0, 1, 18}, {2, 1, 17}, {2, 2, 9}, {1, 0, 10}, {0, 0, 25}}))
    const auto kept = island.text();
    edged.values["edges"] = 6, island.fitEdges(edged), edged.values["edges"] = -1, island.fitEdges(edged);
    CHECK(island.text() == kept) // Three columns do not fit, and none.

    { // Pictures 12, 13, 20 and 21 go around a hole. Ground with a hole in the middle, and a slope that leans on a corner.
        Component inner{"Tiles", {{"columns", 8}, {"edges", 9}, {"corners", 12}, {"gentle_rises", 30}}};
        TileMap ring;
        for (int y = 0; y < 5; y++)
            for (int x = 0; x < 5; x++)
                ring.set(x, y, x == 2 && y == 2 ? 0 : 19);
        ring.fitEdges(inner);
        CHECK(ring.at(1, 3) == 13 && ring.at(3, 3) == 14 && ring.at(1, 1) == 21 && ring.at(3, 1) == 22 && ring.at(2, 3) == 27 && ring.at(2, 1) == 11 && ring.at(0, 0) == 26)
        ring.set(2, 2, 13), ring.fitEdges(inner); // Painted with a corner. The hole is closed.
        CHECK(ring.at(1, 3) == 19 && ring.at(2, 2) == 19 && ring.at(3, 1) == 19)
        ring.set(1, 4, 31), ring.set(2, 4, 32), ring.set(0, 4, 0), ring.fitEdges(inner);
        CHECK(ring.at(1, 4) == 31 && ring.at(2, 4) == 32 && ring.at(1, 3) == 22 && ring.at(3, 4) == 11 && ring.at(2, 3) == 19)
    }

    // Hurt and Checkpoint tell the program.
    auto trap = make(Plane::Side);
    trap.objects.push_back(thing("Spikes", {6, .5f, 0}, {1, 1, 1}, Body::Fixed, {{"Hurt", {}}}));
    trap.objects.push_back(thing("Flag", {4.5f, .5f, 0}, {1, 1, 1}, Body::Fixed, {{"Checkpoint", {}}}));
    trap.objects[3].trigger = trap.objects[4].trigger = true;
    Physics danger(trap);
    Components told(danger);
    FlatPlayer runner(trap);
    runner.enter(body, danger, {3, 0, 0});
    velocity = {};
    bool back = false;
    for (int i = 0; i < 240 && !back; i++) {
        velocity = runner.walk(*body, velocity, 1, 0, false, false, false, 1 / 120.f);
        danger.step(1 / 120.f), told.step(1 / 120.f, &*body);
        back = told.sentBack();
    }
    CHECK(back && !told.sentBack() && told.checkpoint() && told.checkpoint()->x > 3.5f && told.checkpoint()->x < 5.5f)
    std::cout << "2D passed\n";
    return 0;
}
// Plays the two games that a new 2D project can begin with, to the end.
static int flatGames(const fs::path& assets) {
    struct Way {
        float x, y;             // y: from above only.
        bool jump = false;
        std::string wait = {};  // First wait until this object is at x between low and high.
        float low = 0, high = 0;
    };
    const std::vector<Way> side{{5, 0}, {7.5f, 0, true}, {8.7f, 0}, {12.5f, 0, true}, {14.5f, 0}, {19, 0, true}, {20.3f, 0}, {22, 0, true}, {23.9f, 0}, {24, 0, true}, {26.5f, 0}, {28.5f, 0, true}, {30.3f, 0},
                                {32.7f, 0, false, "Lift", 32.4f, 32.6f}, {38, 0, true, "Lift", 35.4f, 35.6f}, {40, 0, false, "Slime", 43.5f, 45}, {42.5f, 0, true}, {43.7f, 0}, {48, 0, true}, {58, 0}};
    const std::vector<Way> above{{0, 8.5f}, {1.5f, 8.5f}, {-10.5f, 8.5f}, {-10.5f, -5.5f}, {-8.5f, -5.5f}, {-8.5f, -.5f}, {10.5f, -.5f}, {10.5f, -7.5f}, {10.5f, -.5f}, {7.5f, -.5f}, {7.5f, 5.5f}};
    for (const char* name : {"Platformer", "Above"}) {
        const auto level = Level::load(assets / "flat" / (std::string(name) + ".level"));
        auto marks = level;
        Physics physics(level);
        Components parts(physics);
        FlatPlayer player(level);
        std::optional<Character> body;
        player.enter(body, physics, physics.standing(playerStart(marks)->position));
        Vec3 velocity{};
        const bool falls = level.plane == Plane::Side;
        auto& ways = falls ? side : above;
        size_t leg = 0;
        int step = 0, air = -1; // Since the jump.
        for (; leg < ways.size() && step < 120 * 90; step++) {
            auto& way = ways[leg];
            const auto feet = body->feet();
            bool go = true;
            if (air < 0 && !way.wait.empty()) {
                const auto at = std::find_if(level.objects.begin(), level.objects.end(), [&](auto& o) { return o.name == way.wait; }) - level.objects.begin();
                const float x = physics.matrices()[at].m[12];
                go = x > way.low && x < way.high;
            }
            if (go && air < 0 && (body->grounded() || !falls))
                air = 0;
            const float dx = way.x - feet.x, dy = way.y - feet.y;
            auto toward = [&](float d) { return air < 0 || std::abs(d) < .05f ? 0.f : std::clamp(d * 4, -1.f, 1.f); };
            velocity = player.walk(*body, velocity, toward(dx), falls ? 0 : toward(dy), false, way.jump && !air, way.jump, 1 / 120.f);
            physics.step(1 / 120.f), parts.step(1 / 120.f, &*body);
            if (parts.sentBack() || body->feet().y < player.bottom) {
                std::cerr << name << ": lost on the way to " << way.x << " at " << body->feet().x << " " << body->feet().y << "\n";
                return 1;
            }
            if (air >= 0 && ++air > 5 && std::abs(dx) < .2f && (falls ? body->grounded() : std::abs(dy) < .2f))
                leg++, air = -1;
        }
        if (leg < ways.size() || !parts.on(1) || !parts.on(2)) {
            std::cerr << name << ": stuck on the way to " << ways[std::min(leg, ways.size() - 1)].x << " at " << body->feet().x << " " << body->feet().y << ", coins " << parts.kept("taken 1") << "\n";
            return 1;
        }
        std::cout << name << " can be won in " << step / 120 << " s\n";
    }
    return 0;
}
static int words() {
    // The table: commas, quotes, lines and letters come back, also from Excel with ; between the columns.
    auto table = WordTable::parse("\xef\xbb\xbfWords;Svenska;Deutsch\r\nHello;Hej;\"Guten \"\"Tag\"\"\"\r\n\"One\nTwo; three\";\"Ett\r\nTv\xc3\xa5\"\r\nOnly;;Nur\r\n");
    CHECK(table.rows.size() == 4 && table.between == ';' && WordTable::parse(table.text()).rows == table.rows)
    CHECK(table.rows[1][2] == "Guten \"Tag\"" && table.rows[2][0] == "One\nTwo; three" && table.rows[2][1] == "Ett\nTv\xc3\xa5")
    CHECK(!table.language(0) && !table.language(3) && table.language(1)->size() == 2 && table.language(2)->at("Only") == "Nur")
    CHECK(rejects([] { WordTable::parse("Words,A\n\"no end,b\n"); }) && WordTable::parse("").rows.size() == 1)
    // A level: what can be read is found once, and rows that are there stay.
    Story s;
    s.add(Story::Kind::Start, 0, 0).ways[0].to = 2;
    auto& say = s.add(Story::Kind::Say, 0, 0);
    say.object = "Mira", say.text = "Hello";
    s.add(Story::Kind::Note, 0, 0).text = "Not for the player";
    const int group = s.add(Story::Kind::Group, 10, 20).id;
    s.find(group)->wide = 640, s.find(group)->text = "The first part";
    CHECK(Story::parse(s.text()).text() == s.text() && Story::parse(s.text()).find(group)->wide == 640 && Story::parse(s.text()).find(group)->ways.empty())
    s.nodes[0].ways[0].to = group;
    CHECK(rejects([&] { Story::parse(s.text()); }))
    s.nodes[0].ways[0].to = 2;
    const auto tale = fs::absolute("feature-words.story").string(), file = fs::absolute("feature-words.csv").string();
    s.save(tale), table.save(file);
    Level l;
    l.objects = {thing("Menu", {}, {1, 1, 1}, Body::None, {{"Canvas", {}}}), thing("Title", {}, {1, 1, 1}, Body::None, {{"Text", {}, "", "Hello"}}),
                 thing("Tale", {}, {1, 1, 1}, Body::None, {{"Story", {}, tale}}), thing("Words", {}, {1, 1, 1}, Body::None, {{"Language", {{"first", 1}}, file}})};
    l.objects[1].parent = 0;
    l.validate();
    CHECK(wordsOf(l) == std::vector<std::string>({"Hello", "Mira", "Hello", "Continue"}))
    CHECK(table.add(wordsOf(l)) == 2 && table.add(wordsOf(l)) == 0 && table.rows[1][1] == "Hej" && table.rows.back() == std::vector<std::string>({"Continue", "", ""}))
    Physics physics(l);
    Components parts(physics);
    Interface screen;
    auto sees = [&](const char* words) {
        std::vector<ScreenShape> shapes;
        for (int i = 0; i < 4; i++)
            shapes = screen.frame(parts.controls(), [&](size_t k) { return parts.object(k).parent; }, parts.kept(), {}, 1280, 720), parts.step(1 / 60.f);
        return std::count_if(shapes.begin(), shapes.end(), [&](auto& x) { return x.text == words; });
    };
    CHECK(sees("Hej") == 2 && parts.kept("setting.language") == 1) // The title and the story.
    parts.keep("setting.language", 2);
    CHECK(sees("Guten \"Tag\"") == 2)
    parts.keep("setting.language", 0);
    CHECK(sees("Hello") == 2 && sees("Hej") == 0 && parts.running() == 4)
    // A line of 70 letters needs the same room when each has two bytes.
    auto room = [&](const char* letter) {
        s.nodes[1].text.clear();
        for (int i = 0; i < 70; i++)
            s.nodes[1].text += letter;
        s.save(tale);
        Level one;
        one.objects = {thing("Tale", {}, {1, 1, 1}, Body::None, {{"Story", {}, tale}})};
        Physics sim(one);
        Components world(sim);
        world.step(1 / 60.f);
        float high = 0;
        for (auto& [at, c] : world.controls())
            if (auto it = c->settings.values.find("height"); it != c->settings.values.end())
                high = std::max(high, it->second);
        return high;
    };
    CHECK(room("a") > 0 && room("a") == room("\xc3\xa5"))
    // A file that cannot be replaced leaves nothing beside it.
    fs::create_directories("feature-words.dir/in");
    CHECK(rejects([] { writeFile("feature-words.dir", "x"); }) && !fs::exists("feature-words.dir.tmp"))
    fs::remove_all("feature-words.dir");
    fs::remove(tale), fs::remove(file);
    std::cout << "Languages passed\n";
    return 0;
}
static int growth() {
    // A lamp that fades, and a platform that grows with what stands on it.
    Level l;
    l.objects = {thing("Floor", {0, -.5f, 0}, {40, 1, 40}, Body::Fixed), thing("Lamp", {0, 5, 0}, {1, 1, 1}, Body::None, {{"Lamp", {{"intensity", 8}, {"channel", 3}, {"fade", 1}}}}),
                 thing("Block", {5, .5f, 0}, {1, 1, 1}, Body::Fixed, {{"Press", {{"channel", 9}}}}), thing("Ball", {5, 1.5f, 0}, {1, 1, 1}, Body::Dynamic)};
    l.objects[3].model = "@sphere", l.objects[3].collider = Collider::Sphere;
    Physics physics(l);
    Components parts(physics);
    auto shine = [&] { const auto all = parts.lamps(physics.matrices()); return all.empty() ? 0.f : all[0].intensity; };
    auto go = [&](int steps) { for (int i = 0; i < steps; i++) parts.step(1 / 120.f); };
    go(5);
    CHECK(shine() == 0)
    {
        Level two;
        two.objects = {thing("Lamp", {0, 5, 0}, {1, 1, 1}, Body::None, {{"Lamp", {{"intensity", 8}, {"channel", 3}, {"fade", 1}}}, {"Lamp", {{"intensity", 4}, {"channel", 4}, {"fade", 1}}}})};
        Physics still(two);
        Components both(still);
        both.send(4, true);
        for (int i = 0; i < 180; i++)
            both.step(1 / 120.f);
        const auto lit = both.lamps(still.matrices());
        CHECK(lit.size() == 2 && lit[0].intensity == 0 && lit[1].intensity == 4)
    }
    parts.send(3, true), go(60);
    CHECK(shine() > 1 && shine() < 3)
    go(90);
    CHECK(shine() == 8)
    const float before = physics.position(3).y;
    for (int i = 0; i < 100; i++)
        parts.resize(2, {1 + float(i) * .02f, 1 + float(i) * .02f, 1 + float(i) * .02f}), go(1);
    go(60);
    CHECK(std::abs((5 - physics.raycast({5.9f, 5, 0}, {0, -1, 0}, 9)->distance) - 1.99f) < .02f && physics.position(3).y > before + .8f)
    // A trigger that is one of several shapes grows with its object, and moves out.
    {
        Level gate;
        gate.objects = {thing("Gate", {0, 5, 0}, {1, 1, 1}, Body::Fixed, {{"Press", {{"channel", 9}}}}), thing("Ball", {5, 5, 0}, {1, 1, 1}, Body::Dynamic)};
        gate.objects[1].model = "@sphere";
        ColliderPart solid, zone;
        zone.center = {2, 0, 0}, zone.trigger = true;
        gate.objects[0].colliders = {solid, zone};
        Physics hall(gate);
        Components doors(hall);
        auto enters = [&] {
            bool in = false;
            for (auto& e : doors.contacts())
                in |= e.begin && e.sensorOwner == 0 && e.sensorSlot == 2;
            return in;
        };
        doors.step(1 / 120.f);
        CHECK(!enters())
        doors.resize(0, {2.5f, 1, 1}), doors.step(1 / 120.f);
        CHECK(enters())
    }
    parts.resize(2, {1, 1, 1}), go(120);
    CHECK(std::abs((5 - physics.raycast({5.9f, 5, 0}, {0, -1, 0}, 9)->distance)) < .02f && std::abs(physics.position(3).y - before) < .05f)
    // Equal objects have one shape.
    for (int i = 0; i < 1000; i++)
        l.objects.push_back(thing("Rock", {float(i % 40) * 3, 20, float(i / 40) * 3}, {1, 1, 1}, Body::Fixed)), l.objects.back().model = "@sphere", l.objects.back().collider = Collider::Hull;
    const auto began = std::chrono::steady_clock::now();
    Physics many(l);
    std::cout << "1000 equal hulls: " << std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - began).count() << " ms\nFades and growth passed\n";
    return 0;
}
static int movingParts() { // A clip that moves a part of a machine: no skin and no shapes. What does not move stays an ordinary object.
    std::string bin;
    auto put = [&](auto v) { bin.append(reinterpret_cast<const char*>(&v), sizeof v); };
    for (float v : {0.f, 0.f, 0.f, 1.f, 0.f, 0.f, 0.f, 1.f, 0.f, 0.f, 1.f, 0.f, 0.f, 0.f, 0.f, 3.f, 0.f}) // The corners, two times, two places.
        put(v);
    std::ofstream("lift.bin", std::ios::binary) << bin;
    std::ofstream("lift.gltf") << R"({"asset":{"version":"2.0"},"scene":0,"scenes":[{"nodes":[0,1]}],"buffers":[{"uri":"lift.bin","byteLength":68}],
"extensionsUsed":["KHR_lights_punctual"],"extensions":{"KHR_lights_punctual":{"lights":[{"type":"point"}]}},
"nodes":[{"name":"Frame","mesh":0},{"name":"Cage","translation":[2,0,0],"children":[2,3]},{"name":"Door","mesh":0,"translation":[0,1,0]},{"translation":[0,2,0],"extensions":{"KHR_lights_punctual":{"light":0}}}],
"bufferViews":[{"buffer":0,"byteLength":36},{"buffer":0,"byteOffset":36,"byteLength":8},{"buffer":0,"byteOffset":44,"byteLength":24}],
"accessors":[{"bufferView":0,"componentType":5126,"count":3,"type":"VEC3","min":[0,0,0],"max":[1,1,0]},{"bufferView":1,"componentType":5126,"count":2,"type":"SCALAR","min":[0],"max":[1]},{"bufferView":2,"componentType":5126,"count":2,"type":"VEC3"}],
"animations":[{"name":"up","samplers":[{"input":1,"output":2}],"channels":[{"sampler":0,"target":{"node":1,"path":"translation"}}]}],
"meshes":[{"primitives":[{"attributes":{"POSITION":0}}]}]})";
    const auto all = importGltf("lift.gltf");
    CHECK(all.size() == 6 && findComponent(all[0], "Animate") && all[2].name == "Frame" && all[2].model == "lift.gltf#mesh0.0" && all[4].model == "lift.gltf#pose2.0" && all[4].parent == 1)
    CHECK(findComponent(all[5], "Lamp") && findComponent(all[5], "BoneFollow")->text == "Cage")
    { // Its lamp goes up with it.
        Level l;
        l.objects = all;
        Physics sim(l);
        Components parts(sim);
        const float from = parts.pose(5).m[13];
        for (int i = 0; i < 30; i++)
            parts.step(1 / 60.f);
        std::cout << "the lamp of a lift goes from " << from << " to " << parts.pose(5).m[13] << "\n";
        CHECK(std::abs(from - 2) < .01f && std::abs(parts.pose(5).m[13] - 3.5f) < .1f)
    }
    const auto rig = Rig::load("lift.gltf");
    const auto skin = RigSkin::load(all[4].model);
    std::vector<LitVertex> now;
    auto low = [&](float time) {
        deform(skin, rig->solve({{{"up", 1, 0, false, time, 1}}}), now);
        return std::min({now[0].pos.y, now[1].pos.y, now[2].pos.y});
    };
    const float first = low(0), later = low(.5f);
    releaseImports(), fs::remove("lift.bin"), fs::remove("lift.gltf");
    CHECK(std::abs(first - 1) < .001f && std::abs(later - 2.5f) < .001f)
    return 0;
}
static int bones() { // Six bones move each corner. The four strongest stay, and make one together.
    std::string bin;
    auto put = [&](auto v) { bin.append(reinterpret_cast<const char*>(&v), sizeof v); };
    for (float v : {0.f, 0.f, 0.f, 1.f, 0.f, 0.f, 0.f, 1.f, 0.f})
        put(v);
    for (int set = 0; set < 2; set++)
        for (int i = 0; i < 3; i++)
            for (int k = 0; k < 4; k++)
                put(uint8_t(set * 4 + k < 6 ? set * 4 + k : 0));
    for (int i = 0; i < 3; i++)
        for (float v : {.05f, .1f, .2f, .05f})
            put(v);
    for (int i = 0; i < 3; i++)
        for (float v : {.4f, .2f, 0.f, 0.f})
            put(v);
    std::ofstream("six.bin", std::ios::binary) << bin;
    std::ofstream("six.gltf") << R"({"asset":{"version":"2.0"},"scene":0,"scenes":[{"nodes":[0,1]}],"buffers":[{"uri":"six.bin","byteLength":156}],
"nodes":[{"mesh":0,"skin":0},{"children":[2,3,4,5,6]},{},{},{},{},{}],"skins":[{"joints":[1,2,3,4,5,6]}],
"bufferViews":[{"buffer":0,"byteLength":36},{"buffer":0,"byteOffset":36,"byteLength":12},{"buffer":0,"byteOffset":48,"byteLength":12},{"buffer":0,"byteOffset":60,"byteLength":48},{"buffer":0,"byteOffset":108,"byteLength":48}],
"accessors":[{"bufferView":0,"componentType":5126,"count":3,"type":"VEC3","min":[0,0,0],"max":[1,1,0]},{"bufferView":1,"componentType":5121,"count":3,"type":"VEC4"},{"bufferView":2,"componentType":5121,"count":3,"type":"VEC4"},{"bufferView":3,"componentType":5126,"count":3,"type":"VEC4"},{"bufferView":4,"componentType":5126,"count":3,"type":"VEC4"}],
"meshes":[{"primitives":[{"attributes":{"POSITION":0,"JOINTS_0":1,"JOINTS_1":2,"WEIGHTS_0":3,"WEIGHTS_1":4}}]}]})";
    const auto skin = RigSkin::load("six.gltf#pose0.0");
    fs::remove("six.bin"), fs::remove("six.gltf");
    std::map<int, float> all;
    for (int k = 0; k < 4; k++)
        all[int(skin.joints[1][size_t(k)])] += skin.weights[1][size_t(k)];
    CHECK(all.size() == 4 && std::abs(all[4] - .4f / .9f) < .001f && std::abs(all[1] - .1f / .9f) < .001f && !all.contains(0) && !all.contains(3))
    return 0;
}
static int followers(const fs::path& assets) {
    { // A sword below a character that is turned, scaled and walks: it keeps its place, seen from the hand.
        Level l;
        Object root = thing("Walker", {2, 0, 3}, {1.5f, 1.5f, 1.5f}, Body::None);
        root.transform.rotation = {0, 1, 0};
        l.objects = {root};
        for (auto o : importGltf((assets / "walker.glb").string())) {
            o.parent = o.parent < 0 ? 0 : o.parent + 1;
            l.objects.push_back(o);
        }
        size_t mesh = 1;
        while (!isRigModel(l.objects[mesh].model))
            mesh++;
        for (auto& o : l.objects)
            for (auto& c : o.components)
                if (c.type == "Animate")
                    c.values["clip"] = 1;
        const auto rig = Rig::load(l.objects[mesh].model);
        const auto rest = rig->solve();
        auto places = l.matrices();
        auto in = [](const Matrix& m, Vec3 v) { return Vec3{v.x * m.m[0] + v.y * m.m[4] + v.z * m.m[8] + m.m[12], v.x * m.m[1] + v.y * m.m[5] + v.z * m.m[9] + m.m[13], v.x * m.m[2] + v.y * m.m[6] + v.z * m.m[10] + m.m[14]}; };
        // The bone that this clip moves most.
        size_t bone = 0;
        {
            Physics physics(l);
            Components parts(physics);
            for (int i = 0; i < 40; i++)
                parts.step(1 / 60.f);
            const auto now = rig->solve(parts.motions().begin()->second);
            float most = 0;
            for (size_t n = 0; n < now.size(); n++)
                if (const float way = length(Vec3{now[n].m[12] - rest[n].m[12], now[n].m[13] - rest[n].m[13], now[n].m[14] - rest[n].m[14]}); !rig->names[n].empty() && way > most)
                    most = way, bone = n;
            CHECK(most > .05f)
        }
        const auto at = in(places[mesh], {rest[bone].m[12], rest[bone].m[13], rest[bone].m[14]}); // The sword begins at the bone.
        Object sword = thing("Sword", {}, {.1f, 1, .1f}, Body::None, {{"BoneFollow", {}, "", rig->names[bone]}});
        sword.transform.position = at;
        l.objects.push_back(sword);
        const size_t held = l.objects.size() - 1;
        reparentObjects(l, {int(held)}, 0);
        CHECK(length(Vec3{l.matrices()[held].m[12], l.matrices()[held].m[13], l.matrices()[held].m[14]} - at) < .001f)
        Physics physics(l);
        Components parts(physics);
        float away = 0, most = 0;
        for (int i = 0; i < 90; i++) {
            parts.step(1 / 60.f);
            const auto now = rig->solve(parts.motions().begin()->second)[bone];
            const auto hand = in(parts.pose(mesh), {now.m[12], now.m[13], now.m[14]});
            const auto m = parts.pose(held);
            away = std::max(away, length(Vec3{m.m[12], m.m[13], m.m[14]} - hand)), most = std::max(most, length(hand - at));
        }
        std::cout << "The sword moves " << most << " m with its bone, and is at most " << away << " m from it\n";
        CHECK(parts.running() == size_t(2) && most > .05f && away < .002f)
        l.objects[held].components[0].text = "no such bone";
        Physics other(l);
        Components wrong(other);
        CHECK(wrong.running() == 1)
    }
    { // An exact mesh that a component moves carries what stands on it.
        Level l;
        auto lift = thing("Lift", {0, 0, 0}, {4, .5f, 4}, Body::Fixed, {{"Move"}}), box = thing("Box", {0, .76f, 0}, {.5f, .5f, .5f}, Body::Dynamic);
        lift.model = box.model = "@box", lift.collider = Collider::Mesh;
        l.objects = {lift, box};
        Physics physics(l);
        for (int i = 1; i <= 240; i++)
            physics.drive(0, {i / 120.f, i / 240.f, 0}, {}, 1 / 120.f), physics.step(1 / 120.f);
        CHECK(physics.position(1).x > 1.7f && physics.position(1).x < 2.05f && std::abs(physics.position(1).y - 1.5f) < .05f)
    }
    { // OneWay: a ball goes up through the floor and lands on it. One without OneWay stays below.
        for (bool thin : {true, false}) {
            Level l;
            auto floor = thing("Floor", {0, 2, 0}, {4, .2f, 4}, Body::Fixed), ball = thing("Ball", {0, 0, 0}, {.5f, .5f, .5f}, Body::Dynamic), ground = thing("Ground", {0, -1, 0}, {10, 1, 10}, Body::Fixed);
            floor.model = ground.model = "@box", ball.model = "@sphere", ball.mass = 1;
            if (thin)
                floor.components = {{"OneWay"}};
            l.objects = {floor, ball, ground};
            Physics physics(l);
            physics.impulse(1, {0, 9, 0});
            float high = 0;
            for (int i = 0; i < 360; i++)
                physics.step(1 / 120.f), high = std::max(high, physics.position(1).y);
            CHECK(thin ? high > 3 && std::abs(physics.position(1).y - 2.35f) < .03f : high < 1.8f && physics.position(1).y < 0)
        }
    }
    { // A bone with uneven scale: the normal stays perpendicular to the surface. A mirrored one keeps it outside.
        RigSkin skin;
        const auto slope = unit(Vec3{1, 1, 0});
        LitVertex v{};
        v.normal = slope;
        skin.vertices = {v}, skin.joints = {{0, 0, 0, 0}}, skin.weights = {{1, 0, 0, 0}}, skin.nodes = {0}, skin.binds = {pose({})};
        std::vector<LitVertex> out;
        deform(skin, {pose({}, {}, {4, 1, 1})}, out);
        CHECK(std::abs(dot(out[0].normal, unit(Vec3{4, -1, 0}))) < .001f && out[0].normal.y > .9f)
        deform(skin, {pose({}, {}, {-1, 1, 1})}, out);
        CHECK(length(out[0].normal - Vec3{-slope.x, slope.y, 0}) < .001f)
    }
    { // The same corner has the same tangent, also when one of its faces is cut in two.
        auto corner = [](bool cut) {
            std::ofstream("cut.obj") << "v 0 0 0\nv 1 0 0\nv 1 0 1\nv 0 0 1\nv -1 0 0\nvn 0 1 0\nvt 0 0\nvt 1 0\nvt 1 1\nvt 0 1\nvt 1 1\nvt 0 -1\n"
                                     << (cut ? "f 1/1/1 3/3/1 2/2/1\nf 1/1/1 4/4/1 3/3/1\n" : "f 1/1/1 4/4/1 2/2/1\n") << "f 1/1/1 5/6/1 4/5/1\n";
            for (auto& v : readModel("cut.obj"))
                if (length(v.pos) < .001f)
                    return Vec3{v.tangent[0], v.tangent[1], v.tangent[2]};
            return Vec3{};
        };
        const auto whole = corner(false), two = corner(true);
        fs::remove("cut.obj");
        CHECK(length(whole) > .9f && length(whole - two) < .001f)
    }
    std::cout << "Bones, moving meshes and one-way floors passed\n";
    return 0;
}
static int viewsAndLooks() {
    { // A Camera with a channel takes the view while it is on, and gives it back.
        Level l;
        auto wide = thing("Wide", {0, 5, -10}, {1, 1, 1}, Body::None, {{"Camera", {{"angle", 70}}}}), room = thing("Room", {3, 1, 0}, {1, 1, 1}, Body::None, {{"Camera", {{"angle", 40}, {"channel", 2}}}});
        room.transform.rotation.y = -pi / 2; // Toward +X.
        for (auto* o : {&wide, &room})
            o->model.clear();
        l.objects = {wide, room};
        Physics sim(l);
        Components parts(l, sim);
        const auto first = parts.view(nullptr, 0, 0, 90);
        CHECK(first && first->fov == 70 && length(first->eye - Vec3{0, 5, -10}) < .001f && length(first->target - Vec3{0, 5, -9}) < .001f)
        parts.send(2, true);
        const auto second = parts.view(nullptr, 0, 0, 90);
        CHECK(second->fov == 40 && length(second->eye - Vec3{3, 1, 0}) < .001f && length(second->target - Vec3{4, 1, 0}) < .001f)
        parts.send(2, false);
        CHECK(parts.view(nullptr, 0, 0, 90)->fov == 70)
        parts.show(0, false);
        CHECK(!parts.view(nullptr, 0, 0, 90))
    }
    { // A lamp in a 2D level: a wall to its right stops the light, and its own body does not.
        Level l = flatLevel(Plane::Side);
        auto lamp = thing("Torch", {1, 2, 0}, {.5f, .5f, 1}, Body::Fixed, {{"Lamp", {{"shadows", 1}, {"range", 20}}}}), wall = thing("Wall", {6, 2, 0}, {2, 4, 1}, Body::Fixed);
        lamp.model = wall.model = "@box";
        l.objects = {lamp, wall};
        Physics sim(l);
        Components parts(l, sim);
        auto found = parts.lamps(sim.matrices());
        CHECK(found.size() == 1 && found[0].stops.size() == 256)
        CHECK(std::abs(found[0].stops[128] - 4) < .02f && found[0].stops[0] > 1e8f && found[0].stops[192] > 1e8f && found[0].stops[64] > 1e8f)
        parts.set(0, "Lamp", "shadows", 0);
        CHECK(parts.lamps(sim.matrices())[0].stops.empty())
    }
    { // What the level file keeps of the look, the pitch and the wind.
        const auto file = fs::absolute("looks.level");
        Level l;
        l.objects = {thing("Tree", {}, {1, 1, 1}, Body::None), thing("Ground", {}, {1, 1, 1}, Body::None)};
        l.objects[1].model = "@terrain";
        auto ground = std::make_shared<Terrain>(32, 64.f);
        ground->kinds = {{0, 3}, {0, 5}}, ground->kinds[1].sway = .25f;
        l.objects[1].terrain = ground;
        l.objects[0].sound = {"step.wav"}, l.objects[0].sound.vary = .1f;
        l.look.contrast = 1.2f, l.look.saturation = .5f, l.look.vignette = .3f, l.look.tint = {1, .9f, .8f}, l.look.shafts = 2, l.look.focus = 7.5f, l.look.adapt = .5f;
        l.look.grain = .2f, l.look.fringe = .3f, l.look.flare = .4f, l.look.ink = .5f, l.look.tones = 3;
        l.save(file);
        const auto back = Level::load(file);
        CHECK(back.look == l.look && back.objects[0].sound.vary == .1f && back.objects[1].terrain->kinds == ground->kinds)
        l.look.contrast = -1;
        CHECK(rejects([&] { l.save(file); }) && Level::load(file).look.contrast == 1.2f)
        fs::remove(file);
    }
    std::cout << "Cameras, 2D shadows and looks passed\n";
    return 0;
}
static int waterClothAndWheels() {
    auto play = [](Components& parts, int steps, auto each) {
        for (int i = 0; i < steps; i++)
            each(), parts.step(1 / 60.f);
    };
    auto values = [](const char* type, std::map<std::string, float> own) {
        return Component{type, std::move(own)};
    };
    { // A light box floats in the waves, a sinker with little lift goes down, and the surface is where the box floats.
        Level l;
        l.objects = {thing("Lake", {0, -2, 0}, {40, 4, 40}, Body::None, {values("Water", {{"height", .5f}})}), thing("Box", {3, 2, 1}, {1, 1, 1}, Body::Dynamic)};
        Physics sim(l);
        Components parts(l, sim);
        CHECK(parts.running() == 1)
        play(parts, 600, [] {});
        float low = 9, high = -9, off = 0;
        play(parts, 600, [&] {
            const auto at = sim.position(1);
            low = std::min(low, at.y), high = std::max(high, at.y), off = std::max(off, std::abs(at.y - parts.water(at).value_or(99)));
        });
        std::cout << "floating box " << low << " to " << high << ", from the surface " << off << "\n";
        CHECK(low > -1 && high < 1 && high - low > .05f && off < .6f)
        CHECK(!parts.water({30, 0, 0}) && !parts.water({0, -5, 0}))
    }
    { // A current takes a box along. With a flow map it goes around a pillar, also when the water is turned and longer than wide.
        Level l;
        l.objects = {thing("Stream", {0, -2, 0}, {24, 4, 48}, Body::None, {values("Water", {{"height", 0.f}, {"flow", 2.f}, {"turn", 90.f}})}), thing("Box", {-.3f, 0, -16}, {.6f, .6f, .6f}, Body::Dynamic), thing("Pillar", {0, 0, 0}, {6, 10, 6}, Body::Fixed)};
        l.objects[2].model = "@cylinder";
        auto& water = l.objects[0].components[0];
        auto ride = [&](int steps) {
            Physics sim(l);
            Components parts(l, sim);
            float near = 99;
            play(parts, steps, [&] { near = std::min(near, length(flat(sim.position(1)))); });
            return std::pair{sim.position(1), near};
        };
        const auto [straight, none] = ride(180);
        CHECK(straight.x > 2 && std::abs(straight.z + 16) < .5f)
        water.values["turn"] = 0;
        CHECK(ride(1200).first.z < -3) // It gets stuck at the pillar.
        const auto start = std::chrono::steady_clock::now();
        const auto picture = flowAround(l, 0, 0);
        std::cout << "flow map in " << std::chrono::duration<double>(std::chrono::steady_clock::now() - start).count() << " s\n";
        const auto file = (fs::temp_directory_path() / "aqua-flow.png").string();
        savePng(picture, file);
        water.file = file;
        const auto poses = l.matrices();
        auto flow = [&](float x, float z) { return flowAt(water, readImage(file), poses[0], {x, 0, z}); };
        // Slow before and behind the pillar, fast and straight at its sides, and the same to the left as to the right.
        CHECK(flow(0, -4).z < .8f && flow(0, 4).z < .8f && flow(4.5f, 0).z > 1.4f && std::abs(flow(4.5f, 0).x) < .1f && flow(0, 0).z < .1f)
        CHECK(flow(3, -4).x > .3f && std::abs(flow(3, -4).x + flow(-3, -4).x) < .06f && std::abs(flow(3, -4).z - flow(-3, -4).z) < .06f && flow(3, 4).x < -.3f)
        const auto [past, near] = ride(1200);
        std::cout << "the box went to " << past.x << " " << past.z << ", at least " << near << " m from the pillar\n";
        CHECK(past.z > 6 && near > 3)
        { // The same water, turned a quarter: its z now points to -x.
            auto turned = l;
            turned.objects[0].transform.rotation.y = pi / 2;
            turned.objects[1].transform.position = {16, 0, .3f};
            Physics sim(turned);
            Components parts(turned, sim);
            play(parts, 1200, [] {});
            std::cout << "in turned water to " << sim.position(1).x << " " << sim.position(1).z << ", its z goes along " << turned.matrices()[0].m[8] << "\n";
            CHECK(sim.position(1).x < -6)
        }
        auto closed = l;
        for (float side : {-1.f, 1.f})
            closed.objects.push_back(thing("Wall", {12 * side, 0, 0}, {2, 9, 60}, Body::Fixed)), closed.objects.push_back(thing("Wall", {0, 0, 24 * side}, {60, 9, 2}, Body::Fixed));
        for (size_t i = 3; i < 7; i++)
            closed.objects[i].model = "@box";
        { // A harbour, open to where the water comes from: it is still in there, and the water flows past it.
            auto harbour = l;
            for (auto [at, size] : {std::pair{Vec3{-4, 0, 14}, Vec3{1, 9, 10}}, {{4, 0, 14}, {1, 9, 10}}, {{0, 0, 19}, {9, 9, 1}}})
                harbour.objects.push_back(thing("Wall", at, size, Body::Fixed)), harbour.objects.back().model = "@box";
            savePng(flowAround(harbour, 0, 0), file);
            CHECK(length(flow(0, 16)) < .1f && flow(8, 14).z > 1.2f)
        }
        CHECK(rejects([&] { flowAround(closed, 0, 0); }) && rejects([&] { flowAround(l, 1, 0); }))
        fs::remove(file);
    }
    { // A cloth hangs from its top side, follows its object, lies on a ball, and lets rays through.
        Level l;
        auto ball = thing("Ball", {0, 1, 0}, {2, 2, 2}, Body::Fixed);
        ball.model = "@sphere";
        auto sheet = thing("Sheet", {0, 3, 0}, {4, 4, 1}, Body::None, {values("Cloth", {{"wind", 0}, {"hangs", 2}})});
        sheet.model = "@square", sheet.transform.rotation.x = pi / 2;
        auto flag = thing("Flag", {20, 5, 0}, {3, 2, 1}, Body::None, {values("Cloth", {{"wind", 12}, {"hangs", 1}})});
        flag.model = "@square";
        l.objects = {ball, sheet, flag};
        Physics sim(l);
        Components parts(l, sim);
        CHECK(parts.running() == 2)
        play(parts, 180, [] {});
        const auto shown = parts.meshes();
        CHECK(shown.size() == 2)
        float inside = 9, low = 9, blown = 0, wide = 0;
        for (auto& v : shown.at(1))
            CHECK(std::isfinite(v.pos.x + v.pos.y + v.pos.z + v.normal.x))
        for (auto& v : shown.at(1))
            inside = std::min(inside, length(v.pos - Vec3{0, 1, 0})), low = std::min(low, v.pos.y);
        for (auto& v : shown.at(2))
            blown = std::max(blown, std::abs(v.pos.z)), wide = std::max(wide, length(v.pos - Vec3{18.5f, 5, 0}));
        std::cout << "cloth nearest to the middle of the ball " << inside << ", lowest " << low << ", flag blown " << blown << " wide " << wide << "\n";
        CHECK(inside > .97f && low < 2.5f && blown > .5f && wide < 3.6f)
        CHECK(!sim.raycast({20, 5, -5}, {0, 0, 1}, 10))
    }
    { // Fewer triangles for ground far away, with the error that they tell, and a stand-in for a region that is not loaded.
        auto field = std::make_shared<Terrain>(64, 64.f);
        field->hills(3, 6, 20);
        const auto part = field->detailed(32, 0, 32);
        CHECK(part.levels.size() == 4 && part.levels[0].error == 0 && part.levels[1].error > 0 && part.levels[3].error >= part.levels[2].error)
        for (size_t k = 1; k < 4; k++)
            CHECK(part.levels[k].count < part.levels[k - 1].count / 2)
        const auto& last = part.levels[3];
        for (uint32_t k = last.first; k < last.first + 6 * 16; k++) { // Without its skirts. Each corner is one of the field.
            const auto p = part.vertices[k].pos;
            CHECK(std::abs(p.y - field->height(p.x, p.z)) < 1e-3f)
        }
        field->heights.assign(field->heights.size(), 0), field->holes.assign(field->heights.size(), 0), field->holes[40 + 10 * 65] = 1;
        CHECK(field->detailed(32, 0, 32).levels.size() == 1)
        Level far_;
        far_.objects = {thing("House", {5, 2, 0}, {4, 4, 4}, Body::Fixed), thing("Cup", {0, 0, 0}, {.1f, .1f, .1f}, Body::Fixed), thing("Hidden", {0, 9, 0}, {4, 4, 4}, Body::Fixed)};
        far_.objects[0].material.color = 0xff0000, far_.objects[2].visible = false;
        const auto stand = standIn(far_);
        CHECK(stand.mesh.size() == 36 && stand.colors.width == 1 && stand.colors.pixels[0] == 255 && stand.colors.pixels[1] == 0)
        for (auto& v : stand.mesh)
            CHECK(std::abs(v.pos.x - 5) <= 2.01f && std::abs(v.pos.y - 2) <= 2.01f)
    }
    { // A weight swings on a rope that bends: never higher than it began. A slack one lies on the floor.
        Level l;
        auto weight = thing("Weight", {-3, 4, 0}, {.6f, .6f, .6f}, Body::Dynamic, {values("Cord", {{"bend", 1}, {"width", .06f}})});
        BodyJoint j;
        j.type = BodyJoint::Type::Rope, j.to = 0, j.rope = {3, 1, 0};
        weight.joints = {j}, weight.model = "@sphere";
        l.objects = {thing("Beam", {0, 5, 0}, {.5f, .5f, .5f}, Body::Fixed), weight};
        Physics sim(l);
        Components parts(l, sim);
        CHECK(parts.running() == 1)
        float high = -9, longest = 0;
        play(parts, 240, [&] {
            high = std::max(high, sim.pose(1).position.y);
            longest = std::max(longest, length(sim.pose(1).position - Vec3{0, 5, 0}));
        });
        std::cout << "weight highest " << high << ", farthest " << longest << "\n";
        CHECK(high < 4.05f && longest < 3.3f)
        l.objects[0].transform.position.y = 1, l.objects[1].model = "@box", l.objects[1].transform.position = {-3, .3f, 0}, l.objects[1].joints[0].rope = {3, .7f, 0};
        l.objects.push_back(thing("Floor", {0, -.5f, 0}, {20, 1, 20}, Body::Fixed));
        Physics slack(l);
        Components more(l, slack);
        slack.impulse(1, {4, 0, 0});
        play(more, 180, [] {});
        const auto shown = more.particles();
        CHECK(shown.size() == 1 && shown[0].all.size() == 24)
        const auto low = std::ranges::min(shown[0].all, {}, [](auto& p) { return p.position.y; }).position.y;
        const auto lying = std::ranges::count_if(shown[0].all, [](auto& p) { return p.position.y < .1f; });
        std::cout << "slack rope lowest " << low << ", pieces on the floor " << lying << ", weight at " << slack.pose(1).position.x << "\n";
        CHECK(low > -.01f && lying > 3)
    }
    { // A weight on a rope over a wall: the rope bends at the corner, and holds the weight beside the wall. A pull back makes it straight.
        Level l;
        BodyJoint rope;
        rope.type = BodyJoint::Type::Rope, rope.rope = {-5.5f, 0, 0};
        l.objects = {thing("Wall", {0, 2, 0}, {2, 4, 4}, Body::Fixed), thing("Weight", {1.5f, 4.5f, 0}, {.3f, .3f, .3f}, Body::Dynamic, {{"Cord", {{"bend", 2}}}})};
        l.objects[1].joints.push_back(rope);
        l.validate();
        Physics sim(l);
        Components parts(l, sim);
        play(parts, 60 * 8, [] {});
        const auto ends = sim.joints().at(0);
        const auto at = sim.pose(1).position;
        float path = 0;
        auto last = ends.on;
        for (auto& p : ends.bends)
            path += length(p - last), last = p;
        path += length(ends.other - last);
        std::cout << "rope with " << ends.bends.size() << " corners is " << path << " m, weight at " << at.x << ", " << at.y << ", pull " << sim.strain(1) << " N\n";
        CHECK(!ends.bends.empty() && ends.bends.size() < 4 && std::abs(path - 5.5f) < .05f && at.y > .3f && at.y < 3.7f && at.x > 1)
        CHECK(length(ends.bends[0] - Vec3{1, 4, 0}) < .15f)
        const auto drawn = parts.particles();
        CHECK(drawn.at(0).all.size() == 24 * (ends.bends.size() + 1))
        for (int i = 0; i < 90; i++)
            sim.impulse(1, (Vec3{-.5f, 6, 0} - sim.velocity(1)) * l.objects[1].mass), parts.step(1 / 60.f);
        std::cout << "above the wall it has " << sim.joints().at(0).bends.size() << " corners\n";
        CHECK(sim.joints().at(0).bends.empty())
    }
    { // Two cars drive a round by themselves. The second one waits behind a wall that goes away, and nobody leaves the road.
        Level l;
        l.objects = {thing("Floor", {0, -.5f, 0}, {800, 1, 800}, Body::Fixed), thing("Ring", {}, {1, 1, 1}, Body::None)};
        for (int k = 0; k < 8; k++) {
            auto point = thing("Point", {40 * std::cos(float(k) * pi / 4), 0, 60 * std::sin(float(k) * pi / 4)}, {1, 1, 1}, Body::None);
            point.parent = 1, l.objects.push_back(point);
        }
        std::vector<size_t> cars;
        for (float z : {0.f, 12.f}) {
            cars.push_back(l.objects.size());
            auto car = thing("Car", {40, 1.1f, z}, {1.8f, .6f, 4}, Body::Dynamic, {values("Vehicle", {{"speed", 30}}), {.type = "Driver", .values = {{"speed", 14}}, .text = "Ring"}});
            car.mass = 1200;
            l.objects.push_back(car);
            for (Vec3 at : {Vec3{-.5f, -.5f, .35f}, {.5f, -.5f, .35f}, {-.5f, -.5f, -.35f}, {.5f, -.5f, -.35f}}) {
                auto wheel = thing("Wheel", at, {.4f, 1.1f, .17f}, Body::None);
                wheel.parent = int(cars.back()), l.objects.push_back(wheel);
            }
        }
        const size_t wall = l.objects.size();
        l.objects.push_back(thing("Wall", {35, 1, 32}, {14, 2, 1}, Body::Fixed));
        Physics sim(l);
        Components parts(l, sim);
        std::vector<Vec3> ring;
        for (int k = 0; k < 8; k++)
            ring.push_back(l.objects[size_t(2 + k)].transform.position);
        ring = pathThrough(ring, true, .5f);
        float off = 0, most = 0, turned[2]{};
        play(parts, 60 * 6, [] {});
        const float near0 = length(flat(sim.pose(cars[1]).position - Vec3{35, 0, 32})), gap = length(flat(sim.pose(cars[0]).position - sim.pose(cars[1]).position));
        std::cout << "cars before a wall: " << near0 << " m from it, " << gap << " m between them, " << length(sim.pose(cars[1]).velocity) << " m/s\n";
        CHECK(length(sim.pose(cars[1]).velocity) < .5f && length(sim.pose(cars[0]).velocity) < .5f && near0 > 2 && near0 < 9 && gap > 4 && gap < 9)
        parts.show(wall, false);
        float before[2]{};
        for (int c : {0, 1})
            before[c] = std::atan2(sim.pose(cars[size_t(c)]).position.z / 60, sim.pose(cars[size_t(c)]).position.x / 40);
        play(parts, 60 * 45, [&] {
            for (int c : {0, 1}) {
                const auto pose = sim.pose(cars[size_t(c)]);
                const float now = std::atan2(pose.position.z / 60, pose.position.x / 40);
                turned[c] += wrap(now - std::exchange(before[c], now)), most = std::max(most, length(pose.velocity));
                off = std::max(off, std::ranges::min(ring | std::views::transform([&](Vec3 p) { return length(flat(p - pose.position)); })));
            }
        });
        std::cout << "cars around the ring " << turned[0] / (2 * pi) << " and " << turned[1] / (2 * pi) << " times, at most " << off << " m off the line and " << most << " m/s\n";
        CHECK(turned[0] > 2 * pi && turned[1] > 2 * pi && off < 2 && most > 9 && most < 16)
    }
    { // A fast car goes past a slow one, but not while another one comes. Then two ways that cross: nobody touches, and all get over.
        auto scene = [&](std::vector<std::tuple<const char*, Vec3, Vec3>> roads, std::vector<std::tuple<const char*, Vec3, float, float, float>> cars) {
            Level l;
            l.objects = {thing("Floor", {0, -.5f, 0}, {800, 1, 800}, Body::Fixed)};
            for (auto& [name, a, b] : roads) {
                const int top = int(l.objects.size());
                l.objects.push_back(thing(name, {}, {1, 1, 1}, Body::None));
                for (float f : {0.f, .5f, 1.f}) {
                    auto point = thing("Point", a + (b - a) * f, {1, 1, 1}, Body::None);
                    point.parent = top, l.objects.push_back(point);
                }
            }
            std::vector<size_t> made;
            for (auto& [road, at, yaw, speed, pass] : cars) {
                made.push_back(l.objects.size());
                auto car = thing("Car", at + Vec3{0, 1.1f, 0}, {1.8f, .6f, 4}, Body::Dynamic, {values("Vehicle", {{"speed", 30}}), {.type = "Driver", .values = {{"speed", speed}, {"loop", 0}, {"side", 2}, {"overtake", pass}}, .text = road}});
                car.mass = 1200, car.transform.rotation.y = yaw;
                l.objects.push_back(car);
                for (Vec3 w : {Vec3{-.5f, -.5f, .35f}, {.5f, -.5f, .35f}, {-.5f, -.5f, -.35f}, {.5f, -.5f, -.35f}}) {
                    auto wheel = thing("Wheel", w, {.4f, 1.1f, .17f}, Body::None);
                    wheel.parent = int(made.back()), l.objects.push_back(wheel);
                }
            }
            return std::pair{l, made};
        };
        const Vec3 from{0, 0, -200}, to{0, 0, 200};
        auto [l, cars] = scene({{"There", from, to}, {"Back", to, from}}, {{"There", {2, 0, -190}, 0, 5, 0}, {"There", {2, 0, -204}, 0, 14, 4}, {"Back", {-2, 0, -100}, pi, 12, 0}});
        Physics sim(l);
        Components parts(l, sim);
        float least = INFINITY, met = 0, passed = 0, most = 0, t = 0;
        play(parts, 60 * 30, [&] {
            const auto a = sim.pose(cars[0]).position, b = sim.pose(cars[1]).position, c = sim.pose(cars[2]).position;
            t += 1 / 60.f;
            least = std::min({least, length(a - b), length(b - c)}), most = std::max(most, 2 - b.x);
            if (!met && c.z < b.z)
                met = t;
            if (!passed && b.z > a.z)
                passed = t;
        });
        const auto end = sim.pose(cars[1]).position;
        std::cout << "met after " << met << " s, past after " << passed << " s, nearest " << least << " m, out by " << most << " m, now at " << end.x << ", " << end.z << "\n";
        CHECK(met > 0 && passed > met && least > 2.4f && most > 3 && std::abs(end.x - 2) < .7f && end.z > 60)
        auto [x, four] = scene({{"North", from, to}, {"East", {-200, 0, 0}, {200, 0, 0}}, {"South", to, from}}, {{"North", {2, 0, -60}, 0, 12, 0}, {"East", {-60, 0, -2}, pi / 2, 12, 0}, {"South", {-2, 0, 61}, pi, 12, 0}, {"East", {-72, 0, -2}, pi / 2, 12, 0}});
        Physics cross(x);
        Components drive(x, cross);
        float near0 = INFINITY;
        play(drive, 60 * 25, [&] {
            for (size_t i = 0; i < 4; i++)
                for (size_t k = 0; k < i; k++)
                    near0 = std::min(near0, length(cross.pose(four[i]).position - cross.pose(four[k]).position));
        });
        const float last[]{cross.pose(four[0]).position.z, cross.pose(four[1]).position.x, -cross.pose(four[2]).position.z, cross.pose(four[3]).position.x};
        std::cout << "crossing: nearest " << near0 << " m, then " << last[0] << " " << last[1] << " " << last[2] << " " << last[3] << "\n";
        CHECK(near0 > 3.2f && std::ranges::all_of(last, [](float v) { return v > 30; }))
    }
    { // A car stands on its wheels, drives, steers, brakes and stays where it is.
        Level l;
        auto car = thing("Car", {0, 1.2f, 0}, {1.8f, .6f, 4}, Body::Dynamic, {values("Vehicle", {{"speed", 20}})});
        car.mass = 1200;
        l.objects = {thing("Floor", {0, -.5f, 0}, {800, 1, 800}, Body::Fixed), car};
        for (Vec3 at : {Vec3{-.5f, -.5f, .35f}, {.5f, -.5f, .35f}, {-.5f, -.5f, -.35f}, {.5f, -.5f, -.35f}}) {
            auto wheel = thing("Wheel", at, {.4f, 1.1f, .17f}, Body::None);
            wheel.parent = 1;
            l.objects.push_back(wheel);
        }
        Physics sim(l);
        Components parts(l, sim);
        CHECK(parts.running() == 1)
        auto drive = [&](float seconds, Vec3 way) {
            play(parts, int(seconds * 60), [&] { parts.ride(1, {}, 0), parts.steer(way, {0, 0, 1}); });
        };
        drive(2, {});
        const auto rest = sim.pose(1);
        std::cout << "car at rest " << rest.position.y << " drift " << rest.position.z << "\n";
        CHECK(rest.position.y > .3f && rest.position.y < 1.2f && std::abs(rest.position.x) + std::abs(rest.position.z) < .1f)
        drive(8, {0, 0, 1});
        const auto fast = sim.pose(1);
        std::cout << "after 8 s " << fast.position.z << " m, " << fast.velocity.z << " m/s, " << parts.kept("speed") << " km/h, gear " << parts.kept("gear") << "\n";
        CHECK(fast.position.z > 40 && fast.velocity.z > 14 && fast.velocity.z < 23 && std::abs(fast.position.x) < 1 && parts.kept("gear") > 1)
        const auto wheel = parts.pose(2);
        CHECK(wheel.m[13] > .2f && wheel.m[13] < .5f)
        drive(1.5f, {1, 0, 0});
        const auto turned = sim.pose(1);
        std::cout << "to the right: x " << turned.position.x << "\n";
        CHECK(turned.position.x > .5f)
        for (int i = 0; i < 360 && length(sim.pose(1).velocity) > 1; i++)
            drive(1 / 60.f, unit(Vec3{0, 0, -1}));
        CHECK(length(sim.pose(1).velocity) < 1.1f)
        play(parts, 120, [] {}); // Without a driver.
        CHECK(length(sim.pose(1).velocity) < .1f && sim.pose(1).position.y < 1.2f)
        parts.remove(std::vector<size_t>{1, 2, 3, 4, 5});
        sim.step(1 / 60.f);
    }
    std::cout << "Water, cloth and wheels passed\n";
    return 0;
}
static int rooms() {
    Level l;
    auto wall = [&](Vec3 at, Vec3 size, Color color) {
        auto o = thing("Wall", at, size, Body::Fixed);
        o.model = "@box", o.material.color = color;
        l.objects.push_back(o);
    };
    l.objects.push_back(thing("Room", {0, 1.5f, 0}, {4, 3, 4}, Body::None, {{.type = "RoomLight"}}));
    wall({0, -.5f, 0}, {6, 1, 6}, 0xffffffu), wall({0, 3.5f, 0}, {6, 1, 6}, 0xffffffu), wall({0, 1.5f, 2.5f}, {4, 3, 1}, 0xffffffu), wall({0, 1.5f, -2.5f}, {4, 3, 1}, 0xffffffu);
    wall({-2.5f, 1.5f, 0}, {1, 3, 6}, 0xff0000u), wall({2.5f, 1.5f, 0}, {1, 3, 6}, 0xffffffu);
    l.lights.clear(), l.sunlight = 0, l.ambient = 1;
    const auto sky = buildEnvironment("", {1, 1, 1}, {1, 1, 1}, {1, 1, 1});
    RoomFiles files;
    auto light = [&] {
        const auto found = roomsOf(l, l.matrices(), {});
        return lightRoom(found.at(0), l, l.matrices(), l.lights, sky, files);
    };
    const auto dark = light();
    CHECK(dark.size[0] == 4 && dark.size[1] == 3 && dark.points.size() == 4 * 3 * 4 * 12)
    CHECK(std::ranges::max(dark.points) < 1e-4f && std::ranges::max(dark.mirror) < 1e-4f)
    const auto closed = roomState(roomsOf(l, l.matrices(), {})[0], l, l.matrices(), l.lights);
    l.objects[2].visible = false; // No ceiling.
    CHECK(closed != roomState(roomsOf(l, l.matrices(), {})[0], l, l.matrices(), l.lights))
    const auto open = light();
    auto at = [&](const RoomLight& r, int x, int y, int z, int color, int k) { return r.points[size_t(((z * 3 + y) * 4 + x) * 12 + color * 4 + k)]; };
    CHECK(at(open, 1, 2, 1, 1, 0) > at(open, 1, 0, 1, 1, 0) && at(open, 1, 0, 1, 1, 0) > .1f && at(open, 1, 0, 1, 1, 2) > 0) // Brighter near the hole, and from above.
    CHECK(at(open, 0, 1, 1, 0, 0) > at(open, 0, 1, 1, 1, 0) * 1.05f) // Red by the red wall.
    // A white room around a white sky: what is between white walls gets as much as in the open, less what they take.
    for (float v : open.points)
        CHECK(std::isfinite(v) && std::abs(v) < 8)
    std::cout << "Light in rooms passed\n";
    return 0;
}
static int limbs(const fs::path& assets) {
    const auto file = (assets / "walker.glb").string();
    const auto rig = Rig::load(file);
    auto node = [&](const char* name) { return size_t(std::find(rig->names.begin(), rig->names.end(), name) - rig->names.begin()); };
    auto place = [](const Matrix& m) { return Vec3{m.m[12], m.m[13], m.m[14]}; };
    { // A bone is inside its own skin, also far ahead or behind.
        const auto nodes = rig->solve({{{"walk", 1, 0, true, .25f, 1}}});
        const auto skin = RigSkin::load(file + "#pose1.0");
        std::vector<LitVertex> out;
        deform(skin, nodes, out);
        Vec3 sum{};
        float n = 0;
        for (size_t v = 0; v < out.size(); v++)
            if (skin.weights[v][0] > .9f && skin.nodes[skin.joints[v][0]] == node("l_foot"))
                sum += out[v].pos, n++;
        CHECK(std::abs(place(nodes[node("l_foot")]).z) > .3f && length(sum * (1 / n) - place(nodes[node("l_foot")])) < .12f)
    }
    auto person = [&](std::vector<Component> parts, float clip) {
        Level l;
        l.objects = importGltf(file);
        l.objects[0].components[0].values["clip"] = clip;
        for (auto& c : parts)
            l.objects[0].components.push_back(c);
        return l;
    };
    auto bones = [&](const Components& parts) { // In the world.
        auto out = rig->solve(parts.motions().begin()->second);
        for (auto& m : out) {
            const auto own = m, scene = parts.pose(2);
            for (int r = 0; r < 4; r++)
                for (int c = 0; c < 4; c++)
                    m.m[r * 4 + c] = own.m[r * 4] * scene.m[c] + own.m[r * 4 + 1] * scene.m[4 + c] + own.m[r * 4 + 2] * scene.m[8 + c] + own.m[r * 4 + 3] * scene.m[12 + c];
        }
        return out;
    };
    { // One foot on a step of 20 cm, then both on a slope.
        auto l = person({{"FootPlant"}}, 0);
        l.objects.push_back(thing("Floor", {0, -.5f, 0}, {20, 1, 20}, Body::Fixed)), l.objects.push_back(thing("Step", {.5f, .1f, 0}, {1, .2f, 2}, Body::Fixed));
        for (size_t i : {l.objects.size() - 1, l.objects.size() - 2})
            l.objects[i].model = "@box";
        auto stand = [&] {
            Physics physics(l);
            Components parts(physics);
            for (int i = 0; i < 90; i++)
                parts.step(1 / 60.f);
            auto out = bones(parts);
            return std::array{place(out[node("l_foot")]), place(out[node("r_foot")]), place(out[node("hips")]), unit(Vec3{out[node("l_foot")].m[4], out[node("l_foot")].m[5], out[node("l_foot")].m[6]})};
        };
        auto a = stand();
        if (a[0].x < 0)
            std::swap(a[0], a[1]);
        l.objects.pop_back();
        const auto flat = stand();
        std::cout << "Feet at " << a[0].y << " and " << a[1].y << " m, hips " << a[2].y << " and " << flat[2].y << "\n";
        CHECK(std::abs(a[0].y - a[1].y - .2f) < .015f && std::abs(a[1].y - flat[1].y) < .015f && std::abs(a[2].y - flat[2].y) < .01f)
        l.objects.back().transform = {{0, -.5f, 0}, {0, 0, .3f}, {20, 1, 20}};
        const auto slope = stand();
        const float lower = std::min(slope[0].y, slope[1].y), upper = std::max(slope[0].y, slope[1].y);
        std::cout << "On a slope " << lower << " and " << upper << ", hips " << slope[2].y << "\n";
        CHECK(upper - lower > .04f && slope[2].y < flat[2].y - .005f && std::acos(std::clamp(dot(slope[3], flat[3]), -1.f, 1.f)) > .25f)
    }
    { // The head follows the player, but does not turn round.
        auto l = person({{"HeadLook"}}, 0);
        l.objects.push_back(thing("Floor", {0, -.5f, 0}, {40, 1, 40}, Body::Fixed));
        l.objects.back().model = "@box";
        auto angle = [&](Vec3 at) {
            Physics physics(l);
            Components parts(physics);
            Character who(physics, at);
            for (int i = 0; i < 120; i++)
                parts.step(1 / 60.f, &who);
            const auto now = bones(parts)[node("head")], rest = rig->solve()[node("head")];
            Vec3 ahead{};
            for (int k : {0, 4, 8}) // The figure looks along -Z of its own space.
                ahead += unit(Vec3{now.m[k], now.m[k + 1], now.m[k + 2]}) * -unit(Vec3{rest.m[k], rest.m[k + 1], rest.m[k + 2]}).z;
            return std::atan2(ahead.x, ahead.z) * 180 / pi;
        };
        const float side = angle({3, 0, 3}), other = angle({-3, 0, 3}), behind = angle({.2f, 0, -3}), away = angle({12, 0, 12});
        std::cout << "The head turns " << side << ", " << other << ", " << behind << " and " << away << " degrees\n";
        CHECK(std::abs(side - 45) < 11 && std::abs(other + 45) < 11 && std::abs(behind) < 10 && std::abs(away) < 10)
    }
    { // A clip for a character with other bones: other names and axes, arms that hang another way, and twice as large.
        auto big = *rig;
        std::vector<Quat> own(big.rest.size());
        for (auto i : big.order) {
            own[i] = unit(Quat::axis(unit(Vec3{1, float(i % 3), .5f}), .3f + float(i)));
            const Quat above = big.parents[i] < 0 ? Quat{} : own[size_t(big.parents[i])].inverse();
            big.rest[i].move = above.rotate(big.rest[i].move * 2.f), big.rest[i].turn = unit(above * big.rest[i].turn * own[i]);
        }
        big.clips.clear();
        const auto plain = big.names;
        for (auto& n : big.names)
            n = "mixamorig:" + n;
        auto& arm = big.rest[node("l_arm")].turn;
        arm = unit(Quat::axis({0, 0, 1}, .7f) * arm);
        big.clips = big.borrow(*rig);
        float worst = 0, arms = 0;
        for (float t : {0.f, .2f, .55f, .8f}) {
            const Motion walks{{{"walk", 1, 0, true, t, 1}}};
            const auto a = rig->solve(walks), b = big.solve(walks);
            for (auto name : {"hips", "spine", "head", "l_shin", "l_foot", "r_foot", "r_fore"})
                worst = std::max(worst, length(place(a[node(name)]) * 2.f - place(b[node(name)])));
            arms = std::max(arms, length(unit(place(a[node("l_fore")]) - place(a[node("l_arm")])) - unit(place(b[node("l_fore")]) - place(b[node("l_arm")]))));
        }
        std::cout << "A clip of another character is " << worst << " m off, its arm " << arms << "\n";
        CHECK(worst < .002f && arms < .002f)
        // The same from characters that name their bones another way.
        for (std::map<std::string, std::string> words : {std::map<std::string, std::string>{{"hips", "pelvis"}, {"spine", "spine_01"}, {"head", "head"}, {"arm", "upperarm_?"}, {"fore", "lowerarm_?"}, {"hand", "hand_?"}, {"thigh", "thigh_?"}, {"shin", "calf_?"}, {"foot", "foot_?"}},
                                                         {{"hips", "mixamorig:Hips"}, {"spine", "mixamorig:Spine"}, {"head", "mixamorig:Head"}, {"arm", "mixamorig:#Arm"}, {"fore", "mixamorig:#ForeArm"}, {"hand", "mixamorig:#Hand"}, {"thigh", "mixamorig:#UpLeg"}, {"shin", "mixamorig:#Leg"}, {"foot", "mixamorig:#Foot"}},
                                                         {{"hips", "Bip01 Pelvis"}, {"spine", "Bip01 Spine"}, {"head", "Bip01 Head"}, {"arm", "Bip01 $ UpperArm"}, {"fore", "Bip01 $ Forearm"}, {"hand", "Bip01 $ Hand"}, {"thigh", "Bip01 $ Thigh"}, {"shin", "Bip01 $ Calf"}, {"foot", "Bip01 $ Foot"}},
                                                         {{"hips", "J_Bip_C_Hips"}, {"spine", "J_Bip_C_Chest"}, {"head", "J_Bip_C_Head"}, {"arm", "DEF-upper_arm.$"}, {"fore", "DEF-forearm.$"}, {"hand", "DEF-hand.$"}, {"thigh", "J_Bip_$_UpperLeg"}, {"shin", "J_Bip_$_LowerLeg"}, {"foot", "DEF-foot.$"}}}) {
            auto strange = big;
            strange.clips.clear();
            for (size_t i = 0; i < plain.size(); i++) {
                const bool left = plain[i].starts_with("l_"), right = plain[i].starts_with("r_");
                auto it = words.find(left || right ? plain[i].substr(2) : plain[i]);
                auto& n = strange.names[i] = it == words.end() ? "thing " + std::to_string(i) : it->second;
                for (auto [sign, word] : {std::pair{'?', left ? "l" : "r"}, {'$', left ? "L" : "R"}, {'#', left ? "Left" : "Right"}})
                    if (const auto at = n.find(sign); at != std::string::npos)
                        n.replace(at, 1, word);
            }
            strange.clips = strange.borrow(*rig);
            const Motion walks{{{"walk", 1, 0, true, .55f, 1}}};
            const auto a = big.solve(walks), b = strange.solve(walks);
            float off = 0;
            for (auto name : {"hips", "head", "l_shin", "l_foot", "r_foot", "r_fore"})
                off = std::max(off, length(place(a[node(name)]) - place(b[node(name)])));
            std::cout << "with the names of " << strange.names[node("l_shin")] << ": " << off << " m off\n";
            CHECK(off < .002f)
        }
        const auto copy = (fs::temp_directory_path() / "aqua-hero.glb").string();
        fs::copy_file(file, copy, fs::copy_options::overwrite_existing);
        fs::remove(Rig::borrowedFile(copy));
        CHECK(borrowClips(copy, file) == 4 && borrowClips(copy, file) == 4)
        const auto more = Rig::load(copy);
        CHECK(more->clips.size() == 8 && more->find("walk_2"))
        const auto a = more->solve({{{"walk", 1, 0, true, .4f, 1}}}), b = more->solve({{{"walk_2", 1, 0, true, .4f, 1}}});
        CHECK(length(place(a[node("l_foot")]) - place(b[node("l_foot")])) < .001f)
        Level packed;
        packed.objects = importGltf(copy);
        const auto folder = fs::temp_directory_path() / "aqua-hero-pack";
        fs::remove_all(folder);
        packLevel(packed, folder);
        const auto there = Level::load(folder / "game.level").objects.back().model;
        CHECK(Rig::load(there)->clips.size() == 8) // A game has them too.
        fs::remove_all(folder);
        const auto moved = copy + ".moved.glb";
        fs::remove(moved);
        moveAsset(copy, moved);
        releaseImports();
        CHECK(Rig::load(moved)->clips.size() == 8 && !fs::exists(Rig::borrowedFile(copy)))
        for (auto& gone : {moved, Rig::borrowedFile(moved), moved + ".meta"})
            fs::remove(gone);
        Rig stranger;
        stranger.names = {"a"}, stranger.rest.resize(1), stranger.parents = {-1}, stranger.order = {0};
        CHECK(rejects([&] { stranger.borrow(*rig); }))
    }
    { // A foot goes to an object like a hand, and what swings comes behind and then hangs as before.
        auto l = person({{"HandReach", {{"distance", 5}, {"fade", 0}}, "", "Cup, l_foot"}}, 0);
        const auto rest = place(rig->solve()[node("l_foot")]);
        l.objects.push_back(thing("Cup", rest + Vec3{.1f, .3f, .2f}, {.1f, .1f, .1f}, Body::None));
        Physics physics(l);
        Components parts(physics);
        parts.step(1 / 60.f);
        const float off = length(place(bones(parts)[node("l_foot")]) - parts.position(l.objects.size() - 1));
        auto s = person({{"SpringBone", {{"gravity", 0}}, "", "l_arm"}}, 0);
        Physics other(s);
        Components swings(other);
        auto lag = [&] { // Of the arm, seen from the character.
            const auto now = rig->solve(swings.motions().begin()->second);
            const auto free = rig->solve({swings.motions().begin()->second.layers});
            const auto at = place(now[node("l_fore")]), was = place(free[node("l_fore")]);
            return length(at - was);
        };
        for (int i = 0; i < 30; i++)
            swings.step(1 / 60.f);
        const float still = lag();
        for (int i = 1; i <= 10; i++)
            swings.move(0, {float(i) * .1f, 0, 0}, {}), swings.step(1 / 60.f);
        const float moving = lag();
        for (int i = 0; i < 240; i++)
            swings.step(1 / 60.f);
        std::cout << "The limb is " << off << " m from the object. What swings is " << still << ", " << moving << " and " << lag() << " m off\n";
        CHECK(off < .01f && still < .01f && moving > .05f && lag() < .01f)
    }
    { // Two rounds of the clip that goes 1.2 m forward.
        auto l = person({{"RootMotion"}}, 3);
        l.objects[0].transform.rotation.y = pi / 2;
        Physics physics(l);
        Components parts(physics);
        for (int i = 0; i < 150; i++)
            parts.step(1 / 60.f);
        const auto at = parts.position(0);
        const auto hips = place(bones(parts)[node("hips")]);
        std::cout << "The clip moved it " << length(at) << " m\n";
        CHECK(parts.running() == 2 && std::abs(length(at) - 3) < .02f && std::abs(at.z) < .02f && std::abs(hips.x - at.x) < .02f && std::abs(hips.z - at.z) < .02f)
    }
    { // A ball breaks a crate, but only when it is fast enough.
        auto volume = [](const std::vector<LitVertex>& mesh) {
            float out = 0;
            for (size_t i = 0; i + 2 < mesh.size(); i += 3)
                out += dot(mesh[i].pos, cross(mesh[i + 1].pos, mesh[i + 2].pos)) / 6;
            return std::abs(out);
        };
        for (auto model : {"@box", "@sphere"})
            for (float height : {.3f, 6.f}) {
                Level l;
                l.objects = {thing("Floor", {0, -.5f, 0}, {40, 1, 40}, Body::Fixed), thing("Crate", {0, .5f, 0}, model == std::string("@box") ? Vec3{2, 1, 1} : Vec3{1.25f, 1.25f, 1.25f}, Body::Fixed, {{"Shatter", {{"seconds", 3}}}}), thing("Ball", {0, 1.3f + height, 0}, {.5f, .5f, .5f}, Body::Dynamic)};
                l.objects[0].model = "@box", l.objects[1].model = model, l.objects[2].model = "@sphere", l.objects[2].mass = 20;
                Physics physics(l);
                Components parts(physics);
                std::optional<float> first;
                for (int i = 0; i < 180; i++) {
                    parts.step(1 / 60.f);
                    if (auto now = parts.meshes(); !first && now.contains(1))
                        first = volume(now.at(1));
                }
                CHECK(parts.running() == 1 && first.has_value() == (height > 1))
                if (!first)
                    continue;
                const auto mesh = parts.meshes().at(1);
                const auto [least, most] = std::ranges::minmax(mesh, {}, [](auto& v) { return v.pos.y; });
                std::cout << model << " in pieces has " << *first << " m3, and lies from " << least.pos.y << " to " << most.pos.y << "\n";
                CHECK(model == std::string("@box") ? std::abs(*first - 2) < .02f : *first > .9f && *first < 1.25f)
                CHECK(least.pos.y > -.06f && most.pos.y < 1.1f && std::abs(volume(mesh) - *first) < .03f)
                for (int i = 0; i < 120; i++)
                    parts.step(1 / 60.f);
                CHECK(!parts.meshes().contains(1) && parts.hidden().contains(1))
            }
    }
    { // Pieces that fall far break again. Nothing of them is lost.
        auto fallen = [](float again) {
            Level l;
            l.objects = {thing("Floor", {0, -.5f, 0}, {40, 1, 40}, Body::Fixed), thing("Crate", {0, 6, 0}, {2, 1, 1}, Body::Fixed, {{"Shatter", {{"pieces", 6}, {"channel", 1}, {"seconds", 0}, {"again", again}}}})};
            l.objects[0].model = l.objects[1].model = "@box";
            Physics physics(l);
            Components parts(physics);
            parts.send(1, true);
            for (int i = 0; i < 180; i++)
                parts.step(1 / 60.f);
            const auto mesh = parts.meshes().at(1);
            float volume = 0;
            for (size_t i = 0; i + 2 < mesh.size(); i += 3)
                volume += dot(mesh[i].pos, cross(mesh[i + 1].pos, mesh[i + 2].pos)) / 6;
            return std::pair{mesh.size(), std::abs(volume)};
        };
        const auto [few, whole] = fallen(0);
        const auto [many, same] = fallen(1);
        std::cout << "corners of pieces that break once/again " << few << " " << many << ", m3 " << whole << " " << same << "\n";
        CHECK(many > few * 3 / 2 && std::abs(whole - 2) < .02f && std::abs(same - whole) < .02f)
    }
    { // A pot: thin walls, and what is in it falls out.
        Level l;
        l.objects = {thing("Floor", {0, -.5f, 0}, {40, 1, 40}, Body::Fixed), thing("Pot", {0, .5f, 0}, {1, 1, 1}, Body::Fixed, {{"Shatter", {{"pieces", 16}, {"channel", 1}, {"seconds", 0}, {"hollow", .1f}, {"again", 1}}}})};
        l.objects[0].model = l.objects[1].model = "@box";
        Physics physics(l);
        Components parts(physics);
        parts.send(1, true);
        auto volume = [&] {
            const auto mesh = parts.meshes().at(1);
            float out = 0;
            for (size_t i = 0; i + 2 < mesh.size(); i += 3)
                out += dot(mesh[i].pos, cross(mesh[i + 1].pos, mesh[i + 2].pos)) / 6;
            return std::abs(out);
        };
        parts.step(1 / 60.f);
        const float thin = volume();
        for (int i = 0; i < 180; i++)
            parts.step(1 / 60.f);
        const auto mesh = parts.meshes().at(1);
        const float top = std::ranges::max(mesh, {}, [](auto& v) { return v.pos.y; }).pos.y;
        std::cout << "a pot has " << thin << " m3 of walls, then " << volume() << ", and lies up to " << top << " m\n";
        CHECK(std::abs(thin - (1 - .512f)) < .03f && std::abs(volume() - thin) < .01f && top < 1)
    }
    std::cout << "Feet, heads, clips that go and pieces passed\n";
    return 0;
}
static int voices(const std::string& assets) {
    const auto file = (fs::temp_directory_path() / "aqua-tone.wav").string();
    {
        std::vector<short> tone(44100);
        for (size_t k = 0; k < tone.size(); k++)
            tone[k] = short(12000 * std::sin(double(k) * 2 * pi * 441 / 44100));
        std::ofstream f(file, std::ios::binary);
        auto put = [&](uint32_t v, int bytes) { f.write(reinterpret_cast<const char*>(&v), bytes); };
        const uint32_t size = uint32_t(tone.size() * 2);
        f << "RIFF", put(36 + size, 4), f << "WAVEfmt ", put(16, 4), put(1, 2), put(1, 2), put(44100, 4), put(88200, 4), put(2, 2), put(16, 2), f << "data", put(size, 4);
        f.write(reinterpret_cast<const char*>(tone.data()), size);
    }
    Level l;
    l.objects = {thing("Car", {0, 0, 50}, {1, 1, 1}, Body::None, {Component{"Doppler"}}), thing("Music", {}, {1, 1, 1}, Body::None), thing("Person", {}, {1, 1, 1}, Body::None, {Component{"Speech"}, Component{"Lips"}})};
    l.objects[0].sound = {file, SoundSource::Start::Play, true, 1, 1, 200};
    l.objects[1].sound = {file, SoundSource::Start::Script, true, 1, 1, 0};
    l.objects[2].sound = {file, SoundSource::Start::Script, false, 1, 1, 200};
    Physics sim(l);
    Components parts(sim);
    Sounds sounds(l, false);
    auto places = sim.matrices();
    Camera ear;
    ear.eye = {}, ear.target = {0, 0, 1};
    std::vector<float> out;
    auto run = [&](int steps, float speed) { // Rounds of the tone in a second, and how loud it is.
        size_t rounds = 0, all = 0;
        float before = 0, most = 0;
        for (int i = 0; i < steps; i++) {
            places[0].m[14] += speed / 60;
            parts.step(1 / 60.f), sounds.update(parts, places, ear);
            out.assign(735 * 2, 0), sounds.mix(out.data(), 735);
            for (size_t k = 0; k < 735 && i >= steps / 2; k++, all++)
                rounds += before <= 0 && out[k * 2] > 0, before = out[k * 2], most = std::max(most, before);
        }
        return std::pair{float(rounds) * 44100 / float(all), most};
    };
    const float still = run(60, 0).first, nearer = run(60, -34.3f).first, gone = run(60, 34.3f).first;
    std::cout << "A car that stands, comes and goes sounds at " << still << ", " << nearer << " and " << gone << " Hz\n";
    CHECK(std::abs(still - 441) < 5 && std::abs(nearer - 490) < 7 && std::abs(gone - 401) < 7)
    parts.play(0, 0), parts.play(1, 1);
    const float alone = run(60, 0).second;
    CHECK(parts.voice(2) == 0)
    parts.play(2, 1), places[2].m[12] = 199; // Too far away to hear.
    const float under = run(50, 0).second;
    const float voice = parts.voice(2);
    run(60, 0);
    const float again = run(60, 0).second;
    std::cout << "Music " << alone << ", while someone speaks " << under << ", and then " << again << ". The voice is " << voice << "\n";
    CHECK(alone > .3f && std::abs(under / alone - .3f) < .03f && std::abs(again - alone) < .01f && std::abs(voice - .26f) < .03f && parts.voice(2) == 0)
    { // A group makes the music softer with a channel, and with a number that a Slider can change. Not what is beside it.
        Level g;
        g.objects = {thing("All", {}, {1, 1, 1}, Body::None, {{.type = "SoundGroup", .values = {{"volume", .5f}, {"channel", 2}, {"seconds", 0}}, .text = "loud.music"}}), thing("Inner", {}, {1, 1, 1}, Body::None, {{.type = "SoundGroup", .values = {{"dull", 1}, {"seconds", 0}}}}), thing("Music", {}, {1, 1, 1}, Body::None),
                     thing("Beside", {}, {1, 1, 1}, Body::None)};
        g.objects[2].sound = g.objects[3].sound = {file, SoundSource::Start::Script, true, 1, 1, 0};
        auto loud = [&](int which, bool channel, float kept, int parent) {
            g.objects[2].parent = parent;
            Physics still(g);
            Components world(still);
            Sounds mixer(g, false);
            world.keep("loud.music", kept), channel ? world.send(2, true) : void(), world.play(size_t(which));
            std::vector<float> wave;
            float most = 0;
            for (int i = 0; i < 20; i++) {
                world.step(1 / 60.f), mixer.update(world, still.matrices(), ear), wave.assign(735 * 2, 0), mixer.mix(wave.data(), 735);
                for (float x : wave)
                    most = i > 9 ? std::max(most, x) : 0;
            }
            return most;
        };
        const float all = loud(2, false, 1, 0), half = loud(2, true, 1, 0), less = loud(2, true, .5f, 0), beside = loud(3, true, .5f, 0);
        g.objects[1].parent = 0;
        const float dull = loud(2, false, 1, 1);
        std::cout << "Group: " << all << ", with its channel " << half << ", and half of that " << less << ". Beside " << beside << ", dull " << dull << "\n";
        CHECK(all > .3f && std::abs(half / all - .5f) < .02f && std::abs(less / all - .25f) < .02f && std::abs(beside - all) < .01f && dull < all * .9f && dull > all * .5f)
    }
    { // The mouth finds its shape, opens with the voice and closes after it.
        Level face;
        face.objects = importGltf(assets + "/face.glb");
        face.objects[0].components = {Component{"Lips"}};
        Physics still(face);
        Components talks(still);
        auto mouth = [&](float loud) {
            talks.voice(0, loud);
            for (int i = 0; i < 60; i++)
                talks.step(1 / 60.f);
            auto it = talks.motions().find(0);
            return it == talks.motions().end() || !it->second.shapes.contains("open") ? 0.f : it->second.shapes.at("open").value;
        };
        CHECK(std::abs(mouth(.1f) - .5f) < .01f && mouth(1) > .99f && mouth(0) == 0)
    }
    fs::remove(file);
    std::cout << "Voices passed\n";
    return 0;
}
static int shapes() {
    auto volume = [](const std::vector<LitVertex>& mesh) { // Below zero when the sides are inside out.
        for (size_t i = 0; i + 2 < mesh.size(); i += 3)
            if (dot(cross(mesh[i + 1].pos - mesh[i].pos, mesh[i + 2].pos - mesh[i].pos), mesh[i].normal + mesh[i + 1].normal + mesh[i + 2].normal) < -1e-4f)
                return -1.f;
        float out = 0;
        for (size_t i = 0; i + 2 < mesh.size(); i += 3)
            out += dot(mesh[i].pos, cross(mesh[i + 1].pos, mesh[i + 2].pos)) / 6;
        return out;
    };
    auto drop = [](Level l, Vec3 at, int steps = 240) { // Where a ball comes to lie.
        l.objects.push_back(thing("Ball", at, {.4f, .4f, .4f}, Body::Dynamic)), l.objects.back().model = "@sphere";
        Physics sim(l);
        for (int i = 0; i < steps; i++)
            sim.step(1.f / 60);
        return sim.position(l.objects.size() - 1);
    };
    { // Two balls in one, and then a hole through them.
        Level l;
        l.objects = {thing("Rock", {3, 0, 0}, {1, 1, 1}, Body::Fixed, {Component{"Blend", {{"smooth", 0}, {"detail", 64}}}})};
        auto add = [&](const char* name, const char* model, Vec3 at, Vec3 size) {
            auto o = thing(name, at, size, Body::None);
            o.model = model, o.parent = 0, l.objects.push_back(o);
        };
        CHECK(pathMesh(l, l.matrices(), 0).empty())
        add("Ball", "@sphere", {0, 0, 0}, {2, 2, 2});
        const float one = volume(pathMesh(l, l.matrices(), 0));
        add("Ball", "@sphere", {1.2f, 0, 0}, {2, 2, 2});
        const float two = volume(pathMesh(l, l.matrices(), 0));
        l.objects[0].components[0].values["smooth"] = 1;
        const auto soft = pathMesh(l, l.matrices(), 0);
        add("Hole", "@box", {0, 0, 0}, {.8f, 4, .8f});
        const auto holed = pathMesh(l, l.matrices(), 0);
        std::cout << "m3 of one ball/two/melted/with a hole " << one << " " << two << " " << volume(soft) << " " << volume(holed) << "\n";
        CHECK(std::abs(one - 4.19f) < .06f && two > one * 1.6f && two < one * 2 && volume(soft) > two + .1f && volume(holed) < volume(soft) - .8f)
        CHECK(std::ranges::all_of(soft, [](auto& v) { return std::abs(length(v.normal) - 1) < .01f && v.pos.x > 1.9f; }))
        CHECK(isHole(l, 1) && isHole(l, 3) && !isHole(l, 0))
        CHECK(drop(l, {3, 3, 0}, 60).y < -1 && drop(l, {4.2f, 3, 0}, 45).y > 1) // Through the hole, and onto the rock.
    }
    { // One can walk up the stairs, straight and around.
        for (float turn : {0.f, 270.f}) {
            Level l;
            l.objects = {thing("Floor", {0, -.5f, 0}, {40, 1, 40}, Body::Fixed), thing("Stairs", {0, 1.5f, 0}, turn ? Vec3{4, 3, 4} : Vec3{2, 3, 5}, Body::Fixed, {Component{"Stairs", {{"turn", turn}}}})};
            l.objects[0].model = l.objects[1].model = "@box";
            Physics sim(l);
            Character person(sim, {0, 0, turn ? 1.4f : -3.2f}, .3f, 1.8f);
            float top = 0;
            for (int i = 0; i < 600; i++) {
                const Vec3 at = person.feet();
                const Vec3 way = turn ? unit(cross({0, 1, 0}, flat(at))) + unit(flat(at)) * (1.4f - length(flat(at))) : Vec3{0, 0, 1};
                person.move(way * 1.5f, 1.f / 60), sim.step(1.f / 60);
                top = std::max(top, person.feet().y);
            }
            std::cout << "stairs with a turn of " << turn << " go to " << top << " m\n";
            CHECK(std::abs(top - 3) < .1f)
        }
    }
    { // A building: solid floors, an open door, and a roof over all.
        Level l;
        l.objects = {thing("House", {0, 3, 0}, {12, 6, 9}, Body::Fixed, {Component{"Building"}})};
        l.objects[0].model = "@box";
        for (float part : {1.f, 2.f, 3.f}) {
            auto o = thing("Part", {}, {1, 1, 1}, Body::None, {Component{"Building", {{"part", part}}}});
            o.model = "@box", o.parent = 0, l.objects.push_back(o);
        }
        const auto poses = l.matrices();
        const auto walls = pathMesh(l, poses, 0), roof = pathMesh(l, poses, 1), glass = pathMesh(l, poses, 2), floors = pathMesh(l, poses, 3);
        const auto top = std::ranges::max(roof, {}, [](auto& v) { return v.pos.y; }).pos.y;
        std::cout << "a building has " << volume(walls) << " m3 of wall, " << glass.size() / 36 << " windows, and is " << top << " m high\n";
        CHECK(volume(walls) > 20 && volume(walls) < 60 && glass.size() / 36 == 2 * (5 + 5 + 3 + 3) - 1 && top > 9 && top < 9.7f && !floors.empty())
        CHECK(std::ranges::all_of(walls, [](auto& v) { return std::abs(v.pos.x) < 6.001f && v.pos.y > -.001f && v.pos.y < 6.001f && std::abs(v.pos.z) < 4.501f; }))
        CHECK(std::abs(drop(l, {3, 5, 0}).y - 3.2f) < .05f && drop(l, {0, 12, 1}, 60).y > 6)
        Physics sim(l);
        const auto door = sim.raycast({0, 1, -8}, {0, 0, 1}, 20), wall = sim.raycast({1.2f, 1, -8}, {0, 0, 1}, 20);
        CHECK(door && door->point.z > 4 && wall && std::abs(wall->point.z + 4.5f) < .01f)
        { // An L: nothing is in the missing corner, the walls and the roof go around it, and the floors end there.
            Level bent = l;
            for (auto& o : bent.objects)
                o.components[0].values["corner_x"] = .4f, o.components[0].values["corner_z"] = .5f;
            for (float pitch : {0.f, 35.f}) {
                for (auto& o : bent.objects)
                    o.components[0].values["pitch"] = pitch;
                const auto place = bent.matrices();
                for (size_t part : {0, 1, 2, 3})
                    for (auto& v : pathMesh(bent, place, part))
                        CHECK(v.pos.x < 1.2f + (part == 1 ? .36f : .001f) || v.pos.z < (part == 1 ? .36f : .001f))
                Physics solid(bent);
                const auto back = solid.raycast({4, 1.2f, 8}, {0, 0, -1}, 20), inside = solid.raycast({8, .4f, 3}, {-1, 0, 0}, 20), over = solid.raycast({4, 20, 3}, {0, -1, 0}, 40);
                CHECK(back && back->point.z < .26f && back->point.z > -.3f && inside && std::abs(inside->point.x - 1.2f) < .01f && !over)
                for (Vec3 at : {Vec3{4, 20, -2}, {-3, 20, 3}, {-3, 20, -2}, {1, 20, -.1f}})
                    CHECK(solid.raycast(at, {0, -1, 0}, 14.2f)) // The roof is over all of the rest.
            }
        }
        // A tower: one can go in at the front, and up the stairs, where the railing holds. The walls are round.
        for (auto& o : l.objects)
            o.components[0].values["round"] = 1, o.components[0].values["pitch"] = 0;
        l.objects[0].transform = {{0, 3, 0}, {}, {12, 6, 12}};
        const auto bare = pathMesh(l, l.matrices(), 3).size();
        for (auto& o : l.objects)
            o.components[0].values["rail"] = 1;
        const auto ring = pathMesh(l, l.matrices(), 0);
        CHECK(pathMesh(l, l.matrices(), 3).size() > bare)
        CHECK(std::ranges::all_of(ring, [](auto& v) { const float r = length(flat(v.pos)); return r < 6.001f && r > 5.72f; }))
        Physics tower(l);
        for (int i = 0; i < 16; i++) { // Each way out at the height of the posts between floors, and one through the door.
            const Vec3 way = heading(float(i) * pi / 8 + .05f);
            CHECK(tower.raycast(way * 9 + Vec3{0, .4f, 0}, way * -1, 4).has_value() == (i != 8))
        }
        const float side = -5.75f * std::sqrt(1 - std::pow((16 * .27f / 2 + 1) / 5.75f, 2.f));
        Character person(tower, {side + .55f, .1f, -3.2f});
        Vec3 velocity{};
        for (int i = 0; i < 240; i++)
            velocity = walk(person, velocity, Vec3{0, 0, person.feet().z < 2.6f ? 3.f : 0.f}, false, 1 / 60.f);
        const float up = person.feet().y;
        person.place({side + 2, 3.1f, 0});
        for (int i = 0; i < 180; i++) // Against the railing: it does not fall down the hole.
            velocity = walk(person, velocity, {-3, 0, 0}, false, 1 / 60.f);
        std::cout << "in the tower the stairs go to " << up << " m, and at the railing one stays at " << person.feet().y << " m\n";
        CHECK(std::abs(up - 3) < .15f && std::abs(person.feet().y - 3) < .15f && person.feet().x > side + 1.1f)
    }
    std::cout << "Shapes, stairs and buildings passed\n";
    return 0;
}
static int elements() {
    { // Fire goes along a row of crates, but not over a gap. One in the rain under the open sky goes out.
        Level l;
        l.objects = {thing("Floor", {0, -.5f, 0}, {60, 1, 60}, Body::Fixed)};
        for (float x : {0.f, 1.5f, 3.f, 12.f})
            l.objects.push_back(thing("Crate", {x, .5f, 0}, {1, 1, 1}, Body::Fixed, {Component{"Fire", {{"burning", x == 0.f}, {"warm", 2}, {"seconds", 8}, {"gone", 1}}}}));
        for (auto& o : l.objects)
            o.model = "@box";
        auto burns = [&](Components& parts) {
            std::vector<bool> out;
            for (size_t i = 1; i < 5; i++)
                out.push_back(valueOf(parts.object(i).components[0], "burning", 0) >= 1);
            return out;
        };
        Physics sim(l);
        Components parts(sim);
        auto run = [&](Components& on, float seconds) {
            for (int i = 0; i < int(seconds * 60); i++)
                on.step(1 / 60.f);
        };
        run(parts, 1);
        CHECK(burns(parts) == std::vector<bool>({true, false, false, false}) && parts.lamps(l.matrices()).size() == 1 && !parts.particles().empty())
        run(parts, 2);
        CHECK(burns(parts) == std::vector<bool>({true, true, false, false}))
        run(parts, 2.5f);
        CHECK(burns(parts) == std::vector<bool>({true, true, true, false}))
        run(parts, 10);
        CHECK(burns(parts) == std::vector<bool>({false, false, false, false}) && parts.hidden() == std::set<size_t>({1, 2, 3}) && parts.running() == 4)
        l.objects.push_back(thing("Sky", {}, {1, 1, 1}, Body::None, {Component{"Weather", {{"rain", 1}, {"fade", 0}}}}));
        Physics wet(l);
        Components rain(wet);
        run(rain, 7);
        CHECK(burns(rain) == std::vector<bool>({false, false, false, false}) && rain.hidden().empty())
    }
    { // Lightning is bright for a moment, hurts what it strikes, and sets it on fire.
        Level l;
        l.objects = {thing("Tower", {}, {80, 1, 80}, Body::Fixed, {Component{"Fire"}}), thing("Sky", {}, {1, 1, 1}, Body::None, {Component{"Storm", {{"every", 1}, {"reach", 10}}}})};
        l.objects[0].model = "@box", l.objects[1].model.clear();
        Physics sim(l);
        Components parts(sim);
        float most = 0;
        size_t drawn = 0;
        for (int i = 0; i < 180; i++) {
            parts.step(1 / 60.f), most = std::max(most, parts.air().flash);
            for (auto& p : parts.particles())
                drawn = std::max(drawn, p.all.size());
        }
        CHECK(most > 2.9f && drawn >= 96 && valueOf(parts.object(0).components[0], "burning", 0) >= 1)
        Level lit = l;
        Air air;
        air.flash = 3, setAir(lit, l, air);
        CHECK(std::abs(lit.sunlight - l.sunlight - 3) < .001f)
    }
    { // A ball that fell is where it was, and falls again.
        Level l;
        l.objects = {thing("Floor", {0, -.5f, 0}, {60, 1, 60}, Body::Fixed), thing("Ball", {0, 10, 0}, {1, 1, 1}, Body::Dynamic), thing("Time", {}, {1, 1, 1}, Body::None, {Component{"Rewind", {{"channel", 3}, {"tell", 4}, {"speed", 2}}}})};
        l.objects[1].model = "@sphere", l.objects[0].model = "@box", l.objects[2].model.clear();
        Physics sim(l);
        Components parts(sim);
        auto run = [&](int steps) {
            for (int i = 0; i < steps; i++)
                parts.step(1 / 60.f);
            return sim.position(1).y;
        };
        const float half = run(60), low = run(120);
        parts.send(3, true);
        const float back = run(60);
        const bool told = parts.on(4);
        const float start = run(60);
        parts.send(3, false);
        const float again = run(120);
        std::cout << "a ball after 1 s/3 s/back 2 s/all the way/again " << half << " " << low << " " << back << " " << start << " " << again << "\n";
        CHECK(low < .6f && std::abs(back - half) < .5f && told && !parts.on(4) && start > 9.9f && again < .6f)
    }
    { // A button can begin the level again. While a level loads, only its own canvas shows.
        Level l;
        for (float does : {1.f, 2.f, 3.f}) {
            auto o = thing("Button", {}, {1, 1, 1}, Body::None, {Component{"Button", {{"does", does}}}});
            l.objects = {thing("Menu", {}, {1, 1, 1}, Body::None, {Component{"Canvas", {{"menu", 1}}}}), o};
            l.objects[1].parent = 0;
            Physics sim(l);
            Components parts(sim);
            Interface screen;
            parts.step(1 / 60.f);
            CHECK(parts.asked() == Components::Ask::None)
            for (bool down : {false, true, false, false})
                screen.frame(parts.controls(), [&](size_t i) { return parts.object(i).parent; }, parts.kept(), {.x = 640, .y = 360, .down = down}, 1280, 720), parts.step(1 / 60.f);
            CHECK(parts.asked() == Components::Ask(int(does)))
        }
        l.objects = {thing("Loading", {}, {1, 1, 1}, Body::None, {Component{"Canvas", {{"loading", 1}}}}), thing("Hud", {}, {1, 1, 1}, Body::None, {Component{"Canvas"}}), thing("A", {}, {1, 1, 1}, Body::None, {Component{"Text"}}), thing("B", {}, {1, 1, 1}, Body::None, {Component{"Text"}})};
        l.objects[2].parent = 0, l.objects[3].parent = 1;
        Physics sim(l);
        Components parts(sim);
        const auto only = loadingScreen(parts.controls(), [&](int i) { return l.objects[size_t(i)].parent; });
        CHECK(only.size() == 2 && only[0].first == 0 && only[1].first == 2)
    }
    { // Rooms: one can go from the middle to each square that is open, nothing is open at the edge, and each seed has its own.
        std::set<std::vector<char>> kinds;
        size_t most = 0;
        for (int seed = 0; seed < 60; seed++) {
            const auto plan = roomPlan(Component("Rooms", {{"seed", float(seed)}, {"rooms", float(1 + seed % 15)}, {"corridor", float(1 + seed % 3)}}), {60, 3, 44});
            CHECK(plan.wide == 30 && plan.deep == 22 && plan.at(plan.wide / 2, plan.deep / 2))
            std::vector<char> seen(plan.open.size());
            std::vector<std::pair<int, int>> next{{plan.wide / 2, plan.deep / 2}};
            while (!next.empty()) {
                const auto [x, z] = next.back();
                next.pop_back();
                if (!plan.at(x, z) || std::exchange(seen[size_t(z * plan.wide + x)], char(1)))
                    continue;
                CHECK(x > 0 && (z > 0 || (x >= plan.wide / 2 && x < plan.wide / 2 + 1 + seed % 3)) && x < plan.wide - 1 && z < plan.deep - 1)
                next.insert(next.end(), {{x + 1, z}, {x - 1, z}, {x, z + 1}, {x, z - 1}});
            }
            CHECK(seen == plan.open && plan.at(plan.wide / 2, 0))
            kinds.insert(plan.open), most = std::max(most, plan.rooms.size());
        }
        CHECK(kinds.size() == 60 && most > 9)
        for (float tiny : {.1f, 3.f})
            CHECK(!roomPlan(Component("Rooms", {{"square", 50}}), {tiny, 1, tiny}).rooms.empty())
        Level l;
        l.objects = {thing("Rooms", {0, 1.5f, 0}, {60, 3, 44}, Body::Fixed, {Component{"Rooms"}}), thing("Floor", {}, {1, 1, 1}, Body::None, {Component{"Rooms", {{"part", 1}}}})};
        l.objects[0].model = l.objects[1].model = "@box", l.objects[1].parent = 0;
        Physics sim(l);
        Character person(sim, {0, .3f, 0});
        Vec3 velocity{};
        float highest = 0;
        for (int i = 0; i < 1200; i++) // Against walls all the time, and never through one.
            velocity = walk(person, velocity, heading(float(i / 120) * 2.4f) * 6, false, 1 / 60.f), highest = std::max(highest, std::abs(person.feet().y - .2f));
        const auto plan = roomPlan(l.objects[0].components[0], {60, 3, 44});
        std::cout << "in the rooms the feet are at most " << highest << " m off the floor, and end at " << person.feet().x << " " << person.feet().z << "\n";
        CHECK(highest < .15f && plan.at(int(person.feet().x / 2 + 15), int(person.feet().z / 2 + 11)) && length(flat(person.feet())) > 1)
    }
    { // What the makers made remembers how, also after it moves.
        const auto tone = sounds::like(sounds::some(3, 5), 9);
        textures::Recipe wall;
        wall.pattern = textures::Pattern::Cobbles, wall.values[textures::Deep] = 1.7f, wall.color = {.1f, .22f, .37f}, wall.seed = 44;
        CHECK(sounds::recipe(sounds::text(tone)) == tone && textures::recipe(textures::text(wall)) == wall)
        for (const char* wrong : {"", "sound", "sound 9", "sound 1 2 3", "texture 0 1", "sound 0 nan"})
            CHECK(!sounds::recipe(wrong) && !textures::recipe(wrong))
        fs::remove_all("maker-test"), fs::create_directories("maker-test");
        std::ofstream("maker-test/a.wav", std::ios::binary) << sounds::wav(sounds::make(tone));
        CHECK(keptRecipe("maker-test/a.wav").empty())
        const auto id = assetId("maker-test/a.wav");
        keepRecipe("maker-test/a.wav", sounds::text(tone));
        moveAsset("maker-test/a.wav", "maker-test/b.wav");
        CHECK(assetId("maker-test/b.wav") == id && sounds::recipe(keptRecipe("maker-test/b.wav")) == tone)
        fs::remove_all("maker-test");
    }
    { // Recorded play goes the same way again, and says what differs after a change.
        fs::remove_all("play-test"), fs::create_directories("play-test");
        const auto rules = (fs::absolute("play-test") / "Level.brain").string();
        Brain::parse("brain 1\nrules \"\"\n  when \"Crate\" what 14 value 100 times 1\n    number \"coins\" value 2\n  when \"\" what 15 value 3\n    number \"jumps\"\n").save(rules);
        Level l;
        l.objects = {thing("Floor", {0, -.5f, 0}, {60, 1, 60}, Body::Fixed), thing("Rules", {}, {1, 1, 1}, Body::None, {{.type = "Rules", .file = rules}}), thing("Crate", {0, .5f, 4}, {1, 1, 1}, Body::Dynamic)};
        PlayRecord record{.level = "Levels/A.level", .start = {0, .05f, 0}};
        {
            playByNumbers();
            Physics sim(l);
            Components parts(sim);
            Character body(sim, record.start);
            Vec3 velocity{}, home = record.start;
            for (int i = 0; i < 800; i++) {
                PlayMoment m{.ahead = i < 500 ? 1.f : 0.f, .yaw = float(i) * .001f, .keys = uint16_t(i % 180 == 100 ? PlayMoment::Jump | 1 << int(Act::Jump) : 0)};
                playMoment({sim, parts, body, nullptr, velocity, home}, m, float(FixedClock<>::step)), record.add(m, body.feet());
            }
            record.kept = parts.kept();
        }
        CHECK(record.kept.at("coins") == 2 && record.kept.at("jumps") >= 4 && record.places.size() == 6 && length(record.places[3]) > 5)
        record.save("play-test/a.play");
        const auto again = PlayRecord::load("play-test/a.play");
        CHECK(again.moments == record.moments && again.level == record.level && again.kept == record.kept && again.start.y == record.start.y)
        const auto start = std::chrono::steady_clock::now();
        const auto same = checkPlay(again, l);
        std::cout << "recorded play again, in " << std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - start).count() << " ms: " << (same.empty() ? "the same" : same) << "\n";
        CHECK(same.empty())
        auto other = l;
        other.objects.push_back(thing("Wall", {0, 1, 6}, {40, 4, 1}, Body::Fixed));
        const auto wall = checkPlay(again, other);
        Brain::parse("brain 1\nrules \"\"\n  when \"Crate\" what 14 value 100 times 1\n    number \"coins\" value 3\n  when \"\" what 15 value 3\n    number \"jumps\"\n").save(rules);
        const auto number = checkPlay(again, l);
        std::cout << wall << "\n" << number << "\n";
        CHECK(wall.starts_with("After ") && number.find("coins is 3") != std::string::npos)
        for (const char* wrong : {"", "play 2\n", "play 1\nlevel \"a\"\n", "play 1\nlevel \"a\"\nstart 0 0 0 0\ndo 99999999 0 0 0 0 0\n", "play 1\nlevel \"a\"\nstart 0 0 0 0\ndo 120 0 0 0 0 0\n"}) {
            std::ofstream("play-test/wrong.play") << wrong;
            CHECK(rejects([] { PlayRecord::load("play-test/wrong.play"); }))
        }
        fs::remove_all("play-test");
    }
    { // Rules without code: once at 1 s, they move a door, count, hide a lamp and make a copy. Time that goes back undoes that.
        const auto file = (fs::absolute("rules-test") / "Level.brain").string();
        fs::create_directories("rules-test");
        Brain::parse("brain 1\nrules \"\"\n  when \"\" what 17 value 1 times 1\n    number \"coins\" value 5\n    show \"Lamp\" on 0\n    move \"Nothing\"\n    move \"Door\" y 2 seconds 1\n    channel \"\" channel 9\n"
                     "  when \"coins\" what 8 value 5\n    brain \"Inner\"\n  when \"Lamp\" what 16\n    note \"seen\" add 1\n").save(file);
        Brain::parse("brain 1\nsteps \"\"\n  wait \"\" low 0.1 high 0.1\n  number \"inner\"\n").save("rules-test/Inner.brain");
        Level l;
        l.objects = {thing("Rules", {}, {1, 1, 1}, Body::None, {{.type = "Rules", .file = file}}), thing("Door", {0, 1, 0}, {1, 1, 1}, Body::Fixed), thing("Lamp", {5, 1, 0}, {1, 1, 1}, Body::Fixed),
                     thing("Time", {}, {1, 1, 1}, Body::None, {Component{"Rewind", {{"channel", 3}}}})};
        Physics sim(l);
        Components parts(sim);
        CHECK(parts.running() == 2)
        auto run = [&](int steps) {
            for (int i = 0; i < steps; i++)
                parts.step(1 / 60.f);
        };
        run(50);
        CHECK(parts.position(1).y == 1 && parts.kept("coins") == 0 && !parts.hidden().contains(2))
        run(40);
        const float middle = parts.position(1).y;
        CHECK(parts.kept("coins") == 5 && parts.kept("inner") == 1 && parts.hidden().contains(2) && middle > 1.5f && middle < 2.5f && !parts.on(9))
        run(60);
        CHECK(std::abs(parts.position(1).y - 3) < .001f && parts.on(9) && parts.minds()->minds[0].notes.at("seen") == 1 && parts.minds()->minds[0].nodes.size() == 11)
        parts.send(3, true), run(110);
        std::cout << "door at 1.5 s and 2.5 s, and with time back at .6 s " << middle << " 3 " << parts.position(1).y << "\n";
        CHECK(std::abs(parts.position(1).y - 1) < .04f && parts.kept("coins") == 0 && !parts.hidden().contains(2))
        parts.send(3, false), run(90);
        CHECK(std::abs(parts.position(1).y - 3) < .001f && parts.kept("coins") == 5 && parts.hidden().contains(2))
        { // Saved, and in another run of the level: what is done stays done.
            const auto kept = parts.kept();
            const auto memory = parts.memory({0, 1, 2, 3});
            Physics next(l);
            Components later(next, kept, &memory);
            for (int i = 0; i < 150; i++)
                later.step(1 / 60.f);
            CHECK(later.kept("coins") == 5 && later.minds()->minds[0].notes.at("seen") == 1 && std::abs(later.position(1).y - 3) < .001f)
        }
        // A brain in another one: in its place, with the files it needs, and never inside itself.
        std::vector<size_t> places;
        const auto flat = Brain::load(file).flat(file, &places);
        CHECK(flat.nodes.size() == 13 && places.size() == 11 && flat.nodes[places[8]].kind == "steps" && flat.nodes[places[8]].depth == 2 && flat.nodes[places[9]].kind == "when")
        CHECK(assetDependencies(file).size() == 1 && assetDependencies(file)[0].filename() == "Inner.brain")
        CHECK(packLevel(l, "rules-test/game") == 1 && Brain::load("rules-test/game/assets/1/Level.brain").nodes.size() == 13)
        Brain::parse("brain 1\nfirst \"\"\n  brain \"Inner\"\n").save("rules-test/Inner.brain");
        CHECK(rejects([&] { Brain::load(file).flat(file); }))
        fs::remove_all("rules-test");
    }
    { // A plate that turns the time back while the ball lies on it: the ball leaves it that way, and time goes on.
        Level l;
        auto plate = thing("Plate", {0, .05f, 0}, {2, .5f, 2}, Body::Fixed, {Component{"Switch", {{"channel", 3}}}});
        plate.trigger = true;
        l.objects = {thing("Floor", {0, -.5f, 0}, {60, 1, 60}, Body::Fixed), thing("Ball", {0, 6, 0}, {1, 1, 1}, Body::Dynamic), plate, thing("Time", {}, {1, 1, 1}, Body::None, {Component{"Rewind", {{"channel", 3}}}})};
        l.objects[1].model = "@sphere";
        Physics sim(l);
        Components parts(sim);
        int turns = 0;
        bool was = false;
        for (int i = 0; i < 400; i++)
            parts.step(1 / 60.f), turns += parts.on(3) != std::exchange(was, parts.on(3));
        std::cout << "a plate turned the time back and on " << turns << " times\n";
        CHECK(turns >= 4)
    }
    { // What was made goes away as time goes back, and what went away comes back. After its time in the past it goes for good.
        struct Maker : Behaviour {
            bool did = false;
            explicit Maker(const Component&) {}
            void update(float) override {
                if (world->on(5) && !std::exchange(did, true))
                    world->copy(1);
            }
            void made(size_t i) override { world->bring(i, {3, 1, 0}); }
            std::vector<float> save() const override { return {float(did)}; }
            void load(const std::vector<float>& v) override { did = v.at(0) > 0; }
        };
        struct Leaver : Behaviour {
            float count = 0;
            explicit Leaver(const Component&) {}
            void update(float) override {
                count++;
                if (world->on(6) && self > 3)
                    world->discard(self);
            }
            std::vector<float> save() const override { return {count}; }
            void load(const std::vector<float>& v) override { count = v.at(0); }
        };
        registerComponent({"TestMaker", "", {}, ComponentType::Needs::Nothing, makeBehaviour<Maker>});
        registerComponent({"TestLeaver", "", {}, ComponentType::Needs::Nothing, makeBehaviour<Leaver>});
        Level l;
        l.objects = {thing("Time", {}, {1, 1, 1}, Body::None, {Component{"Rewind", {{"channel", 3}, {"seconds", 2}}}}), thing("Crate", {0, 1, 0}, {1, 1, 1}, Body::Fixed, {Component{"TestLeaver"}}),
                     thing("Maker", {}, {1, 1, 1}, Body::None, {Component{"TestMaker"}}), thing("Last", {}, {1, 1, 1}, Body::None, {Component{"TestLeaver"}})};
        Jobs jobs;
        Physics sim(l);
        Components parts(l, sim);
        Sounds sounds(l, false);
        Regions world(l, sim, parts, sounds, jobs);
        auto run = [&](int steps) {
            for (int i = 0; i < steps; i++)
                parts.step(1 / 60.f), world.update({});
        };
        auto counted = [&](size_t i) { return parts.memory({i}).saved.at(0).at(0); };
        run(20), parts.send(5, true), run(1), parts.send(5, false), run(39);
        CHECK(l.objects.size() == 5 && !parts.hidden().contains(4) && counted(4) == 39)
        parts.send(6, true), run(1), parts.send(6, false), run(20);
        CHECK(l.objects[4].name != "(empty)" && parts.hidden().contains(4) && parts.leaving(4) && world.copies().first.empty() && counted(4) == 40) // It stands still.
        parts.send(3, true), run(30);
        std::cout << "after going back 30 steps the crate has counted " << counted(4) << ", and the last one " << counted(3) << "\n";
        CHECK(!parts.hidden().contains(4) && !parts.leaving(4) && world.copies().first.size() == 1 && std::abs(counted(4) - 31) < 3 && std::abs(counted(3) - 51) < 3)
        run(35);
        CHECK(parts.hidden().contains(4) && std::abs(counted(3) - 16) < 3)
        parts.send(3, false), run(5);
        CHECK(!parts.hidden().contains(1) && parts.hidden().contains(4))
        parts.send(5, true), run(1), parts.send(5, false), run(10);
        CHECK(l.objects.size() == 6 && !parts.hidden().contains(5))
        parts.send(6, true), run(1), parts.send(6, false), run(100);
        CHECK(l.objects[5].name != "(empty)")
        run(40);
        CHECK(l.objects[4].name == "(empty)" && l.objects[5].name == "(empty)" && l.objects[3].name == "Last")
        parts.send(3, true), run(20), parts.send(3, false), run(20); // The list of components is shorter now.
        CHECK(parts.running() == 4)
    }
    { // Plants bend for the nearest things that can move, and for nothing else.
        Level l;
        l.objects = {thing("Land", {}, {1, 1, 1}, Body::Fixed), thing("Wall", {3, 1, 0}, {1, 1, 1}, Body::Fixed), thing("Far", {200, 1, 0}, {1, 1, 1}, Body::Dynamic), thing("Ball", {6, 1, 0}, {2, 2, 2}, Body::Dynamic)};
        l.objects[0].model = "@terrain", l.objects[1].model = l.objects[2].model = "@box", l.objects[3].model = "@sphere";
        auto land = std::make_shared<Terrain>(32, 64.f);
        l.objects[0].terrain = land;
        CHECK(Physics(l).matrices().size() == 4)
        {
            Physics sim(l);
            CHECK(Components(sim).pushing({}).empty())
        }
        land->kinds.push_back({.object = 1}), land->plants.push_back({0, 0, 0, 1, 0});
        Physics sim(l);
        Components parts(sim);
        Character person(sim, {-5, 0, 0});
        parts.step(1 / 60.f, &person);
        const auto all = parts.pushing({});
        CHECK(all.size() == 2 && std::abs(all[0][0] + 5) < .01f && std::abs(all[1][0] - 6) < .01f && all[1][1] < .1f && all[1][3] > 1)
    }
    std::cout << "Fire, storms and time passed\n";
    return 0;
}
static int makers(const std::string& assets) {
    for (size_t kind = 0; kind < sounds::kinds.size(); kind++)
        for (unsigned seed = 0; seed < 5; seed++) {
            const auto recipe = sounds::some(kind, seed);
            const auto sound = sounds::make(recipe);
            double power = 0;
            for (short s : sound)
                power += double(s) * s;
            const float seconds = float(sound.size()) / 44100;
            CHECK(sounds::some(kind, seed) == recipe && !(sounds::like(recipe, seed) == recipe) && seconds > .02f && seconds < 6 && std::sqrt(power / double(sound.size())) > 300)
            CHECK(std::abs(sound.back()) < 700) // It does not end in a click.
        }
    {
        sounds::Recipe tone;
        tone.wave = sounds::Wave::Sine, tone.values[sounds::Hold] = 1, tone.values[sounds::Fade] = .01f;
        const auto sound = sounds::make(tone);
        int ups = 0;
        for (size_t i = 1; i < 44100; i++)
            ups += sound[i - 1] < 0 && sound[i] >= 0;
        const auto file = sounds::wav(sound);
        CHECK(std::abs(ups - 440) <= 1 && file.size() == 44 + sound.size() * 2 && file.starts_with("RIFF"))
    }
    for (auto pattern : {textures::Pattern::Bricks, textures::Pattern::Tiles, textures::Pattern::Planks, textures::Pattern::Cobbles, textures::Pattern::Plaster}) {
        textures::Recipe recipe;
        recipe.pattern = pattern;
        const auto maps = textures::make(recipe, 128);
        // The step over the seam is not larger than those inside the picture.
        auto step = [&](const Image& p, int from, int to, bool rows) {
            int sum = 0;
            for (int k = 0; k < 128; k++)
                for (int c = 0; c < 3; c++)
                    sum += std::abs(p.pixels[size_t(((rows ? from : k) * 128 + (rows ? k : from)) * 4 + c)] - p.pixels[size_t(((rows ? to : k) * 128 + (rows ? k : to)) * 4 + c)]);
            return sum;
        };
        for (auto* image : {&maps.color, &maps.normal, &maps.surface})
            for (bool rows : {false, true}) {
                int most = 0;
                for (int k = 0; k + 1 < 128; k++)
                    most = std::max(most, step(*image, k, k + 1, rows));
                CHECK(most > 0 && step(*image, 127, 0, rows) <= most * 5 / 4)
            }
        CHECK(textures::make(recipe, 128).color.pixels == maps.color.pixels)
    }
    CHECK(rejects([] { textures::make({}, 4); }))

    // What goes out comes back: places, shapes, materials and pictures.
    const auto file = (fs::temp_directory_path() / "aqua-out.glb").string();
    Level l;
    l.objects = {thing("House \"A\"", {3, 1, -2}, {1, 2, 1}, Body::None), thing("Crate", {1, .5f, 2}, {1, .5f, 2}, Body::None), thing("Stairs", {-4, 1, 5}, {2, 2, 3}, Body::None, {Component{"Stairs"}}), thing("Hidden", {}, {1, 1, 1}, Body::None), thing("Other", {}, {1, 1, 1}, Body::None)};
    l.objects[0].model.clear(), l.objects[0].transform.rotation = {.2f, .9f, 0};
    l.objects[1].model = "@sphere", l.objects[1].parent = 0, l.objects[1].transform.rotation = {0, .4f, .3f};
    l.objects[2].model = l.objects[3].model = l.objects[4].model = "@box", l.objects[2].transform.rotation.y = .7f;
    l.objects[3].parent = 0, l.objects[3].visible = false;
    auto& look = l.objects[1].material;
    look.texture = assets + "/grid.ppm", look.color = {.5f, .25f, 1}, look.metallic = .7f, look.roughness = .2f, look.emissive = {4, 2, 0};
    look.coat = .5f, look.sheen = .25f, look.grain = -.75f, look.film = .125f, look.specular = 1.5f, look.cutout = .375f;
    l.objects[2].material.specular = .5f;
    writeFile(file, writeGlb(l, {0, 1, 2}));
    releaseImports();
    Level back;
    back.objects = importGltf(file);
    CHECK(back.objects.size() == 3 && back.objects[0].name == "House \"A\"" && back.objects[1].parent == 0 && back.objects[2].parent < 0)
    auto corners = [](const Level& level, size_t i, bool path) { // Around it, in the world.
        const auto poses = level.matrices();
        Vec3 low{1e9f, 1e9f, 1e9f}, high = low * -1, turns{};
        auto mesh = path ? pathMesh(level, poses, i) : readModel(level.objects[i].model);
        for (size_t k = 0; k + 2 < mesh.size(); k += 3) {
            if (!path)
                for (size_t c = k; c < k + 3; c++) {
                    const auto& m = poses[i].m;
                    const Vec3 p = mesh[c].pos;
                    mesh[c].pos = Vec3{m[0], m[1], m[2]} * p.x + Vec3{m[4], m[5], m[6]} * p.y + Vec3{m[8], m[9], m[10]} * p.z + Vec3{m[12], m[13], m[14]};
                }
            turns += cross(mesh[k + 1].pos - mesh[k].pos, mesh[k + 2].pos - mesh[k].pos) * (mesh[k].pos.x + 2 * mesh[k].pos.y);
        }
        for (auto& v : mesh)
            low = {std::min(low.x, v.pos.x), std::min(low.y, v.pos.y), std::min(low.z, v.pos.z)}, high = {std::max(high.x, v.pos.x), std::max(high.y, v.pos.y), std::max(high.z, v.pos.z)};
        return std::array{low, high, turns};
    };
    for (size_t i : {1, 2}) {
        const auto was = corners(l, i, i == 2), is = corners(back, i, false);
        const auto mesh = readModel(back.objects[i].model);
        for (size_t k = 0; k < mesh.size(); k += 3)
            CHECK(dot(unit(cross(mesh[k + 1].pos - mesh[k].pos, mesh[k + 2].pos - mesh[k].pos)), mesh[k].normal) > .5f)
        for (size_t k = 0; k < 3; k++)
            CHECK(length(was[k] - is[k]) < .002f)
    }
    auto& same = back.objects[1].material;
    CHECK(std::abs(same.color.g - .25f) < 1e-5f && std::abs(same.metallic - .7f) < 1e-5f && std::abs(same.roughness - .2f) < 1e-5f && std::abs(same.emissive.r - 4) < 1e-4f && std::abs(same.emissive.g - 2) < 1e-4f)
    CHECK(same.coat == .5f && same.sheen == .25f && std::abs(same.grain + .75f) < 1e-5f && same.film == .125f && same.specular == 1.5f && same.cutout == .375f && back.objects[2].material.cutout == 0 && back.objects[2].material.specular == .5f && back.objects[2].material.coat == 0)
    const auto was = readImage(look.texture), is = readImage(same.texture);
    CHECK(is.width == was.width && is.pixels == was.pixels)
    CHECK(rejects([&] { writeGlb(l, {3}); }))
    { // Lamps and a camera too, also without any shape.
        Level lit;
        lit.objects = {thing("Bulb", {1, 2, 3}, {1, 1, 1}, Body::None, {Component{"Lamp", {{"range", 9}, {"red", .5f}}}}), thing("Beam", {0, 1, 0}, {1, 1, 1}, Body::None, {Component{"Lamp", {{"kind", 1}, {"angle", 40}, {"soft", .25f}, {"intensity", 7}}}}),
                       thing("Eye", {4, 1, 0}, {1, 1, 1}, Body::None, {Component{"Camera", {{"angle", 40}}}})};
        for (auto& o : lit.objects)
            o.model.clear();
        lit.objects[1].transform.rotation = lit.objects[2].transform.rotation = {.3f, 1, 0};
        writeFile(file, writeGlb(lit, {0, 1, 2})), releaseImports();
        Level again;
        again.objects = importGltf(file);
        const auto a = lamps(lit, lit.matrices()), b = lamps(again, again.matrices());
        CHECK(again.objects.size() == 3 && a.size() == 2 && b.size() == 2)
        for (size_t i = 0; i < 2; i++)
            CHECK(a[i].type == b[i].type && length(a[i].position - b[i].position) < 1e-4f && length(a[i].direction - b[i].direction) < 1e-4f && std::abs(a[i].intensity - b[i].intensity) < 1e-3f && std::abs(a[i].outer - b[i].outer) < 1e-4f && std::abs(a[i].inner - b[i].inner) < 1e-3f && a[i].range == b[i].range && std::abs(a[i].color.g - b[i].color.g) < 1e-5f)
        const auto x = lit.matrices()[2], y = again.matrices()[2];
        CHECK(std::abs(again.objects[2].components.at(0).values.at("angle") - 40) < .01f && length(Vec3{x.m[8] - y.m[8], x.m[9] - y.m[9], x.m[10] - y.m[10]}) < 1e-4f)
    }
    releaseImports(), fs::remove(file);
    std::cout << "Sounds, textures and models that are made passed\n";
    return 0;
}
static int paths() {
    // A valley of 10 m between two banks, and a road over it.
    Level l;
    auto ground = thing("Ground", {}, {1, 1, 1}, Body::Fixed);
    ground.model = "@terrain";
    auto field = std::make_shared<Terrain>(64, 128);
    for (int z = 0; z <= 64; z++)
        for (int x = 0; x <= 64; x++)
            field->heights[size_t(z * 65 + x)] = std::abs(x - 32) < 10 ? -10.f : 0.f;
    ground.terrain = field;
    auto road = thing("Road", {}, {1, 1, 1}, Body::Fixed, {Component{"Road", {{"width", 6}, {"bridges", 1}}}});
    road.model = "@box";
    l.objects = {ground, road};
    for (float x : {-50.f, 0.f, 50.f}) {
        auto point = thing("Point", {x, 1, 0}, {1, 1, 1}, Body::None);
        point.model.clear(), point.parent = 1;
        l.objects.push_back(point);
    }
    l.objects.push_back(thing("Box", {0, 3, 0}, {1, 1, 1}, Body::Dynamic)), l.objects.push_back(thing("Beside", {0, 3, 8}, {1, 1, 1}, Body::Dynamic));
    auto settle = [&] {
        Physics sim(l);
        for (int i = 0; i < 300; i++)
            sim.step(1.f / 60);
        return std::pair{sim.position(5).y, sim.position(6).y};
    };
    const auto [on, beside] = settle();
    CHECK(std::abs(on - 1.53f) < .06f && std::abs(beside + 9.5f) < .1f)
    CHECK(levelGround(l, 1) == 1 && field->heights[32 * 65 + 2] == 0) // The first field stays, for undo.
    auto& now = *l.objects[0].terrain;
    CHECK(std::abs(now.height(-40, 0) - 1) < .01f && std::abs(now.height(-40, 3) - 1) < .01f && now.height(-40, 20) == 0 && now.height(0, 0) == -10)
    l.objects[1].components[0].values["bridges"] = 0;
    CHECK(levelGround(l, 1) == 1 && std::abs(l.objects[0].terrain->height(0, 0) - 1) < .01f)
    CHECK(rejects([&] { levelGround(l, 0); }))

    // 10 posts for 9 spaces, all upright on the ground, and panels that meet.
    l.objects.resize(2), l.objects[0].terrain = field;
    l.objects[1].components = {Component{"Row", {{"spacing", 2}}}}, l.objects[1].transform.scale = {.2f, 1.5f, .2f};
    for (float x : {-60.f, -51.f, -42.f}) {
        auto point = thing("Point", {x / .2f, 7, 0}, {1, 1, 1}, Body::None);
        point.model.clear(), point.parent = 1;
        l.objects.push_back(point);
    }
    const auto piece = readModel("@box").size();
    const auto posts = pathMesh(l, l.matrices(), 1);
    auto ends = [](const std::vector<LitVertex>& mesh, auto axis) {
        auto [a, b] = std::ranges::minmax(mesh, {}, [&](auto& v) { return v.pos.*axis; });
        return std::pair{a.pos.*axis, b.pos.*axis};
    };
    CHECK(posts.size() == piece * 10 && std::abs(ends(posts, &Vec3::x).first + 60.1f) < .01f && std::abs(ends(posts, &Vec3::x).second + 41.9f) < .01f)
    CHECK(std::abs(ends(posts, &Vec3::y).first) < .01f && std::abs(ends(posts, &Vec3::y).second - 1.5f) < .01f)
    l.objects[1].components[0].values["pieces"] = 1;
    const auto panels = pathMesh(l, l.matrices(), 1);
    CHECK(panels.size() == piece * 9 && std::abs(ends(panels, &Vec3::x).first + 60) < .02f && std::abs(ends(panels, &Vec3::x).second + 42) < .02f)

    { // A door in a wall, as thick as the wall and down to its foot, and a round window.
        Level w;
        w.objects = {thing("Wall", {0, 1.5f, 0}, {6, 3, .3f}, Body::Fixed, {Component{"Cut"}}), thing("Hole", {0, -.15f, 0}, {1 / 6.f, .7f, 1}, Body::None), thing("Lamp", {.4f, 0, 0}, {.1f, .1f, 2}, Body::None)};
        for (auto& o : w.objects)
            o.model = "@box";
        w.objects[1].parent = w.objects[2].parent = 0;
        auto measure = [&] { // Its surface and what is inside.
            const auto mesh = pathMesh(w, w.matrices(), 0);
            float area = 0, inside = 0;
            for (size_t i = 0; i + 2 < mesh.size(); i += 3) {
                const float a = length(cross(mesh[i + 1].pos - mesh[i].pos, mesh[i + 2].pos - mesh[i].pos)) / 2;
                area += a, inside += a * dot(mesh[i].normal, mesh[i].pos) / 3;
            }
            return std::pair{area, inside};
        };
        const auto [area, inside] = measure();
        std::cout << "Wall with a door: " << area << " m2 around " << inside << " m3\n";
        CHECK(std::abs(area - (2 * (18 - 2.1f) + 1.8f + 1.5f + 1.8f + 2 * 2.1f * .3f + .3f)) < .01f && std::abs(inside - (18 - 2.1f) * .3f) < .005f)
        w.objects[1].model = "@cylinder", w.objects[1].transform = {{.2f, .1f, 0}, {pi / 2, 0, 0}, {1 / 6.f, 2, 1 / 3.f}};
        const auto round = measure();
        CHECK(round.second < 5.4f - .2f && round.second > 5.4f - .3f * pi / 4)
        w.objects[0].body = Body::None, w.objects[0].transform.rotation.y = 1, w.objects[0].model = "@sphere"; // Many triangles.
        const auto dented = measure();
        w.objects[1].visible = false;
        CHECK(dented.second < measure().second - .05f)
        w.objects[0].body = Body::Fixed, w.objects[0].transform.rotation.y = 0, w.objects[0].model = "@box", w.objects[1].visible = true;
        Physics sim(w);
        CHECK(!sim.raycast({1.2f, 1.8f, -3}, {0, 0, 1}, 6) && sim.raycast({-1.2f, 1.8f, -3}, {0, 0, 1}, 6))
    }
    { // A river takes a box along, and it stays at its surface.
        Level w;
        w.objects = {thing("River", {}, {1, 1, 1}, Body::None, {Component{"River", {{"speed", 2}}}})};
        for (Vec3 at : {Vec3{0, 0, 0}, {20, 0, 0}, {40, -1, 5}})
            w.objects.push_back(thing("Point", at, {1, 1, 1}, Body::None)), w.objects.back().parent = 0;
        w.objects.push_back(thing("Box", {2, .2f, 0}, {1, 1, 1}, Body::Dynamic)), w.objects.back().model = "@box";
        Physics sim(w);
        Components parts(sim);
        for (int i = 0; i < 600; i++)
            parts.step(1 / 60.f);
        const auto at = sim.position(4);
        std::cout << "The river took the box to " << at.x << " " << at.y << " " << at.z << "\n";
        CHECK(at.x > 10 && at.x < 38 && std::abs(at.y) < .6f && std::abs(at.z) < 4)
        CHECK(std::abs(parts.water({10, 0, 1}).value_or(9)) < .2f && !parts.water({10, 0, 5}) && !parts.water({10, -3, 0}))
    }

    // Heights from a picture with 16 bits, and rain on a hill.
    const auto file = (fs::temp_directory_path() / "aqua-heights.pgm").string();
    {
        std::ofstream f(file, std::ios::binary);
        f << "P5 3 3 65535\n";
        for (int k = 0; k < 9; k++)
            f.put(char(k == 4 ? 0x80 : 0)), f.put(0);
    }
    Terrain t(64, 128);
    t.fromImage(file, 40);
    fs::remove(file);
    CHECK(std::abs(t.height(0, 0) - 20) < .1f && std::abs(t.height(-32, 0) - 10) < .1f && t.height(-64, -64) == 0)
    CHECK(rejects([&] { t.fromImage("absent.png", 40); }))
    t.hills(3, 20, 60);
    auto rough = t;
    const auto start = std::chrono::steady_clock::now();
    rough.erode(25000, 1);
    rough.validate();
    double before = 0, after = 0;
    float most = 0;
    for (size_t i = 0; i < t.heights.size(); i++)
        before += t.heights[i], after += rough.heights[i], most = std::max(most, std::abs(rough.heights[i] - t.heights[i]));
    std::cout << "Rain moved at most " << most << " m, and took " << (before - after) / before * 100 << " percent, in " << std::chrono::duration<double>(std::chrono::steady_clock::now() - start).count() << " s\n";
    CHECK(most > .5f && most < 20 && std::abs(before - after) < before * .3)
    auto again = t;
    again.erode(25000, 1);
    CHECK(again.heights == rough.heights)
    std::cout << "Paths and heights passed\n";
    return 0;
}
static int brains() {
    // The file: what is written comes back, and wrong ones say why.
    for (auto& ready : Brain::ready()) {
        auto b = Brain::parse(ready.text, ready.name);
        CHECK(b.nodes.size() > 3 && Brain::parse(b.text()).text() == b.text())
    }
    for (const char* wrong : {"states 1\n", "brain 1\n", "brain 1\nfly \"\"\n", "brain 1\nif \"\" what 18\n", "brain 1\nwait \"\"\n  wait \"\"\n", "brain 1\nfirst \"\"\nwait \"\"\n",
                              "brain 1\nif \"\"\n  wait \"\"\n  wait \"\"\n", "brain 1\nfirst \"\"\n    wait \"\"\n", "brain 1\nwait \"\" low nan\n"}) {
        bool threw = false;
        try {
            Brain::parse(wrong);
        } catch (const std::exception&) {
            threw = true;
        }
        CHECK(threw)
    }
    Brain b;
    b.add(0, "first");
    const auto one = b.add(0, "if"), deep = b.add(one, "wait"), two = b.add(0, "wander");
    CHECK(deep == 2 && two == 3 && !b.takes(one) && b.takes(0) && b.parent(deep) == int(one) && b.children(0).size() == 2)
    CHECK(b.shift(one, 1) == 2 && b.nodes[1].kind == "wander" && b.nodes[3].kind == "wait" && b.shift(2, -1) == 1 && b.shift(1, -1) == 1)
    CHECK(b.move(1, 2) == 1 && b.move(1, 3) == 1 && b.move(3, 1) == 3) // Not into itself, not into a task, and an If has one child.
    b.remove(2);
    CHECK(b.move(2, 1) == 2 && b.nodes[2].depth == 2 && b.parent(2) == 1 && Brain::parse(b.text()).nodes.size() == 3)
    b.move(2, 0), b.remove(1);
    CHECK(b.nodes.size() == 2 && b.nodes[1].kind == "wander")

    // A yard of 40 meters with a wall in the middle. Each test puts its own characters in it.
    const auto play = [](std::vector<Object> all, const std::string& tree, float seconds, const std::function<void(Components&, float)>& each, bool walls = true) {
        std::ofstream("feature.brain") << tree;
        Level l;
        l.objects.push_back(thing("Floor", {0, -.5f, 0}, {40, 1, 40}, Body::Fixed));
        l.objects.push_back(thing("Wall", {0, 1.5f, walls ? 0.f : 19.f}, {6, 3, .5f}, Body::Fixed));
        Object area;
        area.name = "Area", area.model = "", area.transform.position = {0, 2, 0};
        area.components = {{"Navigation", {{"width", 42}, {"depth", 42}, {"height", 6}}}};
        l.objects.push_back(area);
        for (auto& o : all)
            l.objects.push_back(o);
        l.validate();
        Physics physics(l);
        Components parts(physics);
        for (int i = 0; i < int(seconds * 60); i++)
            parts.step(1 / 60.f), each(parts, float(i) / 60);
    };
    const auto man = [](const char* name, Vec3 at, int team, std::vector<Component> more = {}) {
        auto o = thing(name, at, {.6f, 1.8f, .6f}, Body::Fixed, {{"Team", {{"team", float(team)}}}}); o.transform.rotation.y = 3.14159f; // To -z.
        for (auto& c : more)
            o.components.push_back(c);
        return o;
    };
    const Component brain{"Brain", {}, "feature.brain"}, senses{"Senses", {}};
    const auto id = [](Components& c, const char* name) { return c.find(name).at(0); };
    const auto apart = [](Components& c, size_t a, size_t c2) { return length(c.position(a) - c.position(c2)); };

    // It sees the foe in front of it, not the one behind it, not a friend, and not one behind the wall.
    bool saw = false, late = true;
    float when = 0;
    play({man("Eye", {0, .9f, -5}, 2, {senses}), man("Front", {0, .9f, -12}, 1), man("Back", {0, .9f, -1.5f}, 1), man("Friend", {1, .9f, -12}, 2), man("Hidden", {0, .9f, 6}, 1)}, "brain 1\nwait \"\"\n", 1.5f, [&](Components& c, float t) {
        auto& m = c.minds()->minds.at(id(c, "Eye"));
        if (m.foe && !std::exchange(saw, true))
            when = t;
        late &= m.known.size() <= 1 && (!m.foe || *m.foe == id(c, "Front"));
    });
    CHECK(saw && late && when > .2f && when < 1)

    // It tells a friend who looks away, but not one far away. A shot from behind also shows who it was.
    bool told = false, far = false, felt = false, heard = false;
    play({man("Eye", {-8, .9f, -5}, 2, {senses}), man("Foe", {-8, .9f, -12}, 1), man("Near", {-8, .9f, 5}, 2, {{"Senses", {{"sees", 3}}}}), man("Far", {15, .9f, 15}, 2, {{"Senses", {{"sees", 3}}}})}, "brain 1\nwait \"\"\n", 3,
         [&](Components& c, float t) {
             auto& all = c.minds()->minds;
             told |= all.at(id(c, "Near")).foe.has_value();
             far |= t < 1.5f && (all.at(id(c, "Far")).foe || all.at(id(c, "Far")).odd);
             if (t > 1.5f && t < 1.518f)
                 c.noise({10, 1, 15}, 8);
             heard |= t > 1.6f && all.at(id(c, "Far")).odd;
             if (t > 2 && t < 2.02f)
                 c.hurt(id(c, "Far"), 1, c.position(id(c, "Foe")));
             felt |= t > 2.1f && all.at(id(c, "Far")).foe == id(c, "Foe");
         });
    CHECK(told && !far && heard && felt)

    // The order of the choices: it goes to the object, and stops for the channel. A note counts the rounds.
    float stopped = 0;
    play({man("Bot", {-10, .9f, -5}, 2, {brain}), man("Goal", {-10, .9f, 10}, 0)}, "brain 1\nfirst \"\"\n  if \"\" what 6 value 3\n    wait \"\"\n  repeat \"\"\n    steps \"\"\n      go \"Goal\" to 3 speed 4\n      note \"rounds\" add 1\n      wait \"\" low 1 high 1\n", 8,
         [&](Components& c, float t) {
             const auto bot = id(c, "Bot");
             if (t > 1 && t < 1.02f)
                 c.send(3, true), stopped = c.position(bot).z;
             if (t > 2 && t < 2.02f)
                 c.send(3, false), stopped = std::abs(c.position(bot).z - stopped);
             auto& m = c.minds()->minds.at(bot);
             if (t > 7.95f)
                 far = apart(c, bot, id(c, "Goal")) < 1.6f && m.notes.at("rounds") >= 2 && m.notes.at("rounds") <= 5;
         });
    CHECK(far && stopped < .2f)

    // The best score: near it hits, far away it waits. Pause keeps the time between.
    int blows = 0;
    play({man("Bot", {0, .9f, -5}, 2, {brain, senses}), man("Foe", {0, .9f, -6.2f}, 1, {{"Spin", {}}})}, "brain 1\nbest \"\"\n  score \"\" by 1 low 10 high 0\n    pause \"\" seconds 1\n      attack \"\" damage 7 times 1\n  score \"\" weight 0.1\n    wait \"\"\n", 5, [&](Components& c, float) {
        auto& at = c.minds()->attackers;
        static double last = 0;
        if (at.contains(id(c, "Foe")) && !at.at(id(c, "Foe")).empty())
            if (const double now = at.at(id(c, "Foe")).begin()->second; now > last + .5)
                last = now, blows++;
    });
    CHECK(blows >= 3 && blows <= 5)

    // Four around one foe: two attack, and the others stand on different sides.
    size_t most = 0;
    float spread = 0;
    std::vector<Object> pack{man("Foe", {0, .9f, -9}, 1)};
    for (int k = 0; k < 4; k++)
        pack.push_back(man(("Wolf " + std::to_string(k)).c_str(), {-3.f + 2 * float(k), .9f, -3}, 2, {{"Senses", {{"angle", 360}}}, brain}));
    play(pack, "brain 1\nfirst \"\"\n  attack \"\" reach 1.6 most 2\n  if \"\" what 12 value 2\n    circle \"\" distance 4 speed 4\n  steps \"\"\n    limit \"\" seconds 3\n      circle \"\" distance 4 speed 4\n    go \"\" speed 4 near 1.4\n", 12, [&](Components& c, float t) {
        if (auto it = c.minds()->attackers.find(id(c, "Foe")); it != c.minds()->attackers.end())
            most = std::max(most, it->second.size());
        if (t > 2.9f && t < 2.95f)
            spread = std::min(apart(c, id(c, "Wolf 0"), id(c, "Wolf 1")), apart(c, id(c, "Wolf 1"), id(c, "Wolf 2")));
    });
    CHECK(most == 2 && spread > 2.5f)

    // Cover: it goes behind the wall, and two take different places. A shot goes through nobody of its team.
    bool hides = false;
    play({man("Foe", {0, .9f, 9}, 1), man("One", {4, .9f, 5}, 2, {{"Senses", {{"angle", 360}}}, brain}), man("Two", {-4, .9f, 5}, 2, {{"Senses", {{"angle", 360}}}, brain})}, "brain 1\nfirst \"\"\n  cover \"\" seconds 60\n  wait \"\"\n", 7, [&](Components& c, float t) {
        if (t < 6.9f)
            return;
        const auto a = c.position(id(c, "One")), b2 = c.position(id(c, "Two"));
        const auto blocked = [&](Vec3 p) { const auto way = c.position(id(c, "Foe")) - p; auto hit = c.physics().raycast(p, way, length(way), 0xffff, id(c, "One")); return hit && c.object(hit->object).name == "Wall"; };
        hides = a.z < 0 && b2.z < 0 && length(a - b2) > .9f && blocked(a);
    });
    CHECK(hides)
    int shots = 0;
    for (const bool friendly : {false, true}) {
        shots = 0;
        std::vector<Object> all{man("Gun", {0, .9f, -4}, 2, {senses, brain}), man("Foe", {0, .9f, -12}, 1)};
        if (friendly)
            all.push_back(man("Friend", {0, .9f, -8}, 2));
        play(all, "brain 1\nfirst \"\"\n  attack \"\" reach 20 shoots 1 noise 5\n  wait \"\"\n", 3, [&](Components& c, float) { shots += !c.particles().empty(); });
        CHECK(friendly ? shots == 0 : shots > 0)
    }

    // It runs away, and it takes the free one of two places.
    float gone = 0;
    play({man("Foe", {8, .9f, -8}, 1), man("Hare", {5, .9f, -5}, 2, {{"Senses", {{"angle", 360}, {"sees", 30}}}, brain})}, "brain 1\nflee \"\" speed 6 distance 14\n", 6, [&](Components& c, float) { gone = std::max(gone, apart(c, id(c, "Foe"), id(c, "Hare"))); });
    CHECK(gone > 13)
    bool used = false, both = false;
    auto bench = thing("Bench", {-8, 0, -8}, {1, 1, 1}, Body::None, {{"Spot", {{"low", 1}, {"high", 1}, {"channel", 7}}}});
    bench.model = "";
    auto bar = bench;
    bar.transform.position = {-8, 0, 8};
    play({bench, bar, man("A", {-6, .9f, -2}, 0, {brain}), man("B", {-6, .9f, 2}, 0, {brain})}, "brain 1\nuse \"Bench\" speed 4\n", 12, [&](Components& c, float) {
        used |= c.on(7);
        both |= apart(c, id(c, "A"), id(c, "B")) < .5f;
    });
    CHECK(used && !both)

    // Mud between here and there: around it when that is shorter, and through it when it costs little.
    for (const float cost : {1.2f, 10.f}) {
        auto mud = thing("Mud", {-10, 0, 0}, {1, 1, 1}, Body::None, {{"Zone", {{"width", 6}, {"depth", 6}, {"cost", cost}}}});
        mud.model = "";
        float inside = 0;
        play({mud, man("Bot", {-10, .9f, -8}, 0, {brain}), man("Goal", {-10, .9f, 8}, 0)}, "brain 1\ngo \"Goal\" to 3 speed 5\n", 6, [&](Components& c, float) {
            const auto p = c.position(id(c, "Bot"));
            inside += std::abs(p.x + 10) < 2.7f && std::abs(p.z) < 2.7f;
            gone = apart(c, id(c, "Bot"), id(c, "Goal"));
        });
        CHECK(gone < 1.2f && (cost > 5 ? inside == 0 : inside > 30))
    }
    // Two soldiers shoot at each other, with cover between them. With the team of the player at 0, nobody goes for it.
    int hits = 0;
    bool calm = true;
    play({man("A", {-6, .9f, -7}, 3, {senses, brain}), man("B", {-6, .9f, -17}, 4, {{"Senses", {{"angle", 360}}}, brain}), man("Peace", {15, .9f, 15}, 0, {{"Team", {{"team", 0}, {"who", 1}}}})}, Brain::ready()[1].text, 15, [&](Components& c, float) {
        for (const char* name : {"A", "B"})
            hits += c.minds()->minds.at(id(c, name)).hurtAgo < .01f;
        calm &= c.minds()->team(player) == 0 && !c.minds()->foes(id(c, "A"), player);
    });
    CHECK(hits > 6 && calm)
    // Every ready brain plays, with a foe and without one.
    for (auto& ready : Brain::ready() | std::views::filter([](auto& r) { return !Brain::parse(r.text).rules(); }))
        for (const int team : {1, 2}) {
            float moved = 0;
            Vec3 last{4, .9f, -3};
            play({man("Bot", last, 2, {senses, brain}), man("Foe", {5, .9f, -10}, team)}, ready.text, 12, [&](Components& c, float) {
                moved += length(c.position(id(c, "Bot")) - std::exchange(last, c.position(id(c, "Bot"))));
            });
            if (std::string(ready.name) != "Companion" || team == 1)
                CHECK(moved > .5f)
        }
    { // From above in 2D, without a map: a guard sees its foe, goes there and hits it. Behind a wall it does not see it.
        std::ofstream("feature.brain") << Brain::ready()[0].text;
        for (const bool wall : {false, true}) {
            Level l;
            l.plane = Plane::Above;
            l.objects = {man("Bot", {0, 0, 0}, 2, {senses, brain}), man("Foe", {6, 0, 0}, 1), thing("Wall", {3, wall ? 0.f : 30.f, 0}, {.5f, 12, 1}, Body::Fixed)};
            for (auto& o : l.objects)
                o.transform.rotation = {};
            l.validate();
            Physics physics(l);
            Components parts(physics);
            bool knew = false, hit = false;
            for (int i = 0; i < 240; i++)
                parts.step(1 / 60.f), knew |= parts.minds()->minds.at(0).foe.has_value(), hit |= parts.minds()->attackers.contains(1) && !parts.minds()->attackers.at(1).empty();
            CHECK(wall ? !knew && !hit : knew && hit && length(parts.position(0) - parts.position(1)) < 2)
        }
    }
    std::vector<Object> crowd;
    for (int k = 0; k < 100; k++)
        crowd.push_back(man(("Man " + std::to_string(k)).c_str(), {-18.f + 4 * float(k % 10), .9f, -18.f + 4 * float(k / 10) + (k >= 50 ? 1 : 0)}, k < 50 ? 3 : 4, {senses, brain}));
    const auto began = std::chrono::steady_clock::now();
    play(crowd, Brain::ready()[1].text, 5, [](Components&, float) {});
    const double each = std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - began).count() / 300;
    std::cout << "100 soldiers in a fight: " << each << " ms a step\n";
    CHECK(each < 15)
    fs::remove("feature.brain");
    std::cout << "Brains passed\n";
    return 0;
}
// Two players at one screen, and the lens of a mirror.
static int together() {
    Level l;
    l.objects = {thing("Floor", {0, -.5f, 0}, {60, 1, 60}, Body::Fixed), thing("Friend", {5, 0, 0}, {1, 1, 1}, Body::None, {{.type = "SecondPlayer"}}),
                 thing("Plate", {5, .5f, 6}, {2, 1, 2}, Body::Fixed, {{.type = "Switch", .values = {{"channel", 3}}}}), thing("Door", {0, 1, 2}, {1, 1, 1}, Body::None, {{.type = "Press", .values = {{"channel", 4}}, .text = "Open"}}),
                 thing("Pad", {5, .5f, -8}, {2, 1, 2}, Body::Fixed, {{.type = "Hurt"}}), thing("Enemy", {5, .9f, 8.5f}, {1, 1.8f, 1}, Body::Fixed, {{.type = "Team", .values = {{"team", 2}}}})};
    l.objects[2].trigger = l.objects[4].trigger = true;
    l.validate();
    Physics physics(l);
    Components parts(physics);
    Character first(physics, {0, .1f, 0});
    Partner in;
    auto go = [&](int steps) {
        for (int i = 0; i < steps; i++)
            parts.partners({in}), parts.step(1 / 60.f, &first);
    };
    go(10);
    CHECK(parts.others().size() == 1 && parts.others()[0].object == 1 && parts.splits() && parts.position(1).y < .1f && !parts.on(3))
    in.ahead = 1, go(110); // To the plate, and past the middle of it.
    CHECK(parts.on(3) && parts.position(1).z > 4 && length(first.feet() - Vec3{0, .1f, 0}) < .2f)
    in.ahead = 0, in.acts[size_t(Act::Use)] = true, go(3); // Too far from the door for both keys.
    CHECK(!parts.on(4))
    in.acts = {}, go(1);
    CHECK(parts.nearest(parts.position(2)) < 2)
    in.ahead = -1, go(300); // Back into what hurts: only this one goes to its start.
    CHECK(length(first.feet() - Vec3{0, .1f, 0}) < .2f && parts.position(1).z > -8 && !parts.sentBack())
    in.ahead = 0, in.acts[size_t(Act::Jump)] = true, go(12);
    CHECK(parts.position(1).y > .3f)
    { // A shape with its middle at its place stands on the floor, not in it.
        l.objects[1].transform.position = {0, .9f, -3};
        Physics other(l);
        Components stands(other);
        for (int i = 0; i < 30; i++)
            stands.step(1 / 60.f, &first);
        CHECK(std::abs(stands.position(1).y - .9f) < .05f && std::abs(stands.others()[0].middle.y - .9f) < .05f)
    }
    { // Next to the door, the second player opens it alone.
        l.objects[1].transform.position = {0, 0, 3.2f};
        Physics other(l);
        Components near_(other);
        Character away_(other, {20, .1f, 20});
        Partner keys;
        near_.partners({keys}), near_.step(1 / 60.f, &away_), near_.step(1 / 60.f, &away_), near_.step(1 / 60.f, &away_);
        keys.acts[size_t(Act::Use)] = true, near_.partners({keys}), near_.step(1 / 60.f, &away_);
        CHECK(near_.on(4))
    }
    { // Four players: each moves alone, the nearest one opens the door, and what hurts sends back only who touched it.
        Level f = l;
        f.objects[1].transform.position = {-5, 0, 0};
        f.objects.push_back(thing("Third", {0, 0, 3.2f}, {1, 1, 1}, Body::None, {{.type = "SecondPlayer"}}));
        f.objects.push_back(thing("Fourth", {5, 0, -5}, {1, 1, 1}, Body::None, {{.type = "SecondPlayer"}}));
        Physics other(f);
        Components four(other);
        Character away(other, {20, .1f, 20});
        Partners all;
        auto play = [&](int steps) {
            for (int i = 0; i < steps; i++)
                four.partners(all), four.step(1 / 60.f, &away);
        };
        play(5);
        CHECK(four.others().size() == 3 && four.others()[1].object == 6 && four.others()[2].number == 2 && four.players().size() == 4)
        all[0].acts[size_t(Act::Use)] = true, play(2);
        CHECK(!four.on(4)) // The second player is not the nearest one.
        all[0] = {}, all[1].acts[size_t(Act::Use)] = true, play(2);
        CHECK(four.on(4))
        all = {}, all[0].side = 1, play(20);
        CHECK(four.position(1).x < -5.5f || four.position(1).x > -4.5f)
        CHECK(std::abs(four.position(6).x) < .1f && std::abs(four.position(7).x - 5) < .1f)
        const auto before = four.position(1);
        all = {}, all[2].ahead = -1;
        float least = 0;
        for (int i = 0; i < 120; i++)
            play(1), least = std::min(least, four.position(7).z);
        CHECK(least < -5.5f && least > -8 && !four.sentBack() && length(four.position(1) - before) < .3f)
        for (size_t n : {2, 3, 4}) // The parts do not cover each other, and fill the picture up to a line between them.
            for (bool down : {false, true}) {
                int area = 0;
                for (auto& a : divide(n, down, 1281, 721)) {
                    area += a.w * a.h;
                    CHECK(a.x + a.w <= 1281 && a.y + a.h <= 721)
                }
                CHECK(area <= 1281 * 721 && area >= 1280 * 720)
            }
    }
    { // From the side, one picture shows everyone.
        Level f;
        f.plane = Plane::Side;
        f.objects = {thing("Floor", {0, -.5f, 0}, {90, 1, 1}, Body::Fixed), thing("Friend", {30, 0, 0}, {1, 1, 1}, Body::None, {{.type = "SecondPlayer"}}), thing("Eye", {0, 0, 0}, {1, 1, 1}, Body::None, {{.type = "Camera2D", .values = {{"everyone", 1}, {"smooth", 0}, {"offset_y", 0}}}})};
        f.validate();
        Physics other(f);
        Components flat(other);
        std::optional<Character> one;
        FlatPlayer(f).enter(one, other, {0, .1f, 0});
        for (int i = 0; i < 5; i++)
            flat.step(1 / 60.f, &*one);
        CHECK(std::abs(flat.look().at.x - 15) < .1f && flat.look().size * 16 / 9 > 32 && flat.look().size < 30 && !flat.splits())
    }
    // A mirror: its corners are the corners of its picture, from anywhere.
    Level m;
    m.objects = {thing("Mirror", {0, 1, 5}, {2, 1, .2f}, Body::None, {{.type = "Monitor", .values = {{"kind", 1}}}}), thing("Screen", {0, 1, 5}, {2, 1, .2f}, Body::None, {{.type = "Monitor", .text = "Eye"}}),
                 thing("Eye", {9, 9, 9}, {1, 1, 1}, Body::None, {{.type = "Camera", .values = {{"angle", 40}, {"on", 0}}}})};
    for (int i : {0, 1})
        m.objects[size_t(i)].transform.rotation.y = pi; // It looks at the camera.
    m.validate();
    Physics still(m);
    Components shows(still);
    Camera from;
    from.eye = {1.5f, 2, 0}, from.target = {0, 1, 5};
    const auto seen = shows.screens(from, 1.6f);
    CHECK(seen.size() == 2 && !shows.eye())
    for (auto& s : seen) {
        CHECK(s.image.starts_with(Lighting::monitorImage) && s.width == 512 && s.height == 256)
        if (s.camera.eye.x > 5) {
            CHECK(s.camera.fov == 40 && std::abs(s.camera.eye.y - 9) < .01f)
            continue;
        }
        CHECK(std::abs(s.camera.eye.x - 1.5f) < .01f && std::abs(s.camera.eye.z - 9.794f) < .02f)
        const float high = std::tan(s.camera.fov * pi / 360), deep = s.camera.eye.z - 4.897f;
        for (float x : {-1.f, 1.f}) { // A corner of the mirror goes to a corner of the picture.
            const float side = (s.camera.eye.x - x) / (deep * high * 2) + s.camera.shift[0]; // One who looks along -z has -x on the right.
            CHECK(std::abs(std::abs(side) - 1) < .02f)
        }
    }
    from.eye.z = 9; // From behind.
    CHECK(shows.screens(from, 1.6f).empty())
    std::cout << "Two players and mirrors passed\n";
    return 0;
}
int main(int argc, char** argv) { // The assets, then the names of the tests to run. None: all of them.
    const std::string assets = argc > 1 ? argv[1] : "Runtime/assets";
    const std::pair<const char*, std::function<int()>> tests[]{
        {"voices", [&] { return voices(assets); }},
        {"rooms", [&] { return rooms(); }},
        {"paths", [&] { return paths(); }},
        {"shapes", [&] { return shapes(); }},
        {"elements", [&] { return elements(); }},
        {"makers", [&] { return makers(assets); }},
        {"limbs", [&] { return limbs(assets); }},
        {"waterClothAndWheels", [&] { return waterClothAndWheels(); }},
        {"viewsAndLooks", [&] { return viewsAndLooks(); }},
        {"physicsMaterials", [&] { return physicsMaterials(); }},
        {"detailGroups", [&] { return detailGroups(); }},
        {"particles", [&] { return particles(); }},
        {"configurableJoints", [&] { return configurableJoints(); }},
        {"ragdoll", [&] { return ragdoll(assets); }},
        {"screens", [&] { return screens(); }},
        {"navigation", [&] { return navigation(); }},
        {"brains", [&] { return brains(); }},
        {"together", [&] { return together(); }},
        {"stories", [&] { return stories(); }},
        {"words", [&] { return words(); }},
        {"growth", [&] { return growth(); }},
        {"bones", [&] { return bones(); }},
        {"movingParts", [&] { return movingParts(); }},
        {"flatLevels", [&] { return flatLevels(); }},
        {"flatGames", [&] { return flatGames(assets); }},
        {"followers", [&] { return followers(assets); }}};
    try {
        for (auto& [name, run] : tests)
            if (argc < 3 || std::any_of(argv + 2, argv + argc, [&](const char* a) { return a == std::string_view(name); }))
                if (run())
                    return 1;
        return 0;
    } catch (const std::exception& e) {
        std::cerr << "Unexpected exception: " << e.what() << "\n";
        return 1;
    }
}
