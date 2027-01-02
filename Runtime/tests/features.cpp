// Tests of physics materials and the systems that came after them. Core tests are in core.cpp.
#include "check.hpp"
#include <chrono>
#include <engine/animation.hpp>
#include <engine/bounce.hpp>
#include <engine/brain.hpp>
#include <engine/climate.hpp>
#include <engine/course.hpp>
#include <engine/cover.hpp>
#include <engine/flat.hpp>
#include <engine/interface.hpp>
#include <engine/keyframes.hpp>
#include <engine/log.hpp>
#include <engine/make.hpp>
#include <engine/match.hpp>
#include <engine/movie.hpp>
#include <engine/navigation.hpp>
#include <engine/picturefont.hpp>
#include <engine/playtest.hpp>
#include <engine/recorder.hpp>
#include <engine/sound.hpp>
#include <engine/story.hpp>
#include <engine/surface.hpp>
#include <engine/terrain.hpp>
#include <engine/typed.hpp>
#include <engine/handshape.hpp>
#include <engine/voxels.hpp>
#include <engine/words.hpp>
#include <engine/world.hpp>
#include "../src/bend.hpp"
#include "../src/pictures.hpp"
#include <numeric>
#include <thread>
#include <ranges>
static Object holder(const std::string& name, std::vector<Component> parts, Vec3 at = {}) { return thing(name, at, {1, 1, 1}, Body::None, std::move(parts)); }
static Object flatFloor(float wide) { return thing("Floor", {0, -.5f, 0}, {wide, 1, wide}, Body::Fixed); } // Its top is at 0.
static Object ballOf(Vec3 at, float wide = 1) {
    auto ball = thing("Ball", at, {wide, wide, wide}, Body::Dynamic);
    ball.model = "@sphere";
    return ball;
}
constexpr size_t noParent = size_t(-1);
static size_t add(Level& l, Object o, size_t parent = noParent) { // Returns its number.
    o.parent = int(parent);
    l.objects.push_back(std::move(o));
    return l.objects.size() - 1;
}
static size_t control(Level& l, size_t parent, Component c) { // A part of a screen.
    auto o = holder(c.type, {c});
    o.model.clear();
    return add(l, o, parent);
}
static std::vector<size_t> everyObject(const Level& l) {
    std::vector<size_t> all(l.objects.size());
    std::iota(all.begin(), all.end(), size_t(0));
    return all;
}
struct Playing { // A level that plays.
    Physics sim;
    Components parts;
    explicit Playing(const Level& l, std::map<std::string, float> kept = {}, const Components::Memory* memory = nullptr) : sim(l), parts(sim, std::move(kept), memory) {}
};
struct Page : Playing { // The same with its screens.
    Interface view;
    std::vector<ScreenShape> shapes;
    float width = 1280, height = 720;
    const Character* who = nullptr;
    using Playing::Playing;
    void look(ScreenInput in = {}) {
        shapes = view.frame(parts.controls(), [&](size_t i) { return parts.object(i).parent; }, parts.kept(), in, width, height);
    }
    void turn(ScreenInput in = {}) { look(in), parts.step(1 / 60.f, who); }
    void play(int turns, ScreenInput in = {}) { // in: only of the first one.
        for (int i = 0; i < turns; i++)
            turn(i ? ScreenInput{} : in);
    }
    auto count(const std::string& words) const { return std::ranges::count(shapes, words, &ScreenShape::text); }
    Interface::Place place(size_t object) const {
        const auto all = view.places();
        const auto it = std::ranges::find(all, object, &Interface::Place::object);
        return it == all.end() ? Interface::Place{} : *it;
    }
};
// Steps of 1/60 s. steps() takes those of 1/120 s.
static void frames(auto& world, int count, auto*... who) {
    for (int i = 0; i < count; i++)
        world.step(1 / 60.f, who...);
}
static void frames(Components& parts, int count, std::invocable auto before) { // before: ahead of each step.
    for (int i = 0; i < count; i++)
        before(), parts.step(1 / 60.f);
}
static double milliseconds(auto action) {
    const auto start = std::chrono::steady_clock::now();
    action();
    return std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - start).count();
}
struct FlatGame : Playing { // A 2D level with its player.
    FlatPlayer player;
    std::optional<Character> body;
    Vec3 velocity{};
    float highest = 0; // Of the last go().
    int flying = 0;    // Its steps without ground below.
    FlatGame(const Level& l, Vec3 feet) : Playing(l), player(l) { player.enter(body, sim, feet); }
    void go(int steps, float side, float ahead = 0, bool jump = false, bool held = false) {
        highest = -100, flying = 0;
        for (int i = 0; i < steps; i++) {
            velocity = player.walk(*body, velocity, side, ahead, false, jump && !i, held, 1 / 120.f);
            parts.step(1 / 120.f, &*body);
            highest = std::max(highest, body->feet().y), flying += !body->grounded();
        }
    }
    void place(Vec3 feet) { body->place(feet), velocity = {}, go(30, 0); }
};
static Vec3 through(const Matrix& m, Vec3 p) { return {p.x * m.m[0] + p.y * m.m[4] + p.z * m.m[8] + m.m[12], p.x * m.m[1] + p.y * m.m[5] + p.z * m.m[9] + m.m[13], p.x * m.m[2] + p.y * m.m[6] + p.z * m.m[10] + m.m[14]}; }
static Vec3 row(const Matrix& m, int k) { return {m.m[k * 4], m.m[k * 4 + 1], m.m[k * 4 + 2]}; } // 0 to 2: where its axes go. 3: its place.
static float volume(const std::vector<LitVertex>& mesh) { // Below zero when the sides are inside out.
    float out = 0;
    for (size_t i = 0; i + 2 < mesh.size(); i += 3)
        out += dot(mesh[i].pos, cross(mesh[i + 1].pos, mesh[i + 2].pos)) / 6;
    return out;
}
static std::pair<Vec3, Vec3> around(const std::vector<Vec3>& points) { // Their lowest and highest corner.
    Vec3 low{1e9f, 1e9f, 1e9f}, high = low * -1;
    for (auto& p : points)
        low = {std::min(low.x, p.x), std::min(low.y, p.y), std::min(low.z, p.z)}, high = {std::max(high.x, p.x), std::max(high.y, p.y), std::max(high.z, p.z)};
    return {low, high};
}
template <class T> static std::string bytesOf(const std::vector<T>& all) { return {reinterpret_cast<const char*>(all.data()), all.size() * sizeof(T)}; }
static void physicsMaterials() {
    const auto root = freshFolder("feature-test");
    fs::create_directories(root / "from");
    const auto ice = (root / "from/ice.physics").string(), rubber = (root / "from/rubber.physics").string();
    savePhysicsMaterial({0, 0}, ice), savePhysicsMaterial({1.2f, .9f}, rubber);
    CHECK((loadPhysicsMaterial(rubber) == PhysicsMaterial{1.2f, .9f}))
    for (auto text : {"PHYSICS1 3 0", "PHYSICS1 1 -1", "PHYSICS1 nan 0", "PHYSICS1 1", "PHYSICS1 1 0 0", "PHYSICS2 1 0", ""}) {
        write(root / "bad.physics", text);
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
    const std::pair<float, std::string> kinds[]{{-3.f, ice}, {3.f, rubber}};
    for (auto& [z, file] : kinds) {
        auto box = thing("Box", up * 1.01f + Vec3{0, 0, z}, {1, 1, 1}, Body::Dynamic);
        box.transform.rotation = ramp.transform.rotation;
        put(box, file);
    }
    add(l, thing("Floor", {60, -.5f, 0}, {20, 1, 20}, Body::Fixed));
    l.objects[3].bounce = 0;
    for (auto& [z, file] : kinds)
        put(ballOf({60, 3, z}), file);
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
    CHECK(std::ranges::count(assetDependencies(root / "from/slope.level"), fs::path(ice)) > 0)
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
}
static void detailGroups() {
    const auto root = freshFolder("feature-test");
    write(root / "near.obj", "v 0 0 0\nv 1 0 0\nv 0 1 0\nf 1 2 3\n");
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
    auto o = thing("Statue");
    o.model = (root / "near.obj").string(), o.details = steps, o.detailBand = .2f, o.impostor = true;
    Level l{.objects = {thing("Before"), o}};
    l.save(root / "a.level");
    auto back = Level::load(root / "a.level");
    CHECK(back.objects[0].details.empty() && back.objects[1].details == steps && back.objects[1].detailBand == .2f && back.objects[1].impostor)
    savePrefab(l, 1, root / "statue.prefab");
    CHECK(loadPrefab(root / "statue.prefab")[0].details == steps)
    CHECK(std::ranges::count(assetDependencies(root / "a.level"), root / "far.obj") > 0)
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
}
static void particles() {
    Level l{.objects = {holder("Smoke", {{"Particles", {{"rate", 100}, {"life", 1}, {"vary", 0}, {"speed", 2}, {"cone", 0}, {"most", 60}, {"size", 1}, {"grow", 3}, {"red", 0}, {"opacity", 1}}}}, {1, 2, 3}),
                        holder("Sparks", {{"Particles", {{"rate", 0}, {"burst", 40}, {"loop", 0}, {"life", 1}, {"vary", 0}, {"speed", 5}, {"cone", 180}, {"gravity", 10}, {"glow", 5}}}}),
                        holder("Later", {{"Particles", {{"rate", 100}, {"channel", 3}}}})}};
    l.objects[0].transform.rotation = {0, 0, pi / 2}; // Its up lies along x now.
    l.validate();
    auto [physics, parts] = Playing(l);
    auto run = [&](Components& c, float seconds) { steps(c, int(seconds * 120 + .5f)); return c.particles(); };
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
    auto [again, copy] = Playing(l);
    auto same = run(copy, .25f);
    CHECK(same[1].all[7].position.x == early[1].all[7].position.x)
    auto memory = parts.memory({0, 1, 2});
    auto [third, back] = Playing(l, {}, &memory);
    for (auto& e : run(back, .1f))
        CHECK(e.glow == 0)
    { // A trail: it stays where the particle was, as long as it says, without gaps, and it fades to nothing.
        auto [still, parts] = Playing({.objects = {holder("Rocket", {{"Particles", {{"rate", 0}, {"burst", 1}, {"loop", 0}, {"seconds", 1}, {"life", 2}, {"vary", 0}, {"speed", 10}, {"cone", 0}, {"gravity", 10}, {"trail", .4f}, {"opacity", 1}, {"end_opacity", 1}}}})}});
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
    { // Whirls carry them to all sides, by about the speed that is asked, and the cloud does not bunch up. Without curl they go straight.
        for (float curl : {0.f, 2.f}) {
            auto [still, parts] = Playing({.objects = {holder("Mist", {{"Particles", {{"rate", 0}, {"burst", 400}, {"loop", 0}, {"life", 9}, {"vary", 0}, {"speed", 0}, {"radius", 5}, {"most", 500}, {"curl", curl}, {"curl_size", 2}}}})}});
            const auto before = run(parts, .1f), after = run(parts, 1);
            Vec3 middle;
            float moved = 0, high = 0;
            for (size_t k = 0; k < 400; k++) {
                const Vec3 way = after[0].all[k].position - before[0].all[k].position;
                middle = middle + way * (1 / 400.f), moved += length(way) / 400, high = std::max(high, std::abs(way.y));
            }
            std::cout << "curl " << curl << ": moved " << moved << " m, together " << length(middle) << ", up to " << high << " up or down\n";
            CHECK(curl > 0 ? moved > .5f && moved < 3 && high > .5f && length(middle) < moved / 2 : moved == 0)
        }
    }
    { // A pull takes those in its reach to the middle, or away from it. The same with fade is weaker. Those outside stay.
        auto far = [&](float pull, float reach, float fade) {
            auto [still, parts] = Playing({.objects = {holder("Hole", {{"Particles", {{"rate", 0}, {"burst", 200}, {"loop", 0}, {"life", 9}, {"vary", 0}, {"speed", 0}, {"radius", 4}, {"gravity", 0}, {"pull", pull}, {"pull_reach", reach}, {"pull_fade", fade}}}})}});
            const auto before = run(parts, .05f), after = run(parts, .5f);
            float inside = 0, outside = 0;
            for (size_t k = 0; k < 200; k++) {
                const float was = length(before[0].all[k].position);
                (was < reach ? inside : outside) += length(after[0].all[k].position) - was;
            }
            return std::pair{inside, outside};
        };
        const auto none = far(0, 9, 0), all = far(4, 9, 0), faded = far(4, 9, 1), away = far(-4, 9, 0), some = far(4, 2, 0);
        std::cout << "pull none " << none.first << ", all " << all.first << ", fading " << faded.first << ", away " << away.first << ", up to 2 m " << some.first << " and past it " << some.second << "\n";
        CHECK(none.first == 0 && all.first < -50 && faded.first < 0 && faded.first > all.first * .9f && away.first > 50 && some.first < 0 && some.second == 0)
    }
    // On a floor with an edge: they bounce and lie there, and those next to it fall on.
    Level tray{.objects = {thing("Tap", {0, 3, 0}), thing("Tray", {1, -.5f, 0}, {2, 1, 6}, Body::Fixed)}};
    for (bool solid : {false, true}) {
        tray.objects[0].components = {{"Particles", {{"rate", 0}, {"burst", 200}, {"loop", 0}, {"life", 9}, {"vary", 0}, {"speed", 1}, {"cone", 180}, {"gravity", 9.81f}, {"solid", float(solid)}, {"bounce", .5f}}}};
        auto [still, wet] = Playing(tray);
        float up = 0;
        run(wet, .85f); // The first hit comes after .7 s.
        const auto soon = run(wet, .05f);
        for (auto& p : soon[0].all)
            up = std::max(up, p.velocity.y);
        const auto end = run(wet, 2);
        const auto lies = std::ranges::count_if(end[0].all, [](auto& p) { return p.position.y > -.02f && p.position.y < .05f && p.position.x > 0; });
        const auto fell = std::ranges::count_if(end[0].all, [](auto& p) { return p.position.y < -5; });
        CHECK(solid ? up > .3f && lies > 60 && fell > 60 && lies + fell >= 195 : up == 0 && fell == 200)
    }
    { // A cord: from the thing to where its rope hangs. When the thing is nearer, the cord hangs down, as long as the rope.
        Level hung{.objects = {thing("Bucket", {0, 3, 0}, {1, 1, 1}, Body::Dynamic, {{"Cord", {{"width", .1f}}}})}};
        hung.objects[0].joints = {{.type = BodyJoint::Type::Rope, .rope = {3, 0, 0}}};
        auto [ropes, parts] = Playing(hung);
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
    // Many of them, as a budget for one step: plain, with trails, and on a floor.
    l.objects[0].components = {{"Particles", {{"rate", 2000}, {"life", 10}, {"most", 5000}, {"vary", 0}}}};
    auto many = [&](const char* what, auto after) {
        auto [sim, parts] = Playing(l);
        run(parts, 3);
        std::vector<Particles> now;
        const double spent = milliseconds([&] { now = run(parts, 1); });
        std::cout << "5,000 " << what << " take " << spent / 120 << " ms a step\n";
        after(parts, now[0]);
    };
    many("particles", [](Components&, const Particles& now) { CHECK(now.all.size() == 5000) });
    auto& values = l.objects[0].components[0].values;
    values["trail"] = .5f;
    many("trails", [](Components& parts, const Particles& now) {
        CHECK(now.trails.size() > 40000)
        const double pictures = milliseconds([&] {
            for (int i = 0; i < 20; i++)
                CHECK(parts.particles()[0].trails.size() > 40000)
        });
        std::cout << "and " << pictures / 20 << " ms a picture\n";
    });
    values["trail"] = 0, values["solid"] = 1, values["gravity"] = 5;
    add(l, flatFloor(90));
    many("solid particles", [](Components&, const Particles&) {});
}
static void configurableJoints() {
    using Mode = JointAxis::Mode;
    using Drive = JointAxis::Drive;
    Level l;
    auto joined = [&](const char* name, float x, size_t axis, JointAxis how) {
        auto o = thing(name, {x, 5, 0}, {1, 1, 1}, Body::Dynamic);
        o.joints = {{.type = BodyJoint::Type::Configurable}};
        o.joints[0].axes[axis] = how;
        return add(l, o);
    };
    const auto lift = joined("Lift", 0, 1, {Mode::Limited, -1, 2});
    const auto pulled = joined("Pulled", 10, 1, {Mode::Limited, -1, 2, Drive::Position, 1.5f, 1e5f, 3, 1});
    const auto wheel = joined("Wheel", 20, 4, {Mode::Free, 0, 0, Drive::Speed, 2, 1e4f});
    const auto weak = joined("Weak", 30, 1, {Mode::Free, 0, 0, Drive::Speed, 1, 5});
    const auto arm = joined("Arm", 40, 5, {Mode::Limited, -.5f, .2f});
    l.objects[arm].joints[0].anchor = {-1.5f, 0, 0}; // Hangs out to the side and swings down.
    { // Drives that a channel or a script changes.
        auto moving = l;
        moving.objects[lift].components = {{"JointDrive", {{"axis", 1}, {"target", 1.5f}, {"other", -.5f}, {"force", 1e5f}, {"channel", 3}}}};
        moving.objects[wheel].components = {{"JointDrive", {{"axis", 4}, {"how", 1}, {"target", 90}, {"force", 1e4f}}}};
        moving.objects[weak].components = {{"JointDrive", {{"axis", 0}}}}; // Locked.
        auto [world, parts] = Playing(moving);
        CHECK(parts.running() == 2)
        steps(parts, 240);
        CHECK(std::abs(world.position(lift).y - 4.438f) < .02f && // The spring of the drive, two bounces a second, gives way 6 cm.
              std::abs(std::abs(world.pose(wheel).spin.y) - pi / 2) < .05f)
        parts.send(3, true), steps(parts, 240);
        CHECK(std::abs(world.position(lift).y - 6.438f) < .02f)
        CHECK(world.jointDrive(lift, 1, Drive::None, 0, 0) && !world.jointDrive(lift, 0, Drive::Speed, 1, 1) && rejects([&] { world.jointDrive(lift, 6, Drive::Speed, 1, 1); }))
        steps(parts, 240);
        CHECK(std::abs(world.position(lift).y - 4) < .06f) // It falls to its lower limit.
    }
    Physics physics(l);
    physics.impulse(lift, {5, 0, 5});
    steps(physics, 360);
    CHECK(near(physics.position(lift), {0, 4, 0}, .03f)) // On its lower limit, and nowhere else.
    CHECK(near(physics.position(pulled), {10, 6.5f, 0}, .06f))
    CHECK(std::abs(std::abs(physics.pose(wheel).spin.y) - 2) < .05f && near(physics.position(wheel), {20, 5, 0}, .02f))
    CHECK(physics.position(weak).y < 0) // Five newton do not hold a kilogram.
    auto end = physics.position(arm);
    const float down = std::atan2(end.y - 5, end.x - 38.5f);
    CHECK(std::abs(std::abs(down) - (down < 0 ? .5f : .2f)) < .03f || std::abs(std::abs(down) - .2f) < .03f)
    physics.impulse(pulled, {0, .01f, 0}), steps(physics, 12); // It slept.
    CHECK(physics.strain(pulled) > 5 && physics.strain(pulled) < 20)
    const auto back = saved(l);
    for (size_t i = 0; i < l.objects.size(); i++)
        CHECK(back.objects[i].joints == l.objects[i].joints)
    savePrefab(l, int(pulled), "feature-joint.prefab");
    CHECK(loadPrefab("feature-joint.prefab")[0].joints == l.objects[pulled].joints)
    fs::remove("feature-joint.prefab");
    for (JointAxis bad : {JointAxis{Mode::Limited, 0, 0}, JointAxis{Mode::Limited, 1, 2}, JointAxis{Mode::Free, 0, 0, Drive::Speed, NAN}, JointAxis{Mode::Free, 0, 0, Drive::Position, 0, -1}}) {
        l.objects[lift].joints[0].axes[1] = bad;
        CHECK(rejects([&] { l.validate(); }))
    }
}
static void ragdoll(const fs::path& assets) {
    Level l{.objects = {flatFloor(40), thing("Walker", {2, 1, 3}, {.5f, 1, .5f}, Body::Fixed, {{"Animate", {{"clip", 1}}}, {"Ragdoll", {{"channel", 3}}}})}};
    l.objects[1].transform.rotation = {0, 1, 0};
    for (auto o : importGltf((assets / "walker.glb").string())) {
        if (o.parent < 0)
            o.transform.position = {0, -.5f, 0}, o.transform.scale = {2, 1, 2}; // Undo the box.
        add(l, o, size_t(o.parent < 0 ? 1 : o.parent + 2));
    }
    l.validate();
    auto [physics, parts] = Playing(l);
    auto run = [&](float seconds) { steps(parts, int(seconds * 120)); };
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
            float y = through(parts.pose(mesh), row(n, 3)).y;
            if (!std::isfinite(y))
                y = 1e9f;
            out = {std::min(out.first, y), std::max(out.second, y)};
        }
        return out;
    };
    const auto standing = high(rig->solve(motion));
    { // A saved game goes on in the middle of the clip.
        const auto memory = parts.memory(everyObject(l));
        const float time = motion.layers.back().time;
        CHECK(memory.clips.contains(2) && time > .9f)
        auto [other, later] = Playing(l, {}, &memory);
        steps(later, 12);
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
            auto [world, fallen] = Playing(other);
            steps(fallen, 240);
            const auto rest = rig->solve(), now = fallen.motions().at(2).nodes;
            const size_t node = size_t(std::ranges::find(rig->names, bone) - rig->names.begin()), above = size_t(rig->parents[node]);
            float same = 0;
            for (int k = 0; k < 3; k++)
                for (int c = 0; c < 3; c++) // Its directions seen from the bone above.
                    same += dot(unit(row(rest[node], k)), unit(row(rest[above], c))) * dot(unit(row(now[node], k)), unit(row(now[above], c)));
            return std::acos(std::clamp((same - 1) / 2, -1.f, 1.f)) * 180 / pi;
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
    auto walker = everyObject(l);
    walker.erase(walker.begin());
    parts.remove(walker); // A region that goes away takes its limbs along.
    run(.1f);
    CHECK(parts.motions().empty())
}
static void screens() {
    Level l{.objects = {thing("Floor", {}, {1, 1, 1}, Body::Fixed)}};
    const auto canvas = control(l, noParent, {"Canvas", {{"key", 1}, {"menu", 1}}});
    const auto panel = control(l, canvas, {"Image", {{"width", 400}, {"height", 400}}});
    const auto wide = control(l, canvas, {"Image", {{"fill_x", 1}, {"width", 10}, {"height", 20}, {"anchor_y", 1}}});
    const auto slider = control(l, panel, {"Slider", {{"anchor_y", 0}, {"y", 40}, {"width", 200}, {"high", 2}, {"value", 1}}, "", "speed"});
    const auto toggle = control(l, panel, {"Toggle", {{"channel", 4}}, "", "Lamp"});
    const auto button = control(l, panel, {"Button", {{"anchor_y", 1}, {"channel", 5}, {"closes", 1}}, "", "Say \"go\"\nnow"});
    control(l, panel, {"Text", {}, "", "{speed} {speed%} {none} {"});
    const auto lost = control(l, noParent, {"Text", {}, "", "No canvas"});
    const auto score = control(l, control(l, noParent, {"Canvas", {}}), {"Text", {{"anchor_x", 1}, {"anchor_y", 0}, {"x", -10}, {"width", 100}}, "", "1"});
    l.validate();
    const auto back = saved(l);
    for (size_t i = 0; i < l.objects.size(); i++)
        CHECK(back.objects[i].components == l.objects[i].components)
    savePrefab(l, int(canvas), "feature-screen.prefab");
    auto prefab = loadPrefab("feature-screen.prefab");
    CHECK(prefab.size() == 7 && prefab[button - canvas].components == l.objects[button].components)
    fs::remove("feature-screen.prefab");

    Page page(l);
    auto& parts = page.parts;
    auto& screen = page.view;
    auto frame = [&](ScreenInput in = {}) { page.turn(in); };
    auto at = [&](size_t object) { return page.place(object); };
    auto same = [](float a, float b) { return std::abs(a - b) < .01f; };
    frame();
    CHECK(!at(panel).control && at(score).control && !at(lost).control && !screen.menu())
    CHECK(same(at(score).x, 1170) && same(at(score).y, 0))
    frame({.screen = true});
    CHECK(screen.menu() && screen.closes() && screen.focused() == slider)
    CHECK(same(at(panel).x, 440) && same(at(panel).y, 160) && same(at(slider).x, 540) && same(at(slider).y, 200))
    CHECK(same(at(wide).x, 10) && same(at(wide).w, 1260) && same(at(wide).y, 700))
    CHECK(page.count("1 100% 0 {"))
    for (auto [w, h] : {std::pair{2560.f, 1440.f}, {1920.f, 800.f}, {600.f, 900.f}}) { // Inside the window and in the middle, at any size.
        page.width = w, page.height = h;
        frame();
        auto p = at(panel);
        const float scale = std::min(w / 1280, h / 720);
        CHECK(same(p.w, 400 * scale) && same(p.x * 2 + p.w, w) && same(p.y * 2 + p.h, h) && same(at(score).x + at(score).w, w - 10 * scale))
    }
    page.width = 1280, page.height = 720;
    {
        Level hud;
        control(hud,noParent,{"Canvas"});
        control(hud,0,{"ProgressBar",{{"width",200},{"height",12},{"segments",4},{"gap",4},{"full",100}}, "", "", {{"filled_by","health"}}});
        control(hud,0,{"Crosshair",{{"outline",0},{"dot",0}}});
        hud=saved(hud);
        Page display(hud);
        display.parts.keep("health",37.5f);
        display.look();
        CHECK(display.shapes.size()==7)
        CHECK(same(display.shapes[1].w,47) && same(display.shapes[2].w,23.5f))
        display.parts.keep("health",0);
        display.look();
        CHECK(display.shapes.size()==5)
        display.parts.keep("health",125);
        display.look();
        CHECK(display.shapes.size()==9)
    }
    {
        Level hud;
        control(hud,noParent,{"Canvas"});
        control(hud,0,{"Image",{{"fade_left",1}}});
        control(hud,0,{"RadialMeter",{{"icon",2},{"segments",10},{"full",200}}, "", "", {{"filled_by","energy"}}});
        hud=saved(hud);
        Page page(hud);
        page.parts.keep("energy",150);
        page.look();
        CHECK(page.shapes.size()==2 && page.shapes[0].kind==ScreenShape::Kind::Fade)
        const auto ring=page.shapes[1];
        CHECK(ring.kind==ScreenShape::Kind::Gauge && same(ring.around,.75f) && ring.align==2 && ring.begin==10)
        page.parts.keep("energy",10);
        page.look();
        CHECK(same(page.shapes[1].around,.05f) && page.shapes[1].color.g<ring.color.g)
    }
    { // A picture shows as much of itself as a kept number says, from its left or from its bottom, and the number can be too large or absent.
        Level hud;
        control(hud, noParent, {"Canvas", {}});
        for (float from : {0.f, 1.f})
            control(hud, 0, {"Image", {{"width", 200}, {"height", 100}, {"filled", from}, {"full", 50}}, "", "", {{"filled_by", "health"}}});
        control(hud, 0, {"Image", {{"width", 200}, {"height", 100}}});
        hud = saved(hud);
        Page bars(hud);
        for (auto [health, part] : {std::pair{-1.f, 0.f}, {0.f, 0.f}, {10.f, .2f}, {50.f, 1.f}, {80.f, 1.f}}) {
            if (health >= 0)
                bars.parts.keep("health", health);
            bars.look();
            CHECK(bars.shapes.size() == 3)
            auto& s = bars.shapes;
            CHECK(same(std::min(s[0].cut[2], s[0].x + s[0].w) - s[0].x, 200 * part) && same(s[1].y + s[1].h - std::max(s[1].cut[1], s[1].y), 100 * part))
            CHECK(s[2].cut[2] >= s[2].x + s[2].w && s[2].cut[1] <= s[2].y)
        }
    }
    for (float health : {0.f, 25.f}) { // An empty dial draws nothing, not even a thin line.
        Level hud;
        control(hud, noParent, {"Canvas"}), control(hud, 0, {"Image", {{"filled", 2}, {"full", 50}}, "", "", {{"filled_by", "health"}}});
        Page page(hud);
        page.parts.keep("health", health), page.turn();
        CHECK(page.shapes.size() == (health > 0 ? 1 : 0))
    }
    for (float part : {0.f, .05f, .125f, .3f, .5f, .77f, .95f, 1.f}) { // The dial covers that angle of the square, along the clock and with its edge on that of the square.
        const auto dial = dialOf(part);
        float angle = 0;
        for (size_t k = 1; k < dial.size(); k++) {
            const float x = dial[k][0] - .5f, y = dial[k][1] - .5f;
            CHECK(same(std::max(std::abs(x), std::abs(y)), .5f))
            if (k > 1) {
                const float bx = dial[k - 1][0] - .5f, by = dial[k - 1][1] - .5f, turn = std::atan2(bx * y - by * x, bx * x + by * y);
                CHECK(turn > -.001f)
                angle += turn;
            }
        }
        CHECK(same(dial[0][0], .5f) && same(dial[1][0], .5f) && same(dial[1][1], 0) && same(angle, part * 2 * pi))
    }
    { // An Entry takes letters of 1 to 4 bytes up to its number, and what it keeps goes on to the next level and into texts.
        Level form;
        control(form, noParent, {"Canvas", {{"menu", 1}}}), control(form, 0, {"Entry", {{"most", 6}}, "", "hero"});
        control(form, 0, {"Button", {{"y", 80}}, "", "Go"}), control(form, 0, {"Text", {{"y", 160}}, "", "Hello {hero}!"});
        Page page(form);
        page.turn();
        CHECK(page.view.typing())
        page.play(2, {.typed = "Åsa\r€😀xyz\b\b"});
        CHECK(page.count("Hello Åsa€!") && page.count("Åsa€|") && page.parts.kept("hero") == 4)
        page.turn({.accept = true}), page.play(2, {.typed = "no"});
        CHECK(!page.view.typing() && page.count("Åsa€") && keptWords(page.parts.kept(), "hero") == "Åsa€")
        Components next(page.sim, page.parts.kept());
        CHECK(next.running() == 4 && next.controls()[1].second->typed == "Åsa€")
    }
    { // Boxes that put what is in them in order, and a screen that a channel opens, that stays, fades and closes.
        Level rows;
        const auto canvas = control(rows, noParent, {"Canvas", {{"menu", 1}}});
        const auto column = control(rows, canvas, {"Image", {{"width", 300}, {"height", 400}, {"anchor_x", 0}, {"anchor_y", 0}, {"arrange", 1}, {"gap", 10}}});
        const auto top = control(rows, column, {"Button", {{"width", 0}, {"fill_x", 1}, {"height", 50}, {"channel", 7}}, "", "Open"});
        const auto middle = control(rows, column, {"Image", {{"width", 0}, {"fill_x", 1}, {"fill_y", 1}, {"arrange", 2}, {"gap", 0}}});
        const auto last = control(rows, column, {"Text", {{"height", 40}}, "", "x"});
        const auto left = control(rows, middle, {"Image", {{"width", 100}}}), right = control(rows, middle, {"Image", {{"fill_x", 1}}});
        const auto grid = control(rows, canvas, {"Image", {{"width", 320}, {"height", 200}, {"anchor_x", 0}, {"anchor_y", 0}, {"x", 400}, {"arrange", 3}, {"gap", 10}, {"columns", 3}}});
        const auto cell = rows.objects.size(); // The first of five.
        for (float height : {40.f, 60.f, 40.f, 40.f, 40.f})
            control(rows, grid, {"Image", {{"height", height}}});
        const auto menu = control(rows, noParent, {"Canvas", {{"menu", 1}, {"channel", 7}, {"stays", 1}, {"fade", .5f}, {"order", 1}}});
        const auto back = control(rows, menu, {"Button", {{"closes", 1}, {"opacity", .8f}}, "", "Back"});
        Page page(rows);
        auto& view = page.view;
        auto is = [&](size_t object, float x, float y, float w, float h) {
            const auto p = page.place(object);
            return same(p.x, x) && same(p.y, y) && same(p.w, w) && same(p.h, h);
        };
        auto fadeOf = [&] {
            const auto it = std::ranges::find(page.shapes, "Back", &ScreenShape::text);
            return it == page.shapes.end() ? 0.f : it->opacity;
        };
        page.turn();
        CHECK(is(top, 0, 10, 300, 50) && is(middle, 0, 70, 300, 270) && same(view.places().front().w, 1280))
        CHECK(is(left, 0, 55, 100, 300) && is(right, 100, 55, 200, 300))
        CHECK(is(cell, 410, 10, 93.333f, 40) && is(cell + 2, 616.667f, 10, 93.333f, 40) && is(cell + 3, 410, 80, 93.333f, 40) && is(cell + 4, 513.333f, 80, 93.333f, 40))
        CHECK(same(page.place(last).y, 350) && fadeOf() == 0)
        for (int round = 0; round < 2; round++) {
            page.play(11, {.accept = true}); // The button holds its channel for one step.
            CHECK(fadeOf() > .1f && fadeOf() < .5f && view.focused() == back)
            page.play(40);
            CHECK(std::abs(fadeOf() - .8f) < .001f)
            page.play(2, {.accept = true});
            CHECK(fadeOf() > .5f && fadeOf() < .8f && view.focused() == top) // It goes, and takes no clicks.
            page.play(40);
            CHECK(fadeOf() == 0)
        }
    }
    { // A list at the left, and a tall button beside it: the keys go to what is in that direction, and else to the next.
        Level rows;
        control(rows, noParent, {"Canvas", {{"menu", 1}}});
        const auto button = [&](const char* name, float x, float y, float high = 40) { return control(rows, 0, {"Button", {{"x", x}, {"y", y}, {"width", 100}, {"height", high}}, "", name}); };
        const auto one = button("One", -200, -50), two = button("Two", -200, 0), three = button("Three", -200, 50), side = button("Side", 0, 0, 140);
        Page page(rows);
        auto goes = [&](int along, int across) { ScreenInput in; in.along = along, in.across = across; return page.look(in), page.look({}), page.view.focused(); };
        page.look({}), page.look({});
        CHECK(page.view.focused() == one)
        CHECK(goes(1, 0) == two && goes(0, 1) == side && goes(0, -1) == two && goes(1, 0) == three)
        CHECK(goes(-1, 0) == two && goes(-1, 0) == one)
        for (int i = 0; i < 2; i++)
            goes(1, 0);
        CHECK(page.view.focused() == three && goes(1, 0) == one) // Nothing is below: the order of reading begins again.
    }
    { // A list of 10 buttons in a box for 4. The third column of the test: wheel, keys, and what is cut.
        Level rows;
        control(rows, noParent, {"Canvas", {{"menu", 1}}}), control(rows, 0, {"Image", {{"width", 300}, {"height", 200}, {"scroll", 1}}});
        for (int i = 0; i < 10; i++)
            control(rows, 1, {"Button", {{"anchor_y", 0}, {"y", 50.f * float(i)}, {"height", 40}}, "", std::format("Row {}", i)});
        Page page(rows);
        auto turn = [&](ScreenInput in = {}) { page.look(in); }; // Without a step, which forgets the clicks.
        auto mouse = [&](float x, float y, bool down = false, float wheel = 0) { turn({.x = x, .y = y, .down = down, .wheel = wheel}); };
        auto row = [&](size_t i) { return page.place(i + 2); };
        auto keys = [&] {
            for (int i = 0; i < 12; i++)
                turn({.along = 1}), turn();
        };
        turn(), turn();
        CHECK(same(row(0).y, 260) && page.count("Row 3") && !page.count("Row 4") && std::ranges::all_of(page.shapes, [](auto& s) { return s.cut[2] > s.cut[0] && s.cut[3] <= 720; }))
        mouse(640, 300, false, -1), turn();
        CHECK(same(row(0).y, 200) && page.count("Row 1") && !page.count("Row 0") && page.count("Row 5"))
        mouse(640, 240), mouse(640, 240, true), mouse(640, 240); // A row is here, but the list has cut it.
        CHECK(!row(0).control->clicks && !row(1).control->clicks)
        mouse(100, 300, false, -1), turn();
        CHECK(same(row(0).y, 200)) // Not over the list.
        mouse(640, 300, false, -50), turn();
        CHECK(same(row(9).y + 40, 460 - 8) && page.count("Row 9"))
        keys();
        mouse(785, 270), mouse(640, 300, false, 50), turn(); // The bar: 200 of 500 are seen.
        mouse(785, 270), mouse(785, 270, true), mouse(785, 310, true), mouse(900, 310, true), mouse(900, 310, true);
        const auto moved = row(0).y;
        CHECK(moved < 180 && moved > 140)
        mouse(900, 310), mouse(900, 400), turn();
        CHECK(same(row(0).y, moved) && !row(2).control->clicks)
        keys();
        const auto at = row(page.view.focused() - 2);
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
    const auto memory = parts.memory(everyObject(l));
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
    Page later(l, parts.kept(), &memory);
    later.look();
    CHECK(later.view.menu() && later.place(toggle).control->value == 0 && same(later.place(slider).control->value, .5f))
    l.objects[button].components[0].text = std::string(1001, 'a');
    CHECK(rejects([&] { l.validate(); }))
}
// Characters that jump over gaps, climb onto ledges and jump down.
static void leaps() {
    // A yard, a gap of 2.5 m, a second yard, and a platform of 1.5 m on it. A long bridge goes around the gap.
    auto yard = [](float gap, std::vector<Component> parts, bool bridge = false, bool wall = false) {
        Level l;
        auto solid = [&](const char* name, Vec3 at, Vec3 size, std::vector<Component> more = {}) { return add(l, thing(name, at, size, Body::Fixed, std::move(more))); };
        solid("One", {-5 - gap / 2, -1, 0}, {10, 2, 10}), solid("Two", {6 + gap / 2, -1, 0}, {12, 2, 10});
        solid("Platform", {8, .75f, 0}, {4, 1.5f, 10});
        solid("Who", {-6, .9f, 0}, {.5f, 1.8f, .5f}, std::move(parts));
        add(l, thing("Goal", {8, 1.5f, 0}));
        add(l, holder("Area", {{"Navigation", {{"width", 40}, {"depth", 40}, {"height", 10}}}}, {0, 2, 0}));
        if (bridge)
            solid("Bridge", {0, -1, 0}, {gap, 2, 2}, {});
        if (wall)
            solid("Wall", {0, 0, 0}, {.3f, 6, 10});
        return l;
    };
    const Component goes{"Agent", {{"speed", 4}, {"stop", .3f}, {"arrived", 9}}, "", "Goal"};
    auto leap = [](float gap, float up, float down = 3) { return Component{"Leaps", {{"gap", gap}, {"up", up}, {"down", down}}}; };
    using Way = Route::Way;
    auto count = [](const Route& r, Way way) { return std::ranges::count_if(r.points, [&](auto& p) { return p.way == way; }); };
    {
        const auto l = yard(2.5f, {goes, leap(3, 2)});
        auto [physics, parts] = Playing(l);
        const size_t who = 3;
        float highest = 0, deepest = 10, fastest = 0;
        size_t steps = 0, air = 0;
        Vec3 last = physics.position(who);
        std::optional<Playing> later; // Saved in the middle of the jump.
        for (; steps < 1200 && !parts.on(9); steps++) {
            parts.step(1 / 120.f);
            const auto at = physics.position(who);
            fastest = std::max(fastest, length(at - last) * 120), last = at;
            air += parts.navigation()->flights.contains(who);
            if (at.x < 3)
                highest = std::max(highest, at.y), deepest = std::min(deepest, at.y);
            if (!later && parts.navigation()->flights.contains(who) && std::abs(at.x) < .5f) {
                auto kept = l;
                kept.objects[who].transform = parts.object(who).transform;
                const auto memory = parts.memory({0, 1, 2, 3, 4, 5});
                later.emplace(kept, std::map<std::string, float>{}, &memory);
            }
        }
        CHECK(parts.on(9) && near(physics.position(who), {8, 2.4f, 0}, .5f))
        CHECK(highest > 1.15f && highest < 2 && deepest > .8f && fastest < 9 && air > 60) // Over the gap in an arc.
        CHECK(later)
        CHECK(later->parts.navigation()->flights.contains(who))
        for (int i = 0; i < 1200 && !later->parts.on(9); i++) {
            later->parts.step(1 / 120.f);
            CHECK(later->sim.position(who).y > .8f)
        }
        CHECK(later->parts.on(9))
        // One jump there, one climb, and back down.
        auto& nav = *parts.navigation();
        const auto there = nav.route({-6, 0, 0}, {8, 1.5f, 0}, {3, 2, 3}), back = nav.route({8, 1.5f, 0}, {-6, 0, 0}, {3, 2, 3});
        CHECK(there.complete && count(there, Way::Jump) == 1 && count(there, Way::Climb) == 1)
        CHECK(back.complete && count(back, Way::Jump) >= 1 && count(back, Way::Climb) == 0)
        CHECK(!nav.route({-6, 0, 0}, {8, 1.5f, 0}).complete && !nav.route({-6, 0, 0}, {8, 1.5f, 0}, {2, 2, 3}).complete) // Without Leaps, and too wide.
        CHECK(!nav.route({-6, 0, 0}, {8, 1.5f, 0}, {3, 1.2f, 3}).complete && !nav.route({8, 1.5f, 0}, {-6, 0, 0}, {3, 2, 1}).complete) // Too high, and too deep.
        nav.obstacle(who, Physics::Box{{0, 1, 0}, {Vec3{.2f, 0, 0}, {0, 2, 0}, {0, 0, 6}}}); // A closed door in the air.
        CHECK(!nav.route({-6, 0, 0}, {8, 1.5f, 0}, {3, 2, 3}).complete)
    }
    { // A bridge is better than a jump, and nobody jumps through a wall.
        auto [physics, parts] = Playing(yard(2.5f, {goes, leap(3, 2)}, true));
        steps(parts, 2);
        CHECK(count(parts.navigation()->routes.at(3), Way::Jump) == 0 && parts.navigation()->routes.at(3).complete)
        auto [other, walled] = Playing(yard(2.5f, {goes, leap(3, 2)}, false, true));
        steps(walled, 2);
        CHECK(!walled.navigation()->routes.at(3).complete)
    }
    { // With a brain.
        const auto file = (freshFolder("leaps-test") / "Go.brain").string();
        Brain::parse("brain 1\nsteps \"\"\n  go \"Goal\" to 3 speed 4\n  wait \"\" low 100 high 100\n").save(file);
        auto [physics, parts] = Playing(yard(2.5f, {{"Brain", {}, file}, leap(3, 2)}));
        steps(parts, 1200);
        CHECK(near(physics.position(3), {8, 2.4f, 0}, 1.2f))
    }
}
// A time trial with components: the ball works a switch, a door opens, and a checkpoint keeps all of it.
static void timeTrial() {
    Level l;
    auto role = [&](const char* name, GameRole r, Vec3 at, Vec3 size, std::vector<Component> parts = {}) {
        auto o = thing(name, at, size, Body::Fixed, std::move(parts));
        o.trigger = true, o.role = r;
        return add(l, o);
    };
    add(l, thing("Floor", {0, -.5f, 20}, {8, 1, 60}, Body::Fixed));
    auto ball = thing("Ball", {0, .5f, 0}, {1, 1, 1}, Body::Dynamic);
    ball.model = "@sphere", ball.role = GameRole::Player;
    const auto player_ = add(l, ball);
    const auto core = role("Core", GameRole::Pickup, {0, .5f, 4}, {1, 1, 1}, {{"Switch", {{"channel", 3}, {"stay", 1}}}});
    const auto door = add(l, thing("Door", {0, 1, 8}, {8, 2, .5f}, Body::Fixed, {{"Move", {{"y", 4}, {"seconds", .3f}, {"channel", 3}}}}));
    role("Save", GameRole::Checkpoint, {0, .5f, 14}, {8, 1, .5f});
    role("Fence", GameRole::Hazard, {0, .5f, 20}, {2, 1, .5f});
    role("End", GameRole::Finish, {0, .5f, 28}, {8, 1, 1});
    const auto lift = add(l, thing("Lift", {20, 0, 0}, {1, 1, 1}, Body::Fixed, {{"Move", {{"x", 5}, {"seconds", 1}}}}));
    l.validate();
    CHECK(playerStart(l) && near(playerStart(l)->position, {0, .5f, 0}, .01f))
    struct Run : Playing {
        Character body;
        Vec3 velocity{}, home{0, .5f, 0};
        using Playing::Playing;
        explicit Run(const Level& l, const Progress* from = nullptr) : Playing(l, {}, from ? &from->own.memory : nullptr), body(sim, {0, .5f, 0}) {}
        void go(float side, float ahead, float seconds) {
            for (int i = 0; i < int(seconds * 120) && !parts.course()->over(); i++)
                playMoment({sim, parts, body, nullptr, velocity, home}, {.side = side, .ahead = ahead}, 1 / 120.f);
        }
    } run(l);
    CHECK(run.parts.course() && run.parts.course()->total == 1 && run.parts.running() == 3)
    run.go(0, 0, .5f);
    CHECK(run.parts.course()->state == Course::State::Ready && std::abs(run.parts.object(lift).transform.position.x - 20) > .5f) // The level lives before the start.
    CHECK(near(run.body.feet(), run.sim.position(player_), .1f) && run.parts.riding() == player_)
    const auto eye = run.parts.view(&run.body, 1, 0, 70);
    CHECK(eye && eye->fov == 57 && eye->eye.z < -7)
    for (int i = 0; i < 1200 && !run.parts.course()->saves; i++)
        run.go(0, 1, 1 / 119.f);
    CHECK(run.parts.course()->collected == 1 && run.parts.hidden().contains(core) && run.parts.on(3)) // Through the door.
    CHECK(run.parts.object(door).transform.position.y > 4 && run.sim.position(player_).z > 13)
    run.parts.course()->saves = false;
    const auto kept = progressOf("x", l.objects.size(), run.sim, run.parts, nullptr);
    run.go(0, 1, 5);
    CHECK(run.parts.course()->state == Course::State::Crashed && run.parts.course()->canResume())
    const Course was = *run.parts.course();
    auto next = l;
    addCopies(next, kept);
    Run again(next, &kept);
    placeBodies(again.sim, next, kept);
    *again.parts.course() = was;
    CHECK(again.parts.course()->resume(next, again.sim))
    CHECK(again.parts.hidden().contains(core) && again.parts.course()->collected == 1 && again.parts.course()->elapsed >= was.elapsed)
    again.go(1, 0, .4f);
    again.go(0, 1, 6);
    CHECK(again.parts.course()->state == Course::State::Finished && again.parts.object(door).transform.position.y > 4)
    // What sends the player back ends the run, and a level without a finish is no time trial.
    Run third(l);
    third.go(0, 1, .1f);
    third.parts.sendBack();
    third.go(0, 1, .1f);
    CHECK(third.parts.course()->state == Course::State::Crashed)
    auto open = l;
    open.objects.pop_back(), open.objects.pop_back();
    CHECK(!Playing(open).parts.course())
}
static void navigation() {
    // Two rooms with a wall between them. The near doorway is at x = 0 and the far one at x = 7.
    Level l;
    auto solid = [&](const char* name, Vec3 at, Vec3 size, std::vector<Component> parts = {}) {
        return add(l, thing(name, at, size, Body::Fixed, std::move(parts)));
    };
    add(l, flatFloor(20));
    solid("Wall 1", {-5.5f, 1.5f, 0}, {9, 3, .5f}), solid("Wall 2", {3.5f, 1.5f, 0}, {5, 3, .5f}), solid("Wall 3", {9, 1.5f, 0}, {2, 3, .5f});
    auto door = solid("Door", {0, 1.5f, 0}, {2, 3, .3f}, {{"Move", {{"y", 4}, {"seconds", .5f}, {"channel", 1}}}, {"Obstacle", {}}});
    for (int k = 0; k < 5; k++) // Stairs to a platform of 1.5 m, and a hole to an island.
        solid("Stair", {-9 + .5f * k, .15f * (k + 1), 7}, {.5f, .3f * (k + 1), 3});
    solid("Platform", {-5, .75f, 7}, {3, 1.5f, 3}), solid("Island", {0, .75f, 8}, {2, 1.5f, 2});
    const auto goal = add(l, thing("Goal", {0, 0, 5}));
    add(l, holder("Area", {{"Navigation", {{"width", 22}, {"depth", 22}, {"height", 8}}}}, {0, 2, 0}));
    auto agent = solid("Agent", {0, .9f, -5}, {.5f, 1.8f, .5f}, {{"Agent", {{"speed", 4}, {"stop", .5f}, {"arrived", 9}}, "", "Goal"}});
    add(l, holder("Link", {{"Link", {{"x", 3.7f}, {"z", .5f}, {"channel", 2}}}}, {-3.9f, 1.5f, 7.5f}));
    l.validate();
    savePrefab(l, int(agent), "feature-agent.prefab");
    CHECK(loadPrefab("feature-agent.prefab")[0].components == l.objects[agent].components)
    fs::remove("feature-agent.prefab");

    auto [physics, parts] = Playing(l);
    CHECK(parts.running() == 5)
    auto& nav = *parts.navigation();
    auto run = [&](float seconds) { steps(parts, int(seconds * 120)); };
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
    CHECK(near(physics.position(agent), {0, .9f, 5}, .65f) && parts.on(9))
    parts.move(goal, {5, 0, 5}, {}); // It goes away.
    run(.5f);
    CHECK(!parts.on(9))
    run(2);
    CHECK(near(physics.position(agent), {5, .9f, 5}, .65f) && parts.on(9))
    // Up the stairs, but not up the side. The island needs the link.
    auto up = nav.route({-9, 0, 3}, {-5, 1.5f, 7});
    CHECK(up.complete && std::abs(up.points.back().at.y - 1.5f) < .01f)
    auto lost = nav.route({-9, 0, 3}, {0, 1.5f, 8});
    CHECK(!lost.complete && !lost.points.empty())
    auto same = [&] { // One search for all cells says the same as a route to each.
        auto& map = *nav.maps().begin()->second;
        const auto reached = nav.reached(map, {-9, 0, 3});
        int yes = 0, no = 0;
        for (int i = 0; i < int(map.size()); i += 7)
            if (!map.blocked(i)) {
                if (nav.route({-9, 0, 3}, map.center(i)).complete != reached[size_t(i)])
                    return 0;
                (reached[size_t(i)] ? yes : no)++;
            }
        return no ? yes : 0;
    };
    const int without = same();
    CHECK(without > 50)
    parts.send(2, true);
    run(1 / 60.f);
    CHECK(same() > without) // The island too, over the link.
    auto over = nav.route({-9, 0, 3}, {0, 1.5f, 8});
    CHECK(over.complete && std::ranges::count_if(over.points, [](auto& p) { return p.way == Route::Way::Link; }) == 1)
    CHECK(nav.route({0, 1.5f, 8}, {-9, 0, 3}).complete && nav.route({0, 30, 0}, {0, 0, 5}).points.empty())
    physics.enable(door, false); // Gone: the way is free.
    run(1 / 60.f);
    CHECK(nav.route({0, 0, -5}, {0, 0, 5}).points.size() == 2)

    // An agent goes to the player, and a loose crate in the only doorway stops it.
    auto [yard, guard] = Playing({.objects = {flatFloor(12), thing("Wall 1", {-3.5f, 1.5f, 0}, {5, 3, .5f}, Body::Fixed), thing("Wall 2", {3.5f, 1.5f, 0}, {5, 3, .5f}, Body::Fixed),
                                           thing("Crate", {4, .75f, 4}, {1.8f, 1.5f, 1}, Body::Dynamic, {{"Obstacle", {}}}), holder("Area", {{"Navigation", {{"width", 12}, {"depth", 12}}}}, {0, 2, 0}),
                                           thing("Guard", {0, .9f, -4}, {.5f, 1.8f, .5f}, Body::Fixed, {{"Agent", {{"speed", 4}}, "", "player"}})}});
    Character walker(yard, {0, 0, 4});
    auto walk = [&](float seconds) { steps(guard, int(seconds * 120), &walker); };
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
    for (bool avoids : {true, false}) {
        Level path{.objects = {flatFloor(12), thing("End", {0, .9f, 4}), holder("Area", {{"Navigation", {{"width", 12}, {"depth", 12}}}}, {0, 2, 0}),
                        thing("Guard", {0, .9f, -4}, {.5f, 1.8f, .5f}, Body::Fixed, {{"Agent", {{"speed", 3}, {"stop", .3f}, {"avoid", float(avoids)}}, "", "End"}})}};
        auto [place, parts] = Playing(path);
        Character stands(place, {0, 0, 0});
        float nearest = 100;
        for (int i = 0; i < 600; i++) {
            parts.step(1 / 120.f, &stands);
            nearest = std::min(nearest, length(flat(place.position(3))));
        }
        CHECK(near(place.position(3), {0, .9f, 4}, .6f) && (avoids ? nearest > .5f : nearest < .1f))
    }

    // Terrain: around a steep hill.
    Level land{.objects = {thing("Ground", {}, {1, 1, 1}, Body::Fixed)}};
    Terrain hill(64, 32);
    for (int z = 0; z <= 64; z++)
        for (int x = 0; x <= 64; x++)
            hill.heights[size_t(x + z * 65)] = std::max(0.f, 6 - 2 * std::hypot(float(x - 32) / 2, float(z - 32) / 2));
    land.objects[0].model = "@terrain", land.objects[0].terrain = std::make_shared<Terrain>(hill);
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
    add(m, flatFloor(30));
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
    Level big{.objects = {flatFloor(100)}};
    for (int i = 0; i < 300; i++)
        big.objects.push_back(thing("Block", {-46.f + float(i % 20) * 4.8f, 1, -46.f + float(i / 20) * 6.4f}, {3, 2, 1}, Body::Fixed));
    Physics large(big);
    settings.values["cell"] = .25f, settings.values["width"] = 100, settings.values["depth"] = 100;
    std::shared_ptr<WalkMap> field;
    Route far;
    const double made = milliseconds([&] { field = walkMap(large, big, {0, 4, 0}, settings); }), found = milliseconds([&] { far = field->route({-49, 0, -49}, {49, 0, 49}, {}); });
    CHECK(far.complete)
    std::cout << "100 x 100 m: " << field->size() << " cells in " << made << " ms, a way across in " << found << " ms\n";
    std::vector<WalkMap::Link> jumps;
    const double looked = milliseconds([&] { jumps = field->leaps({3, 2, 3}, [&](Vec3 at, Vec3 size) { return !large.filled(at, size); }); }), jumping = milliseconds([&] { far = field->route({-49, 0, -49}, {49, 0, 49}, {}, jumps); });
    CHECK(far.complete && !jumps.empty())
    std::cout << jumps.size() << " places to jump or climb in " << looked << " ms, a way across with them in " << jumping << " ms\n";
}
static void stories() {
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
    Level l{.objects = {flatFloor(40), thing("Lamp", {0, 5, 0}), thing("Place", {5, 0, 0}),
                 holder("Tale", {{"Story", {}, file}})}};
    CHECK(storyProblem(t, *t.find(4), l).empty() && !storyProblem(t, *t.find(3), l).size())
    t.find(4)->object = "Moon";
    CHECK(storyProblem(t, *t.find(4), l) == "No object named Moon")
    auto says = [](const Page& page, const std::string& words) {
        return std::ranges::any_of(page.shapes, [&](auto& s) { return s.text.starts_with(words); });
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
        loud.objects.push_back(thing("Hello voice"));
        loud.objects.back().sound = {.file = "hello.wav", .start = SoundSource::Start::Script};
        CHECK(storyProblem(told, *told.find(2), loud).empty())
        Page page(loud);
        auto heard = [&](int turns, ScreenInput in) {
            std::vector<Components::Heard> all;
            for (int i = 0; i < turns; i++) {
                page.turn(i ? ScreenInput{} : in);
                for (auto& h : page.parts.sounds())
                    all.push_back(h);
            }
            return all;
        };
        const auto begins = heard(5, {});
        CHECK(begins.size() == 1 && begins[0].object == 4 && begins[0].volume == 1 && begins[0].from == 0)
        { // A saved game goes on in the middle of the words.
            const auto memory = page.parts.memory(everyObject(loud));
            const auto voices = Playing(loud, page.parts.kept(), &memory).parts.sounds();
            CHECK(voices.size() == 1 && voices[0].object == 4 && voices[0].from > .03f && voices[0].from < .1f)
        }
        const auto ends = heard(4, {.accept = true});
        CHECK(ends.size() == 1 && ends[0].volume == 0)
        fs::remove(spoken);
    }
    { // The picture of a frame: its corners keep their size, and all parts together fill the box without a gap.
        savePng({32, 16, std::vector<uint8_t>(32 * 16 * 4, 255)}, "feature-frame.png");
        for (auto [border, wide, corner] : {std::array{0.f, 400.f, 400.f}, {4.f, 400.f, 4.f}, {4.f, 6.f, 3.f}}) {
            Page page(Level{.objects = {holder("Screen", {{"Canvas", {}}}), holder("Panel", {{"Image", {{"width", wide}, {"height", 100}, {"border", border}}, "feature-frame.png"}})}});
            page.view.frame(page.parts.controls(), [](size_t i) { return int(i) - 1; }, {}, {}, 1280, 720);
            const auto shapes = page.view.frame(page.parts.controls(), [](size_t i) { return int(i) - 1; }, {}, {}, 1280, 720);
            float area = 0;
            for (auto& s : shapes)
                area += s.w * s.h;
            CHECK(shapes.size() == (border == 0 ? 1u : wide < 8 ? 6u : 9u) && std::abs(area - wide * 100) < 1 && std::abs(shapes[0].w - corner) < .01f)
            CHECK(border == 0 || (std::abs(shapes[0].from[2] - .125f) < 1e-5f && std::abs(shapes[0].from[3] - .25f) < 1e-5f && shapes.back().from[2] == 1 && shapes.back().from[3] == 1))
        }
        fs::remove("feature-frame.png");
    }
    { // Words in color. What is no mark stays.
        std::vector<ColoredWords> c;
        CHECK(readMarks("A [color=red]red [Color = #0f08]or[/color] not[/color] [1] [b]x[/b] [color=nothing]y[/color] [", &c) == "A red or not [1] [b]x[/b] [color=nothing]y[/color] [")
        CHECK(c.size() == 3 && c[0].from == 2 && c[0].to == 6 && c[1].from == 6 && c[1].to == 8 && c[1].color.g == 1 && std::abs(c[1].opacity - 136 / 255.f) < 1e-5f && c[2].from == 8 && c[2].to == 12 && c[2].color.r == 1)
        CHECK(readMarks("[color=red") == "[color=red" && readMarks("[/color][color=]") == "[/color][color=]")
        Page page(Level{.objects = {holder("Screen", {{"Canvas", {{"menu", 1}}}}), holder("Go", {{"Button", {}, "", "[color=gold]Go[/color] on"}})}});
        page.view.frame(page.parts.controls(), [](size_t i) { return int(i) - 1; }, {}, {}, 1280, 720);
        CHECK(nameOf(page.view.places(), page.view.places().back(), {}) == "Go on") // A voice does not read the marks.
    }
    { // With a picture of Mira, the words are beside it.
        auto seen = l;
        seen.objects.push_back(holder("Mira", {{"Portrait", {}, "mira.png"}}));
        Page page(seen);
        page.play(3);
        CHECK(page.count("mira.png") && page.count("Hello"))
        const auto face = *std::ranges::find(page.shapes, "mira.png", &ScreenShape::text), words = *std::ranges::find(page.shapes, "Hello", &ScreenShape::text);
        CHECK(face.kind == ScreenShape::Kind::Picture && face.w == 128 && face.h == 128 && face.x >= 190 && face.x + face.w < words.x && words.x + words.w <= 1090 && face.y + face.h <= 720)
    }
    { // Answers with a condition, those that were used, and the last lines.
        const std::string text = "story 1\nnode 1 start 0 0 0 0 \"\" \"\"\nway 5 \"\"\nnode 5 check 0 0 1 0 \"\" \"trust Ada\"\nway 6 \"\"\nway 2 \"\"\n"
                                 "node 6 say 0 0 0 0 \"Ada\" \"You again.\"\nway 2 \"\"\n"
                                 "node 2 choose 0 0 0 0 \"Ada\" \"Well?\"\nway 3 \"Go away.\"\nway 4 \"The letter?\"\nif 0 1 \"read Letter\" \"\"\nway 0 \"Your secret?\"\nif 0 2 \"trust Ada\" \"no trust\"\n"
                                 "node 3 change 0 0 1 -1 \"\" \"trust Ada\"\nway 0 \"\"\nnode 4 say 0 0 0 0 \"Ada\" \"It is mine.\"\nway 2 \"\"\n";
        const auto ada = Story::parse(text);
        CHECK(ada.text() == text && ada.find(2)->ways[1].number == "read Letter" && ada.find(2)->ways[2].reason == "no trust" && storyProblem(ada, *ada.find(2), l).empty())
        CHECK(unreachable(ada) == std::vector<std::string>{"nobody can give the answer \"Your secret?\" of step 2"} && unreachable(ada, {"trust Ada"}).empty())
        auto kind = ada;
        kind.find(3)->value = 1; // It adds up when the player comes again.
        CHECK(unreachable(kind) == std::vector<std::string>{"nobody gets to step 6: You again."})
        kind.find(2)->ways[0].need = 2;
        CHECK(!storyProblem(kind, *kind.find(2), l).empty())
        CHECK(rejects([&] { Story::parse(text + "if 0 1 \"x\" \"\"\n"); }) && rejects([&] { Story::parse("story 1\nnode 1 start 0 0 0 0 \"\" \"\"\nway 2 \"\"\nnode 2 choose 0 0 0 0 \"\" \"\"\nway 0 \"a\"\nif 3 1 \"x\" \"\"\n"); }))
        const auto file = fs::absolute("feature-ada.story").string();
        ada.save(file);
        Level talk{.objects = {flatFloor(40), holder("Ada", {{"Story", {{"once", 0}, {"channel", 7}}, file}})}};
        Page page(talk);
        page.parts.send(7, true), page.play(3);
        CHECK(says(page, "Well?") && says(page, "Go away.") && !says(page, "The letter?") && says(page, "Your secret? (no trust)") && !says(page, "Earlier"))
        page.play(3, {.accept = true}), page.parts.send(7, false), page.play(3);
        CHECK(!page.view.menu() && page.parts.kept("trust Ada") == -1)
        page.parts.keep("read Letter", 1);
        Page later(talk, page.parts.kept()); // A saved game.
        later.parts.send(7, true), later.play(3);
        CHECK(says(later, "You again."))
        later.play(3, {.accept = true});
        CHECK(says(later, "The letter?") && says(later, "Earlier"))
        const auto shades = [&] {
            std::vector<float> out;
            for (auto& p : later.view.places())
                if (p.control->settings.type == "Button" && p.control->settings.text != "Earlier")
                    out.push_back(p.control->of("red"));
            return out;
        }();
        CHECK(shades.size() == 2 && shades[0] != shades[1]) // One was given before.
        later.play(2, {.along = 1});
        later.play(3, {.accept = true});
        CHECK(says(later, "It is mine."))
        auto faced = talk; // The button for the last lines is beside the picture.
        faced.objects[1].components.push_back({"Portrait", {}, "ada.png"});
        Page beside(faced, page.parts.kept());
        beside.parts.send(7, true), beside.play(3), beside.play(3, {.accept = true});
        const auto face = *std::ranges::find(beside.shapes, "ada.png", &ScreenShape::text);
        const auto all = beside.view.places();
        const auto button = std::ranges::find_if(all, [](auto& p) { return p.control->settings.text == "Earlier"; });
        CHECK(button != all.end() && button->x >= face.x + face.w)
        Page large(talk); // Larger letters get more room for the words, not only on the buttons.
        large.parts.letters(1.75f), large.parts.send(7, true), large.play(3);
        const auto room = [](Page& p) {
            for (auto& [object, c] : p.parts.controls())
                if (c->settings.type == "Text" && c->settings.text == "Well?")
                    return c->of("height");
            return 0.f;
        };
        Page normal(talk);
        normal.parts.send(7, true), normal.play(3);
        CHECK(room(normal) == 30 && std::abs(room(large) - 52.5f) < .1f)
        normal.parts.letters(1.75f), normal.play(3); // Chosen during the talk.
        CHECK(std::abs(room(normal) - 52.5f) < .1f)
        for (auto& [object, c] : later.parts.controls())
            if (c->settings.text == "Earlier")
                c->clicks++;
        later.play(3);
        CHECK(later.view.focused() != SIZE_MAX)
        auto called = talk; // The hint of a key does not show behind a talk, where the key does nothing.
        called.objects[0].components.push_back({"Press", {{"channel", 9}, {"near", 0}}, "", "Call"});
        Page behind(called);
        const Character caller(behind.sim, {2, 1, 0});
        behind.who = &caller;
        behind.play(3);
        CHECK(says(behind, "Call"))
        behind.parts.send(7, true), behind.play(3);
        CHECK(says(behind, "Well?") && !says(behind, "Call"))
        CHECK(says(later, "Ada: You again.\nAda: Well?\n> The letter?") && says(later, "It is mine."))
        for (auto& p : later.view.places())
            CHECK(p.x >= 0 && p.y >= 0 && p.x + p.w <= 1280 && p.y + p.h <= 720)
        fs::remove(file);
    }
    Components::Memory memory;
    std::map<std::string, float> kept;
    {
        Page page(l);
        auto& parts = page.parts;
        Character walker(page.sim, {0, 0, 0});
        page.who = &walker, page.play(3);
        CHECK(page.view.menu() && says(page, "Mira") && says(page, "Hello") && says(page, "Continue") && parts.kept("story Tale") == 2)
        for (auto& p : page.view.places())
            CHECK(p.x >= 0 && p.y >= 0 && p.x + p.w <= 1280 && p.y + p.h <= 720)
        page.play(3, {.accept = true});
        CHECK(says(page, "Yes") && says(page, "No"))
        page.play(2, {.along = 1}), page.play(3, {.accept = true});
        CHECK(!page.view.menu() && says(page, "Go there   5 m") && parts.kept("story Tale") == 4 && !parts.checkpoint())
        memory = parts.memory(everyObject(l)), kept = parts.kept();
    }
    {
        Page page(l, kept, &memory); // It goes on where it was.
        auto& parts = page.parts;
        Character walker(page.sim, {0, 0, 0});
        page.who = &walker, page.play(2);
        CHECK(says(page, "Go there") && parts.kept("story Tale") == 4)
        walker.place({4.5f, 0, 0});
        for (int i = 0; i < 10; i++)
            walker.move({0, -1, 0}, 1 / 60.f), page.turn();
        CHECK(parts.checkpoint() && parts.checkpoint()->x > 4 && parts.kept("coins") == 5 && parts.on(3) && parts.controls().empty())
        CHECK(parts.hidden().contains(1))
        page.play(40);
        CHECK(says(page, "End"))
        page.play(3, {.accept = true});
        CHECK(parts.kept("story Tale") == -1 && !page.view.menu() && parts.on(3))
        Page again(l, parts.kept());
        again.play(3);
        CHECK(!again.view.menu() && again.parts.kept("coins") == 5) // once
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
        auto [here, parts] = Playing(with);
        frames(parts, 3);
        CHECK(parts.leaving() && parts.leaving()->level == "Next.level" && parts.leaving()->start == 2 && parts.kept("story Tale") == -1)
    }
    // A story that never waits stops with an error, and the game goes on.
    Story round;
    round.add(Kind::Start, 0, 0).ways[0].to = 2;
    round.add(Kind::Change, 0, 0).ways[0].to = 2;
    round.save(file);
    auto [physics, parts] = Playing(l);
    frames(parts, 3);
    CHECK(parts.controls().empty())
    fs::remove(file);
}
static void flatLevels() {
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
    auto tiles = [](TileMap& map, int from, int to, int y) {
        for (int x = from; x < to; x++)
            map.set(x, y, 1);
    };
    TileMap floor;
    tiles(floor, 0, 20, -1);
    for (int y = 0; y < 6; y++)
        floor.set(15, y, 1);
    auto make = [&](Plane plane) {
        auto level = flatLevel(plane);
        level.objects.push_back(thing("Ground", {}, {1, 1, 1}, Body::Fixed, {{"Tiles", {{"columns", 8}}, "", floor.text()}}));
        level.objects.push_back(holder("Player", {{"Sprite", {{"columns", 8}, {"face", 1}}}, {"SpriteAnimation", {{"first", 2}, {"last", 5}, {"when", 2}}}, {"Player2D", {}}, {"Camera2D", {{"right", 20}}}}, {3, .5f, 0}));
        level.objects.push_back(thing("Box", {8, 3, 0}, {1, 1, 1}, Body::Dynamic, {{"Sprite", {}}}));
        level.objects.back().transform.rotation = {0, 0, .4f};
        for (auto& o : level.objects)
            o.model = "@square";
        return level;
    };
    auto level = make(Plane::Side);
    const auto loaded = saved(level);
    CHECK(loaded.plane == Plane::Side && loaded.objects[0].components[0].text == floor.text())
    level.plane = Plane::None;
    CHECK(saved(level).plane == Plane::None)
    level.plane = Plane::Side;

    auto marks = level;
    auto start = playerStart(marks);
    CHECK(start && std::abs(start->position.x - 3) < .001f && std::abs(start->position.y) < .01f)
    FlatGame game(level, Physics(level).standing(start->position));
    auto& physics = game.sim;
    auto& body = game.body;
    game.go(60, 0);
    CHECK(body->grounded() && std::abs(body->feet().y) < .05f)
    game.go(90, 0, 0, true, true);
    CHECK(game.highest > 2.9f && game.highest < 3.7f)
    game.go(90, 0, 0, true, false);
    CHECK(game.highest > .3f && game.highest < 2.5f) // A short press.
    game.go(120, 1);
    CHECK(body->feet().x > 6 && std::abs(body->feet().z) < .001f && std::abs(body->feet().y) < .05f)
    auto poses = physics.matrices();
    CHECK(std::abs(poses[1].m[12] - body->feet().x) < .1f)
    const auto camera = *game.parts.view(&*body, 0, 0, 70, 1.f);
    CHECK(camera.ortho > 0 && camera.target.x >= 5.9f && camera.target.x <= 14.1f)
    CHECK(game.parts.pictures(poses, camera, 1.f).size() == 3)
    CHECK(std::abs(physics.matrices()[2].m[14]) < .001f && std::abs(std::abs(poses[2].m[10]) - 1) < .001f) // The box stays in the plane, and turns only in it.
    CHECK(poses[2].m[13] > .3f && poses[2].m[13] < 1.2f)
    game.go(900, 1);
    CHECK(body->feet().x < 15 && body->feet().x > 9) // The wall holds the player, and the box the player pushes.

    // Screen by screen, also left of 0, and a box that the player pushes along.
    auto wide = flatLevel(Plane::Side);
    wide.objects.push_back(thing("Floor", {0, -.5f, 0}, {90, 1, 1}, Body::Fixed));
    auto seen = [&](Component eye, float way) {
        auto now = wide;
        now.objects.push_back(holder("Player", {{"Player2D"}, std::move(eye)}, {3, .5f, 0}));
        FlatGame walk(now, {3, 0, 0});
        walk.go(120, way);
        return std::pair{walk.parts.look().at, walk.body->feet().x};
    };
    const float across = 160 / 9.f;
    for (float way : {-1.f, 0.f, 1.f}) {
        const auto [at, feet_x] = seen({"Camera2D", {{"size", 10}, {"way", 2}, {"smooth", 0}}}, way);
        CHECK(std::abs(at.x - (std::floor(feet_x / across) + .5f) * across) < .01f && std::abs(at.y - 5) < .01f && (way >= 0 || at.x < 0))
        const auto [edge, x] = seen({"Camera2D", {{"size", 10}, {"way", 1}, {"part_x", 2}, {"smooth", 0}}}, way);
        CHECK(std::abs(x - edge.x - way * 2) < .02f)
    }
    {
        const auto [at, x] = seen({"Camera2D", {{"size", 10}, {"way", 2}, {"smooth", 0}, {"left", 1}, {"right", 90}, {"part_x", 4}}}, 1);
        CHECK(std::abs(at.x - (std::floor((x - 1) / 4) * 4 + 3)) < .01f)
    }

    FlatGame over(make(Plane::Above), {3, 2, 0});
    over.go(120, 0, 1, true, true);
    CHECK(over.body->feet().y > 5 && std::abs(over.body->feet().x - 3) < .01f && std::abs(over.sim.matrices()[2].m[13] - 3) < .01f) // Nothing falls.
    over.go(300, 0, -1);
    CHECK(over.body->feet().y > -.1f && over.body->feet().y < 1.f) // The tiles hold the player here also.

    // Slopes up and down, a floor of OneWay tiles over the end, and a tilted OneWay board far away.
    TileMap hill, deck;
    tiles(hill, 0, 30, -1), tiles(deck, 14, 19, 2);
    hill.set(6, 0, 3), hill.set(7, 0, 1), hill.set(7, 1, 3), hill.set(8, 0, 1), hill.set(8, 1, 1), hill.set(9, 0, 1), hill.set(9, 1, 4), hill.set(10, 0, 4);
    auto rough = flatLevel(Plane::Side);
    rough.objects.push_back(thing("Hill", {}, {1, 1, 1}, Body::Fixed, {{"Tiles", {{"columns", 8}, {"rises", 2}, {"falls", 3}}, "", hill.text()}}));
    rough.objects.push_back(thing("Deck", {}, {1, 1, 1}, Body::Fixed, {{"Tiles", {{"columns", 8}}, "", deck.text()}, {"OneWay"}}));
    rough.objects.push_back(holder("Player", {{"Sprite"}, {"Player2D"}}, {3, .5f, 0}));
    rough.objects.push_back(thing("Board", {24, 2, 0}, {4, .2f, 1}, Body::Fixed, {{"OneWay"}}));
    rough.objects.back().transform.rotation = {0, 0, -.35f};
    for (auto& o : rough.objects)
        o.model = "@square";
    const auto ground = SolidTiles(rough.objects[0].components[0]);
    CHECK(ground.slopes.size() == 4 && ground.slopes[0].right == 1 && ground.slopes[1].right == 0)
    CHECK(colliderEdges(rough.objects[0]).size() == 4 * 6 + ground.boxes.size() * 8)
    FlatGame climb(rough, {3, 0, 0});
    auto feet = [&] { return climb.body->feet(); };
    climb.go(120, 1);
    CHECK(climb.highest > 1.9f && climb.highest < 2.15f && feet().x > 7.5f)
    climb.go(60, 0);
    const auto rests = feet();
    climb.go(120, 0);
    CHECK(near(feet(), rests)) // It does not slide.
    climb.go(120, 1);
    CHECK(climb.flying < 12 && feet().x > 11 && std::abs(feet().y) < .05f) // Down with its feet on the slope.
    climb.place({16, 0, 0}), climb.go(150, 0, 0, true, true);
    CHECK(climb.highest > 3.05f && std::abs(feet().y - 3) < .05f && climb.body->grounded()) // From below, through it.
    climb.go(60, 0, -1);
    CHECK(std::abs(feet().y - 3) < .05f) // Down alone does nothing.
    climb.go(150, 0, -1, true, true);
    CHECK(climb.highest < 3.05f && std::abs(feet().y) < .05f && climb.body->grounded())
    climb.go(150, 0, -1, true, true);
    CHECK(climb.highest > 2 && std::abs(feet().y - 3) < .05f) // A solid floor: a jump, and up again.
    climb.place({12, 0, 0}), climb.go(120, 1);
    CHECK(feet().x > 17 && std::abs(feet().y) < .05f) // Walks below it.
    climb.place({24, 0, 0}), climb.go(150, 0, 0, true, true);
    CHECK(climb.highest > 2.1f && feet().y > 2 && feet().y < 2.6f && climb.body->grounded())
    climb.go(150, 0, -1, true, true);
    CHECK(std::abs(feet().y) < .05f)

    { // Slopes over two tiles, one tile high.
        TileMap low;
        tiles(low, 0, 30, -1);
        low.set(6, 0, 3), low.set(7, 0, 4), low.set(8, 0, 1), low.set(9, 0, 5), low.set(10, 0, 6);
        auto gentle = flatLevel(Plane::Side);
        gentle.objects = {rough.objects[0], rough.objects[2]};
        gentle.objects[0].components[0] = {"Tiles", {{"columns", 8}, {"gentle_rises", 2}, {"gentle_falls", 4}}, "", low.text()};
        const auto solid = SolidTiles(gentle.objects[0].components[0]);
        CHECK(solid.slopes.size() == 4 && solid.slopes[0].corners().size() == 3 && solid.slopes[1].corners().size() == 4 && solid.slopes[1].left == .5f && solid.slopes[2].left == 1)
        CHECK(colliderEdges(gentle.objects[0]).size() == 2 * (3 + 4 + 4 + 3) + solid.boxes.size() * 8)
        FlatGame hike(gentle, {4, 0, 0});
        float most = 0, worst = 0;
        int off = 0;
        for (int i = 0; i < 180; i++) {
            hike.go(1, 1);
            const auto at = hike.body->feet();
            most = std::max(most, at.y), off += hike.flying;
            if (at.x > 6.5f && at.x < 7.5f) // Half as steep as the other slopes. Its body is wide, so it stands a little higher.
                worst = std::max(worst, std::abs(at.y - (at.x - 6) / 2));
        }
        CHECK(most > .98f && most < 1.1f && worst < .2f && off < 12 && hike.body->feet().x > 11 && std::abs(hike.body->feet().y) < .05f)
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
    FlatGame run(trap, {3, 0, 0});
    auto& told = run.parts;
    bool back = false;
    for (int i = 0; i < 240 && !back; i++)
        run.go(1, 1), back = told.sentBack();
    CHECK(back && !told.sentBack() && told.checkpoint() && told.checkpoint()->x > 3.5f && told.checkpoint()->x < 5.5f)
}
// Plays the two games that a new 2D project can begin with, to the end.
static void drawnBodies() {
    // A picture of a hill with a dent: half of it is clear. Its body follows the picture, and a body that moves gets the hull.
    Image image{64, 32, std::vector<uint8_t>(64 * 32 * 4, 255)};
    for (int y = 0; y < 32; y++)
        for (int x = 0; x < 64; x++) { // The surface is 24 pixels high at the sides and 8 in the dent. A lone pixel hangs above it.
            const int top = x < 20 || x >= 44 ? 24 : 8;
            image.pixels[size_t(y * 64 + x) * 4 + 3] = 31 - y < top || (x == 40 && y == 2) ? 255 : 0;
        }
    savePng(image, "feature-hill.png");
    auto drawn = thing("Hill", {0, 0, 0}, {8, 4, 1}, Body::Fixed, {{"Sprite", {}}});
    drawn.model = "@square", drawn.collider = Collider::Mesh, drawn.material.texture = "feature-hill.png";
    const auto lines = pictureOutlines(drawn);
    CHECK(lines.size() == 1 && lines[0].size() == 8) // Without the lone pixel.
    auto level = flatLevel(Plane::Side);
    level.objects = {drawn};
    for (float x : {-3.f, 0.f, 3.f})
        level.objects.push_back(ballOf({x, 4, 0}, .5f));
    for (bool mirror : {false, true}) {
        level.objects[0].components[0].values["flip_y"] = mirror;
        Physics sim(level);
        for (int i = 0; i < 120 * 4; i++)
            sim.step(1 / 120.f);
        std::cout << "balls on a drawn hill" << (mirror ? ", mirrored: " : ": ") << sim.pose(1).position.y << " " << sim.pose(2).position.y << " " << sim.pose(3).position.y << "\n";
        for (int k : {1, 2, 3}) // Upside down, its flat side is up.
            CHECK(std::abs(sim.pose(size_t(k)).position.y - (mirror ? 2.25f : k == 2 ? -.75f : 1.25f)) < .05f)
    }
    for (auto& o : level.objects)
        o.collider = Collider::Hull;
    level.objects[0].body = Body::Dynamic;
    const auto hull = colliderEdges(level.objects[0]);
    CHECK(!hull.empty() && std::ranges::all_of(hull, [](Vec3 p) { return std::abs(p.x) < 4.02f && std::abs(p.z) < .52f; }))
    level.objects[0].material.texture = "absent.png"; // Then the shape of the model.
    CHECK(pictureOutlines(level.objects[0]).empty())
    (void)colliderEdges(level.objects[0]);
    fs::remove("feature-hill.png");
}
static void swings() { // Back and forth: 1 2 3 2 1.
    auto level = flatLevel(Plane::Side);
    level.objects = {holder("Bat", {{"Sprite", {{"columns", 8}}}, {"SpriteAnimation", {{"first", 1}, {"last", 3}, {"speed", 10}, {"loop", 2}}}})};
    level.objects[0].model = "@square";
    auto [sim, parts] = Playing(level);
    std::string seen;
    for (int i = 0; i < 9; i++) {
        frames(parts, i ? 6 : 4);
        seen += std::to_string(int(valueOf(*findPicture(parts.object(0)), "frame", 0)));
    }
    std::cout << "back and forth " << seen << "\n";
    CHECK(seen == "123212321")
}
static void tiledMaps() {
    write("feature.tsx", "<?xml version=\"1.0\"?>\n<tileset version=\"1.10\" name=\"Far\" tilewidth=\"16\" tileheight=\"16\"><image source=\"far.png\" width=\"32\" height=\"32\"/></tileset>");
    const auto map = [](const std::string& sky, const std::string& more = {}, const std::string& kind = "orthogonal") {
        return "<?xml version=\"1.0\" encoding=\"UTF-8\"?>\n<!-- <layer> --><map version=\"1.10\" orientation=\"" + kind + "\" width=\"3\" height=\"2\" tilewidth=\"16\" tileheight=\"16\" infinite=\"0\">"
               "<tileset firstgid=\"1\" name=\"Ground\" tilewidth=\"16\" tileheight=\"16\"><image source=\"art/ground.png\" width=\"64\" height=\"16\"/></tileset><tileset firstgid=\"5\" source=\"feature.tsx\"/>"
               "<layer id=\"1\" name=\"Sky\" width=\"3\" height=\"2\" opacity=\"0.5\">" + sky + "</layer>"
               "<layer id=\"2\" name=\"Rock &amp; ice\" width=\"3\" height=\"2\"><properties><property name=\"solid\" type=\"bool\" value=\"true\"/></properties><data encoding=\"csv\">\n0,0,2,\n1,2147483649,3\n</data></layer>" + more + "</map>";
    };
    const std::string plain = "<data><tile gid=\"5\"/><tile/><tile gid=\"8\"/><tile/><tile/><tile/></data>";
    // The same cells as integers of 32 bits, and those also packed with zlib.
    for (auto& sky : {plain, std::string("<data encoding=\"base64\">\n BQAAAAAAAAAIAAAAAAAAAAAAAAAAAAAA\n</data>"), std::string("<data encoding=\"base64\" compression=\"zlib\">eJxjZYAADigNAwABEAAO</data>")}) {
        write("feature.tmx", map(sky, "<objectgroup name=\"Things\"><object id=\"1\" name=\"Door\" x=\"16\" y=\"0\" width=\"16\" height=\"32\"/><object id=\"2\" name=\"Gem\" gid=\"6\" x=\"32\" y=\"32\" width=\"16\" height=\"16\"/><object id=\"3\" name=\"Start\" x=\"8\" y=\"24\"><point/></object></objectgroup>"));
        const auto got = importTiled("feature.tmx");
        CHECK(got.objects.size() == 5 && got.left.find("1 tiles") != std::string::npos)
        auto &far_ = got.objects[0], &rock = got.objects[1], &door = got.objects[2], &gem = got.objects[3], &start = got.objects[4];
        const TileMap a(far_.components[0].text), b(rock.components[0].text);
        CHECK(far_.name == "Sky" && far_.material.texture == "far.png" && far_.body == Body::None && a.at(0, 1) == 1 && a.at(2, 1) == 4 && a.at(1, 1) == 0 && a.at(0, 0) == 0)
        CHECK(rock.name == "Rock & ice" && rock.material.texture == "art/ground.png" && rock.body == Body::Fixed && b.at(2, 1) == 2 && b.at(0, 0) == 1 && b.at(1, 0) == 1 && b.at(2, 0) == 3)
        CHECK(valueOf(far_.components[0], "layer", 0) == -2 && valueOf(rock.components[0], "layer", 0) == -1 && valueOf(far_.components[0], "opacity", 1) == .5f && valueOf(rock.components[0], "columns", 1) == 4)
        CHECK(door.trigger && door.transform.position.x == 1.5f && door.transform.position.y == 1 && door.transform.scale.y == 2)
        CHECK(gem.transform.position.x == 2.5f && gem.transform.position.y == .5f && valueOf(gem.components[0], "frame", 0) == 1)
        CHECK(start.model.empty() && start.transform.position.x == .5f && start.transform.position.y == .5f)
        auto level = flatLevel(Plane::Side);
        level.objects = got.objects;
        level.validate();
        Physics sim(level);
        const auto ground = sim.raycast({.5f, 5, 0}, {0, -1, 0}, 10);
        CHECK(ground && ground->object == 1 && std::abs(ground->distance - 4) < .02f)
    }
    // Damaged files and those that AQUA cannot use say why, and nothing else happens.
    const auto good = map(plain);
    for (size_t cut = 0; cut < good.size(); cut += 7) {
        write("feature.tmx", good.substr(0, cut));
        try {
            (void)importTiled("feature.tmx");
        } catch (const std::runtime_error&) {
        }
    }
    for (auto& bad : {std::string("no map"), map(plain, "", "isometric"), map("<data><tile gid=\"5\"/></data>"), map("<data encoding=\"csv\">99,0,0,0,0,0</data>"), map("<data encoding=\"csv\">99999999999,0,0,0,0,0</data>"), map("<data encoding=\"base64\" compression=\"zlib\">AAAA</data>"), map("<data encoding=\"base64\" compression=\"zstd\">AAAA</data>"), map("")}) {
        write("feature.tmx", bad);
        CHECK(rejects([] { importTiled("feature.tmx"); }))
    }
    fs::remove("feature.tmx"), fs::remove("feature.tsx");
}
static void flatGames(const fs::path& assets) {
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
        FlatGame game(level, Physics(level).standing(playerStart(marks)->position));
        auto& parts = game.parts;
        const bool falls = level.plane == Plane::Side;
        auto& ways = falls ? side : above;
        size_t leg = 0;
        int step = 0, air = -1; // Since the jump.
        for (; leg < ways.size() && step < 120 * 90; step++) {
            auto& way = ways[leg];
            const auto feet = game.body->feet();
            bool go = true;
            if (air < 0 && !way.wait.empty()) {
                const float x = parts.pose(parts.find(way.wait).at(0)).m[12];
                go = x > way.low && x < way.high;
            }
            if (go && air < 0 && (game.body->grounded() || !falls))
                air = 0;
            const float dx = way.x - feet.x, dy = way.y - feet.y;
            auto toward = [&](float d) { return air < 0 || std::abs(d) < .05f ? 0.f : std::clamp(d * 4, -1.f, 1.f); };
            game.go(1, toward(dx), falls ? 0 : toward(dy), way.jump && !air, way.jump);
            const auto now = game.body->feet();
            if (parts.sentBack() || now.y < game.player.bottom)
                throw std::runtime_error(std::format("{}: lost on the way to {} at {} {}", name, way.x, now.x, now.y));
            if (air >= 0 && ++air > 5 && std::abs(dx) < .2f && (falls ? game.body->grounded() : std::abs(dy) < .2f))
                leg++, air = -1;
        }
        const auto end = game.body->feet();
        if (leg < ways.size() || !parts.on(1) || !parts.on(2))
            throw std::runtime_error(std::format("{}: stuck on the way to {} at {} {}, coins {}", name, ways[std::min(leg, ways.size() - 1)].x, end.x, end.y, parts.kept("taken 1")));
        std::cout << name << " can be won in " << step / 120 << " s\n";
    }
}
static void mixedColors() {
    auto strong = [](Color c) { return 1 - std::min({c.r, c.g, c.b}) / std::max({c.r, c.g, c.b}); }; // 0: grey.
    for (auto [a, b] : {std::pair<Color, Color>{{1, .8f, .1f}, {.1f, .3f, 1}}, {{1, .1f, .1f}, {.1f, .9f, .3f}}, {{40, 2, 8}, {.1f, 1, .4f}}, {{1, 0, 0}, {0, 0, 1}}}) {
        Effect::Part p;
        p.colors = {{0, a}, {1, b}};
        const float plain = strong(p.color(.5f));
        CHECK(p.mixColors(0) == 7 && p.colors.size() == 9 && p.colors[0].color == a && p.colors[8].color == b && p.colors[4].at == .5f)
        for (auto& c : p.colors)
            CHECK(std::min({c.color.r, c.color.g, c.color.b}) >= 0 && std::max({c.color.r, c.color.g, c.color.b}) <= std::max({a.r, a.g, a.b, b.r, b.g, b.b}) + 1e-4f)
        std::cout << "strength of the color in the middle: " << plain << " plain, " << strong(p.color(.5f)) << " mixed\n";
        CHECK(strong(p.color(.5f)) > plain - .001f)
        Effect e;
        e.parts = {p};
        e.check();
    }
    Effect::Part grey;
    grey.colors = {{0, {1, 1, 1}}, {.5f, {0, 0, 0}}, {.52f, {1, 0, 0}}};
    CHECK(grey.mixColors(0) == 7 && grey.mixColors(8) == 0 && grey.mixColors(9) == 0 && grey.mixColors(99) == 0) // No room, the last one, and none.
    for (auto& c : grey.colors)
        CHECK(std::isfinite(c.color.r + c.color.g + c.color.b))
    CHECK(std::abs(grey.colors[4].color.r - grey.colors[4].color.b) < .01f)
}
static void pictureFonts() {
    const fs::path root = fs::absolute("picture-fonts");
    fs::create_directories(root / "Pixel");
    Image page{8, 4, std::vector<uint8_t>(8 * 4 * 4)};
    for (int y = 0; y < 4; y++) // The left half of the letter is red, and the rest is clear.
        page.pixels[size_t(y) * 32] = page.pixels[size_t(y) * 32 + 3] = 255;
    savePng(page, root / "Pixel/my page.png");
    const auto file = root / "Pixel/Font.fnt";
    auto write = [&](const std::string& page, const std::string& letter) {
        std::ofstream(file, std::ios::binary) << "info face=\"My Font\" size=4 unicode=0\r\ncommon lineHeight=5 base=4 pages=1\r\npage id=0 file=" << page << "\r\nchars count=2\r\n" << letter
                                              << "\r\nchar id=32 x=0 y=0 width=0 height=0 xoffset=0 yoffset=0 xadvance=3 page=0\r\n";
    };
    auto wrong = [&] {
        try {
            PictureFont::load(file).pictures(file);
            return false;
        } catch (const std::exception&) {
            return true;
        }
    };
    const std::string good = "char id=229   x=0     y=0     width=2     height=4     xoffset=1     yoffset=-1    xadvance=3     page=0  chnl=15";
    write("\"my page.png\"", good);
    const auto font = PictureFont::load(file);
    const auto pictures = font.pictures(file);
    const auto& c = font.letters.at(229);
    CHECK(font.high == 5 && font.base == 4 && font.letters.size() == 2 && c.width == 2 && c.left == 1 && c.top == -1 && c.advance == 3 && pictures.at(0).width == 8)
    const auto large = drawLetter(pictures.at(0), c, 3, 6); // One and a half times: the pixel in the middle is half of each.
    CHECK(large.size() == 72 && large[3] == 255 && std::abs(large[7] - 128) < 2 && large[4] == 255 && large[5] == 0 && large[11] == 0)
    CHECK(assetDependencies(file) == std::vector{root / "Pixel/my page.png"})
    Level l{.objects = {holder("Screen", {{"Canvas", {}, file.string()}}), holder("Words", {{"Text", {}, "", "a"}})}};
    l.objects[1].parent = 0;
    {
        Page page(l);
        page.view.frame(page.parts.controls(), [](size_t i) { return int(i) - 1; }, {}, {}, 1280, 720);
        const auto shapes = page.view.frame(page.parts.controls(), [](size_t i) { return int(i) - 1; }, {}, {}, 1280, 720);
        CHECK(shapes.size() == 1 && shapes[0].font == file.string())
    }
    packLevel(l, root / "game");
    const fs::path packed = Level::load(root / "game/game.level").objects[0].components[0].file;
    CHECK(packed.filename() == "Font.fnt" && PictureFont::load(packed).pictures(packed).size() == 1)
    write("\"../my page.png\"", good);
    CHECK(wrong())
    write("\"C:/my page.png\"", good);
    CHECK(wrong())
    write("other.png", good);
    CHECK(wrong())
    for (auto* letter : {"char id=65 x=7 y=0 width=2 height=4 page=0", "char id=65 x=2147483647 y=0 width=2 height=4 page=0", "char id=65 x=0 y=0 width=-1 height=4 page=0",
                         "char id=65 x=0 y=0 width=1 height=1 page=3", "char id=65 xadvance=-99999999999 page=0"}) {
        write("\"my page.png\"", letter);
        CHECK(wrong())
    }
    for (auto* text : {"", "<?xml version=\"1.0\"?><font></font>", "BMF\3", "char", "char =", "page id=0 file=\"", "common lineHeight=-4\npage id=0 file=a.png\nchar id=65 page=0"}) {
        std::ofstream(file, std::ios::binary) << text;
        CHECK(wrong())
    }
    fs::remove_all(root);
}
static void words() {
    // The table: commas, quotes, lines and letters come back, also from Excel with ; between the columns.
    auto table = WordTable::parse("\xef\xbb\xbfWords;Svenska;Deutsch\r\nHello;Hej;\"Guten \"\"Tag\"\"\"\r\n\"One\nTwo; three\";\"Ett\r\nTv\xc3\xa5\"\r\nOnly;;Nur\r\n");
    CHECK(table.rows.size() == 4 && table.between == ';' && WordTable::parse(table.text()).rows == table.rows)
    CHECK(table.rows[1][2] == "Guten \"Tag\"" && table.rows[2][0] == "One\nTwo; three" && table.rows[2][1] == "Ett\nTv\xc3\xa5")
    CHECK(!table.language(0) && !table.language(3) && table.language(1)->size() == 2 && table.language(2)->at("Only") == "Nur")
    CHECK(rejects([] { WordTable::parse("Words,A\n\"no end,b\n"); }) && WordTable::parse("").rows.size() == 1)
    { // One coin and two coins, in each language.
        const auto coins = WordTable::parse("Words,Polski (pl),fr-CA,Svenska,ja\n{coins} {coins|coin|coins},{coins} {coins|moneta|monety|monet},{coins} {coins|sou|sous},{coins} {coins|mynt|mynt},{coins} en\n");
        auto shows = [&](int language, float n) {
            const auto all = coins.language(language);
            return fillText(all ? all->begin()->second : coins.rows[1][0], {{"coins", n}});
        };
        CHECK(shows(0, 0) == "0 coins" && shows(0, 1) == "1 coin" && shows(0, 1.5f) == "1.5 coins" && shows(3, 1) == "1 mynt" && shows(4, 1) == "1 en")
        CHECK(shows(1, 1) == "1 moneta" && shows(1, 3) == "3 monety" && shows(1, 5) == "5 monet" && shows(1, 12) == "12 monet" && shows(1, 22) == "22 monety" && shows(1, 21) == "21 monet")
        CHECK(shows(2, 0) == "0 sou" && shows(2, 1.5f) == "1.5 sou" && shows(2, 2) == "2 sous")
        CHECK(pluralOf("ru", 21) == 0 && pluralOf("ru", 11) == 2 && pluralOf("cs", 22) == 2 && pluralOf("ro", 120) == 2 && pluralOf("lt", 11) == 2 && pluralOf("lv", 10) == 0 && pluralOf("hr", 101) == 0)
        CHECK(fillText("{a|one", {}) == "{a|one" && fillText("{a|}", {}).empty() && fillText("{|x|y}", {}) == "y")
    }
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
    Level l{.objects = {holder("Menu", {{"Canvas", {}}}), holder("Title", {{"Text", {}, "", "Hello"}}),
                 holder("Tale", {{"Story", {}, tale}}), holder("Words", {{"Language", {{"first", 1}}, file}})}};
    l.objects[1].parent = 0;
    l.validate();
    CHECK(wordsOf(l) == std::vector<std::string>({"Hello", "Mira", "Hello", "Continue", "Earlier"}))
    CHECK(table.add(wordsOf(l)) == 3 && table.add(wordsOf(l)) == 0 && table.rows[1][1] == "Hej" && table.rows.back() == std::vector<std::string>({"Earlier", "", ""}))
    Page page(l);
    auto& parts = page.parts;
    auto sees = [&](const char* words) { return page.play(4), page.count(words); };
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
        auto [sim, world] = Playing({.objects = {holder("Tale", {{"Story", {}, tale}})}});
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
}
static void growth() {
    // A lamp that fades, and a platform that grows with what stands on it.
    Level l{.objects = {flatFloor(40), holder("Lamp", {{"Lamp", {{"intensity", 8}, {"channel", 3}, {"fade", 1}}}}, {0, 5, 0}),
                 thing("Block", {5, .5f, 0}, {1, 1, 1}, Body::Fixed, {{"Press", {{"channel", 9}}}}), ballOf({5, 1.5f, 0})}};
    l.objects[3].collider = Collider::Sphere;
    auto [physics, parts] = Playing(l);
    auto shine = [&] { const auto all = parts.lamps(physics.matrices()); return all.empty() ? 0.f : all[0].intensity; };
    auto high = [&] { return 5 - physics.raycast({5.9f, 5, 0}, {0, -1, 0}, 9)->distance; }; // Of the block.
    steps(parts, 5);
    CHECK(shine() == 0)
    {
        auto [still, both] = Playing({.objects = {holder("Lamp", {{"Lamp", {{"intensity", 8}, {"channel", 3}, {"fade", 1}}}, {"Lamp", {{"intensity", 4}, {"channel", 4}, {"fade", 1}}}}, {0, 5, 0})}});
        both.send(4, true);
        steps(both, 180);
        const auto lit = both.lamps(still.matrices());
        CHECK(lit.size() == 2 && lit[0].intensity == 0 && lit[1].intensity == 4)
    }
    { // The light of a real lamp, from a file. A lamp with a bad file shines as before.
        const auto file = std::filesystem::temp_directory_path() / "aqua-lamp.ies";
        std::ofstream(file) << "IESNA\nTILT=NONE\n1 1 1 2 1 1 2 0 0 0\n1 1 1\n0 90\n0\n8 4\n";
        Level two{.objects = {holder("Lamp", {{"Lamp", {{"intensity", 8}}}, {"Lamp", {{"intensity", 8}}}}, {0, 5, 0})}};
        two.objects[0].components[0].file = file.string(), two.objects[0].components[1].file = "none.ies";
        auto [still, both] = Playing(two);
        const auto lit = both.lamps(still.matrices());
        std::filesystem::remove(file);
        CHECK(lit.size() == 2 && lit[0].beam.size() == Light::beamSteps + 1 && lit[0].beam[1] == 1 && lit[0].beam.back() == .5f && lit[1].beam.empty() && lit[1].intensity == 8)
    }
    parts.send(3, true), steps(parts, 60);
    CHECK(shine() > 1 && shine() < 3)
    steps(parts, 90);
    CHECK(shine() == 8)
    const float before = physics.position(3).y;
    for (int i = 0; i < 100; i++)
        parts.resize(2, Vec3{1, 1, 1} * (1 + float(i) * .02f)), steps(parts, 1);
    steps(parts, 60);
    CHECK(std::abs(high() - 1.99f) < .02f && physics.position(3).y > before + .8f)
    // A trigger that is one of several shapes grows with its object, and moves out.
    {
        Level gate{.objects = {thing("Gate", {0, 5, 0}, {1, 1, 1}, Body::Fixed, {{"Press", {{"channel", 9}}}}), ballOf({5, 5, 0})}};
        gate.objects[0].colliders = {{}, {.center = {2, 0, 0}, .trigger = true}};
        auto [hall, doors] = Playing(gate);
        auto enters = [&] {
            doors.step(1 / 120.f);
            return std::ranges::any_of(doors.contacts(), [](auto& e) { return e.begin && e.sensorOwner == 0 && e.sensorSlot == 2; });
        };
        CHECK(!enters())
        doors.resize(0, {2.5f, 1, 1});
        CHECK(enters())
    }
    parts.resize(2, {1, 1, 1}), steps(parts, 120);
    CHECK(std::abs(high()) < .02f && std::abs(physics.position(3).y - before) < .05f)
    // Equal objects have one shape.
    for (int i = 0; i < 1000; i++)
        l.objects.push_back(thing("Rock", {float(i % 40) * 3, 20, float(i / 40) * 3}, {1, 1, 1}, Body::Fixed)), l.objects.back().model = "@sphere", l.objects.back().collider = Collider::Hull;
    std::cout << "1000 equal hulls: " << milliseconds([&] { Physics many(l); }) << " ms\n";
}
static void movingParts() { // A clip that moves a part of a machine: no skin and no shapes. What does not move stays an ordinary object.
    write("lift.bin", bytesOf<float>({0, 0, 0, 1, 0, 0, 0, 1, 0, 0, 1, 0, 0, 0, 0, 3, 0})); // The corners, two times, two places.
    write("lift.gltf", R"({"asset":{"version":"2.0"},"scene":0,"scenes":[{"nodes":[0,1]}],"buffers":[{"uri":"lift.bin","byteLength":68}],
"extensionsUsed":["KHR_lights_punctual"],"extensions":{"KHR_lights_punctual":{"lights":[{"type":"point"}]}},
"nodes":[{"name":"Frame","mesh":0},{"name":"Cage","translation":[2,0,0],"children":[2,3]},{"name":"Door","mesh":0,"translation":[0,1,0]},{"translation":[0,2,0],"extensions":{"KHR_lights_punctual":{"light":0}}}],
"bufferViews":[{"buffer":0,"byteLength":36},{"buffer":0,"byteOffset":36,"byteLength":8},{"buffer":0,"byteOffset":44,"byteLength":24}],
"accessors":[{"bufferView":0,"componentType":5126,"count":3,"type":"VEC3","min":[0,0,0],"max":[1,1,0]},{"bufferView":1,"componentType":5126,"count":2,"type":"SCALAR","min":[0],"max":[1]},{"bufferView":2,"componentType":5126,"count":2,"type":"VEC3"}],
"animations":[{"name":"up","samplers":[{"input":1,"output":2}],"channels":[{"sampler":0,"target":{"node":1,"path":"translation"}}]}],
"meshes":[{"primitives":[{"attributes":{"POSITION":0}}]}]})");
    const auto all = importGltf("lift.gltf");
    CHECK(all.size() == 6 && findComponent(all[0], "Animate") && all[2].name == "Frame" && all[2].model == "lift.gltf#mesh0.0" && all[4].model == "lift.gltf#pose2.0" && all[4].parent == 1)
    CHECK(findComponent(all[5], "Lamp") && findComponent(all[5], "BoneFollow")->text == "Cage")
    { // Its lamp goes up with it.
        auto [sim, parts] = Playing({.objects = all});
        const float from = parts.pose(5).m[13];
        frames(parts, 30);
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
}
static void quakeMaps() {
    auto box = [](Vec3 a, Vec3 b, const std::string& picture, const std::string& how) { // As TrenchBroom writes one.
        std::string out = "{\n";
        auto side = [&](Vec3 p, Vec3 q, Vec3 r) {
            for (auto& v : {p, p + q, p + r})
                out += std::format("( {} {} {} ) ", v.x, v.y, v.z);
            out += picture + " " + how + "\n";
        };
        side(a, {0, 1, 0}, {0, 0, 1}), side(a, {0, 0, 1}, {1, 0, 0}), side(a, {1, 0, 0}, {0, 1, 0});
        side(b, {0, 1, 0}, {1, 0, 0}), side(b, {1, 0, 0}, {0, 0, 1}), side(b, {0, 0, 1}, {0, 1, 0});
        return out;
    };
    const std::string plain = "0 0 0 1 1", valve = "[ 1 0 0 16 ] [ 0 -1 0 0 ] 0 0.5 0.5";
    savePng({1, 1, {9, 9, 9, 255}}, "grass.png");
    write("feature.map", "// Game: Quake\n// entity 0\n{\n\"classname\" \"worldspawn\"\n" + box({-64, -64, -16}, {64, 64, 16}, "grass", plain) + "}\n" +
                             box({0, 0, 16}, {128, 128, 144}, "{rock", valve) + "( 1 0 17 ) ( 0 0 16 ) ( 0 1 16 ) grass " + valve + "\n}\n" + // Half of a cube is left.
                             "{\npatchDef2\n{\ngrass\n( 3 3 0 0 0 )\n(\n( ( 0 0 0 0 0 ) )\n)\n}\n}\n" + box({0, 0, 0}, {32, 32, 32}, "clip", plain) + "}\n}\n" +
                             "{\n\"classname\" \"func_door\"\n\"targetname\" \"Gate\"\n" + box({320, 0, 0}, {352, 64, 96}, "door", plain) + "}\n}\n" +
                             "{\n\"classname\" \"trigger_once\"\n" + box({-32, 32, 16}, {32, 64, 80}, "trigger", plain) + "}\n}\n" +
                             "{\n\"classname\" \"info_player_start\"\n\"origin\" \"32 -32 40\"\n\"angle\" \"90\"\n}\n" +
                             "{\n\"classname\" \"light\"\n\"origin\" \"0 64 96\"\n\"light\" \"320\"\n\"_color\" \"255 128 0\"\n}\n");
    const auto map = importQuake("feature.map");
    for (auto& o : map.objects)
        std::cout << o.name << " in " << o.parent << " at " << o.transform.position.x << " " << o.transform.position.y << " " << o.transform.position.z << "\n";
    std::cout << map.left << "\n";
    CHECK(map.objects.size() == 7 && map.left == ". 1 curved or Doom 3 surfaces stayed out")
    auto l = Level{.objects = map.objects};
    l.validate();
    auto named = [&](const std::string& name) { return size_t(std::ranges::find(l.objects, name, &Object::name) - l.objects.begin()); };
    const auto land = HandShape::of(l.objects[0]);
    std::cout << "The land has " << land->volume() << " m3 and " << land->points.size() << " corners\n";
    CHECK(l.objects[0].name == "feature" && land->closed() && std::abs(land->volume() - 48) < .01f && land->points.size() == 14)
    CHECK(l.objects[0].material.texture == "grass.png" && l.objects[1].name == "{rock" && l.objects[1].parent == 0 && HandShape::part(l.objects[1]) == 1)
    CHECK(!l.objects[named("feature clip")].visible && std::abs(HandShape::of(l.objects[named("feature clip")])->volume() - 1) < .001f)
    CHECK(length(l.objects[named("Gate")].transform.position - Vec3{10.5f, 1.5f, 1}) < .001f)
    auto& zone = l.objects[named("trigger_once")];
    CHECK(zone.trigger && length(zone.transform.position - Vec3{0, 1.5f, 1.5f}) < .001f && length(zone.transform.scale - Vec3{2, 2, 1}) < .001f)
    const auto start = named("Player start");
    CHECK(length(l.objects[start].transform.position - Vec3{1, .5f, -1}) < .001f && unit(row(l.matrices()[start], 2)).z > .999f) // It looks to the north.
    auto& lamp = l.objects[named("light")].components.at(0);
    CHECK(lamp.type == "Lamp" && lamp.values.at("range") == 10 && std::abs(lamp.values.at("green") - .502f) < .001f)
    l.objects.push_back(thing("Ball", {-1, 3, -1}, {1, 1, 1}, Body::Dynamic)), l.objects.back().model = "@sphere";
    l.objects.push_back(thing("Other", {1, 5, 3}, {.5f, .5f, .5f}, Body::Dynamic)), l.objects.back().model = "@sphere";
    auto [physics, parts] = Playing(l);
    frames(parts, 60);
    const float ball = physics.position(l.objects.size() - 2).y;
    std::cout << "A ball lies at " << ball << " and one on the slope is at " << physics.position(l.objects.size() - 1).x << "\n";
    CHECK(std::abs(ball - 1) < .03f && physics.position(l.objects.size() - 1).x < .9f) // The land goes up to the east.
    for (auto text : {"{", "{ \"classname\" \"worldspawn\" { ( 0 0", "{ { ( 0 0 x ) } }", "map", "{ { patchDef2 { } "}) {
        write("feature.map", text);
        CHECK(rejects([] { importQuake("feature.map"); }))
    }
    fs::remove("feature.map"), fs::remove("grass.png");
}
static void oldMaterials() { // glTF with specular and glossiness: a red metal beside dull gray, in pictures of two sizes. Then gold and plastic without one.
    savePng({2, 1, {0, 0, 0, 255, 188, 188, 188, 100}}, "old diffuse.png");
    savePng({4, 1, {231, 124, 89, 255, 231, 124, 89, 255, 56, 56, 56, 51, 56, 56, 56, 51}}, "old shine.png"); // Red: .8, .2, .1.
    write("old.bin", bytesOf<float>({0, 0, 0, 1, 0, 0, 0, 1, 0}));
    write("old.gltf", R"({"asset":{"version":"2.0"},"scene":0,"scenes":[{"nodes":[0]}],"nodes":[{"mesh":0}],"buffers":[{"uri":"old.bin","byteLength":36}],"bufferViews":[{"buffer":0,"byteLength":36}],
"accessors":[{"bufferView":0,"componentType":5126,"count":3,"type":"VEC3","min":[0,0,0],"max":[1,1,0]}],"extensionsUsed":["KHR_materials_pbrSpecularGlossiness"],
"images":[{"uri":"old%20diffuse.png"},{"uri":"old%20shine.png"}],"textures":[{"source":0},{"source":1}],"materials":[
{"alphaMode":"MASK","extensions":{"KHR_materials_pbrSpecularGlossiness":{"diffuseTexture":{"index":0},"specularGlossinessTexture":{"index":1}}}},
{"extensions":{"KHR_materials_pbrSpecularGlossiness":{"diffuseFactor":[0,0,0,1],"specularFactor":[1,0.77,0.34],"glossinessFactor":0.8}}},
{"extensions":{"KHR_materials_pbrSpecularGlossiness":{"diffuseTexture":{"index":0},"specularFactor":[0.03,0.03,0.03],"glossinessFactor":0.25}}},
{"pbrMetallicRoughness":{"metallicFactor":0.5},"extensions":{"KHR_materials_pbrSpecularGlossiness":{"glossinessFactor":0.25}}}],
"meshes":[{"primitives":[{"attributes":{"POSITION":0},"material":0},{"attributes":{"POSITION":0},"material":1},{"attributes":{"POSITION":0},"material":2},{"attributes":{"POSITION":0},"material":3}]}]})");
    std::vector<Material> all;
    for (auto& o : importGltf("old.gltf"))
        if (!o.model.empty())
            all.push_back(o.material);
    CHECK(all.size() == 4 && all[0].cutout == .5f)
    const auto color = readImage(all[0].texture), surface = readImage(all[0].surface);
    CHECK(color.width == 4 && color.height == 1 && surface.width == 4)
    auto is = [](const Image& i, size_t x, std::array<int, 4> want) {
        std::cout << "a point of an old material: " << int(i.pixels[x * 4]) << " " << int(i.pixels[x * 4 + 1]) << " " << int(i.pixels[x * 4 + 2]) << " " << int(i.pixels[x * 4 + 3]) << "\n";
        for (size_t k = 0; k < 4; k++)
            if (std::abs(i.pixels[x * 4 + k] - want[k]) > 2)
                return false;
        return true;
    };
    CHECK(is(color, 1, {231, 124, 89, 255}) && is(surface, 1, {255, 0, 255, 255})) // Smooth metal.
    CHECK(is(color, 3, {188, 188, 188, 100}) && is(surface, 3, {255, 204, 0, 255})) // Rough, and no metal.
    CHECK(all[1].metallic > .99f && std::abs(all[1].color.g - .77f) < .01f && std::abs(all[1].roughness - .2f) < .001f && all[1].texture.empty())
    CHECK(all[2].metallic == 0 && all[2].texture == "old diffuse.png" && all[2].surface.empty() && all[2].roughness == .75f)
    CHECK(all[3].metallic == .5f && all[3].roughness == 1) // The file has the new kind too.
    const auto game = freshFolder("old-game");
    Level l{.objects = importGltf("old.gltf")};
    packLevel(l, game);
    size_t found = 0;
    for (auto& o : Level::load(game / "game.level").objects)
        if (o.material.texture.find("#imagecolor0") != std::string::npos) {
            found++;
            CHECK(is(readImage(o.material.texture), 1, {231, 124, 89, 255})) // Its pictures went along.
        }
    CHECK(found == 1)
    releaseImports();
    for (auto name : {"old.gltf", "old.bin", "old diffuse.png", "old shine.png"})
        fs::remove(name);
    fs::remove_all(game);
}
static void bones() { // Six bones move each corner. The four strongest stay, and make one together.
    std::string bin = bytesOf<float>({0, 0, 0, 1, 0, 0, 0, 1, 0});
    for (auto& set : {bytesOf<uint8_t>({0, 1, 2, 3}), bytesOf<uint8_t>({4, 5, 0, 0}), bytesOf<float>({.05f, .1f, .2f, .05f}), bytesOf<float>({.4f, .2f, 0, 0})})
        bin += set + set + set; // For each corner.
    write("six.bin", bin);
    write("six.gltf", R"({"asset":{"version":"2.0"},"scene":0,"scenes":[{"nodes":[0,1]}],"buffers":[{"uri":"six.bin","byteLength":156}],
"nodes":[{"mesh":0,"skin":0},{"children":[2,3,4,5,6]},{},{},{},{},{}],"skins":[{"joints":[1,2,3,4,5,6]}],
"bufferViews":[{"buffer":0,"byteLength":36},{"buffer":0,"byteOffset":36,"byteLength":12},{"buffer":0,"byteOffset":48,"byteLength":12},{"buffer":0,"byteOffset":60,"byteLength":48},{"buffer":0,"byteOffset":108,"byteLength":48}],
"accessors":[{"bufferView":0,"componentType":5126,"count":3,"type":"VEC3","min":[0,0,0],"max":[1,1,0]},{"bufferView":1,"componentType":5121,"count":3,"type":"VEC4"},{"bufferView":2,"componentType":5121,"count":3,"type":"VEC4"},{"bufferView":3,"componentType":5126,"count":3,"type":"VEC4"},{"bufferView":4,"componentType":5126,"count":3,"type":"VEC4"}],
"meshes":[{"primitives":[{"attributes":{"POSITION":0,"JOINTS_0":1,"JOINTS_1":2,"WEIGHTS_0":3,"WEIGHTS_1":4}}]}]})");
    const auto skin = RigSkin::load("six.gltf#pose0.0");
    fs::remove("six.bin"), fs::remove("six.gltf");
    std::map<int, float> all;
    for (int k = 0; k < 4; k++)
        all[int(skin.joints[1][size_t(k)])] += skin.weights[1][size_t(k)];
    CHECK(all.size() == 4 && std::abs(all[4] - .4f / .9f) < .001f && std::abs(all[1] - .1f / .9f) < .001f && !all.contains(0) && !all.contains(3))
}
static void followers(const fs::path& assets) {
    { // A sword below a character that is turned, scaled and walks: it keeps its place, seen from the hand.
        Level l{.objects = {thing("Walker", {2, 0, 3}, {1.5f, 1.5f, 1.5f})}};
        l.objects[0].transform.rotation = {0, 1, 0};
        for (auto& o : importGltf((assets / "walker.glb").string()))
            add(l, o, size_t(o.parent + 1));
        size_t mesh = 1;
        while (!isRigModel(l.objects[mesh].model))
            mesh++;
        for (auto& o : l.objects)
            for (auto& c : o.components)
                if (c.type == "Animate")
                    c.values["clip"] = 1;
        const auto rig = Rig::load(l.objects[mesh].model);
        const auto rest = rig->solve();
        // The bone that this clip moves most.
        size_t bone = 0;
        {
            auto [physics, parts] = Playing(l);
            frames(parts, 40);
            const auto now = rig->solve(parts.motions().begin()->second);
            float most = 0;
            for (size_t n = 0; n < now.size(); n++)
                if (const float way = length(row(now[n], 3) - row(rest[n], 3)); !rig->names[n].empty() && way > most)
                    most = way, bone = n;
            CHECK(most > .05f)
        }
        const auto at = through(l.matrices()[mesh], row(rest[bone], 3)); // The sword begins at the bone.
        const size_t held = add(l, thing("Sword", at, {.1f, 1, .1f}, Body::None, {{"BoneFollow", {}, "", rig->names[bone]}}));
        reparentObjects(l, {int(held)}, 0);
        CHECK(near(row(l.matrices()[held], 3), at, .001f))
        auto [physics, parts] = Playing(l);
        float away = 0, most = 0;
        for (int i = 0; i < 90; i++) {
            parts.step(1 / 60.f);
            const auto hand = through(parts.pose(mesh), row(rig->solve(parts.motions().begin()->second)[bone], 3));
            away = std::max(away, length(row(parts.pose(held), 3) - hand)), most = std::max(most, length(hand - at));
        }
        std::cout << "The sword moves " << most << " m with its bone, and is at most " << away << " m from it\n";
        CHECK(parts.running() == size_t(2) && most > .05f && away < .002f)
        l.objects[held].components[0].text = "no such bone";
        CHECK(Playing(l).parts.running() == 1)
    }
    { // An exact mesh that a component moves carries what stands on it.
        Level l{.objects = {thing("Lift", {0, 0, 0}, {4, .5f, 4}, Body::Fixed, {{"Move"}}), thing("Box", {0, .76f, 0}, {.5f, .5f, .5f}, Body::Dynamic)}};
        l.objects[0].collider = Collider::Mesh;
        Physics physics(l);
        for (int i = 1; i <= 240; i++)
            physics.drive(0, {i / 120.f, i / 240.f, 0}, {}, 1 / 120.f), physics.step(1 / 120.f);
        CHECK(physics.position(1).x > 1.7f && physics.position(1).x < 2.05f && std::abs(physics.position(1).y - 1.5f) < .05f)
    }
    for (bool thin : {true, false}) { // OneWay: a ball goes up through the floor and lands on it. One without OneWay stays below.
        Level l{.objects = {thing("Floor", {0, 2, 0}, {4, .2f, 4}, Body::Fixed), ballOf({0, 0, 0}, .5f), thing("Ground", {0, -1, 0}, {10, 1, 10}, Body::Fixed)}};
        if (thin)
            l.objects[0].components = {{"OneWay"}};
        Physics physics(l);
        physics.impulse(1, {0, 9, 0});
        float high = 0;
        for (int i = 0; i < 360; i++)
            physics.step(1 / 120.f), high = std::max(high, physics.position(1).y);
        CHECK(thin ? high > 3 && std::abs(physics.position(1).y - 2.35f) < .03f : high < 1.8f && physics.position(1).y < 0)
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
        auto corner = [](const std::string& face) {
            write("cut.obj", "v 0 0 0\nv 1 0 0\nv 1 0 1\nv 0 0 1\nv -1 0 0\nvn 0 1 0\nvt 0 0\nvt 1 0\nvt 1 1\nvt 0 1\nvt 1 1\nvt 0 -1\n" + face + "f 1/1/1 5/6/1 4/5/1\n");
            for (auto& v : readModel("cut.obj"))
                if (length(v.pos) < .001f)
                    return Vec3{v.tangent[0], v.tangent[1], v.tangent[2]};
            return Vec3{};
        };
        // A picture that is mirrored in half of the shape has the other sign there, and the same axis.
        write("mirror.obj", "v 0 0 0\nv 1 0 0\nv 1 0 1\nv 0 0 1\nv -1 0 0\nv -1 0 1\nvn 0 1 0\nvt 0 0\nvt 1 0\nvt 1 1\nvt 0 1\nf 1/1/1 4/4/1 2/2/1\nf 1/1/1 5/2/1 4/4/1\n");
        const auto pair = readModel("mirror.obj");
        fs::remove("mirror.obj");
        for (size_t i : {0, 3}) { // Green in a normal map is up, as in glTF, and v goes down.
            auto &a = pair[i], &b = pair[i + 1], &c = pair[i + 2];
            const Vec3 e = b.pos - a.pos, f = c.pos - a.pos, down = (f * (b.u - a.u) - e * (c.u - a.u)) * (1 / ((b.u - a.u) * (c.v - a.v) - (c.u - a.u) * (b.v - a.v)));
            CHECK(dot(cross(a.normal, {a.tangent[0], a.tangent[1], a.tangent[2]}) * a.tangent[3], down) < -.99f)
        }
        CHECK(pair.size() == 6 && pair[0].tangent[3] == -pair[3].tangent[3] && std::abs(pair[0].tangent[0]) > .99f && pair[0].tangent[0] == -pair[3].tangent[0])
        const auto whole = corner("f 1/1/1 4/4/1 2/2/1\n"), two = corner("f 1/1/1 3/3/1 2/2/1\nf 1/1/1 4/4/1 3/3/1\n");
        fs::remove("cut.obj");
        CHECK(length(whole) > .9f && length(whole - two) < .001f)
    }
}
static void viewsAndLooks() {
    { // A Camera with a channel takes the view while it is on, and gives it back.
        Level l{.objects = {holder("Wide", {{"Camera", {{"angle", 70}}}}, {0, 5, -10}), holder("Room", {{"Camera", {{"angle", 40}, {"channel", 2}}}}, {3, 1, 0})}};
        l.objects[1].transform.rotation.y = -pi / 2; // Toward +X.
        auto [sim, parts] = Playing(l);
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
    { // A Camera without perspective, with the color of the horizon behind the level.
        Level l{.objects = {holder("Flat", {{"Camera", {{"flat", 14}}, "", "Car"}}, {0, 5, -10}), holder("Car", {}, {3, 0, 20})}};
        l.horizon = 0xff8000;
        auto [sim, parts] = Playing(l);
        const auto seen = parts.view(nullptr, 0, 0, 90);
        CHECK(seen && seen->ortho == 14 && seen->clear == 0xff8000ff && length(seen->target - Vec3{0, 5, 20}) < .001f && seen->farPlane == 1800)
        parts.set(0, "Camera", "far", 12000);
        CHECK(parts.view(nullptr, 0, 0, 90)->farPlane == 12000)
        CHECK(sightOf(l) == 1800)
        l.objects[0].components[0].values["far"] = 12000;
        CHECK(sightOf(l) == 12000)
    }
    { // A lamp in a 2D level: a wall to its right stops the light, and its own body does not.
        Level l = flatLevel(Plane::Side);
        l.objects = {thing("Torch", {1, 2, 0}, {.5f, .5f, 1}, Body::Fixed, {{"Lamp", {{"shadows", 1}, {"range", 20}}}}), thing("Wall", {6, 2, 0}, {2, 4, 1}, Body::Fixed)};
        auto [sim, parts] = Playing(l);
        auto found = parts.lamps(sim.matrices());
        CHECK(found.size() == 1 && found[0].stops.size() == 256)
        CHECK(std::abs(found[0].stops[128] - 4) < .02f && found[0].stops[0] > 1e8f && found[0].stops[192] > 1e8f && found[0].stops[64] > 1e8f)
        parts.set(0, "Lamp", "shadows", 0);
        CHECK(parts.lamps(sim.matrices())[0].stops.empty())
    }
    { // What the level file keeps of the look, the pitch and the wind.
        const char* file = "looks.level";
        Level l{.objects = {thing("Tree"), thing("Ground")}};
        l.objects[1].model = "@terrain";
        auto ground = std::make_shared<Terrain>(32, 64.f);
        ground->kinds = {{0, 3}, {0, 5}}, ground->kinds[1].sway = .25f;
        l.objects[1].terrain = ground;
        l.objects[0].sound = {"step.wav"}, l.objects[0].sound.vary = .1f;
        l.look.contrast = 1.2f, l.look.saturation = .5f, l.look.vignette = .3f, l.look.tint = {1, .9f, .8f}, l.look.shafts = 2, l.look.focus = 7.5f, l.look.adapt = .5f;
        l.look.grain = .2f, l.look.fringe = .3f, l.look.flare = .4f, l.look.ink = .5f, l.look.tones = 3, l.look.warmth = .25f, l.look.magenta = -.5f, l.look.shade = {.5f, .75f, 1}, l.look.shine = {1, .75f, .5f}, l.look.fogStart = 12, l.look.fogLight = 2, l.look.natural = 24, l.look.screen = .5f, l.look.rows = 240;
        l.save(file);
        const auto back = Level::load(file);
        CHECK(back.look == l.look && back.objects[0].sound.vary == .1f && back.objects[1].terrain->kinds == ground->kinds)
        l.look.contrast = -1;
        CHECK(rejects([&] { l.save(file); }) && Level::load(file).look.contrast == 1.2f)
        fs::remove(file);
    }
}
// A car with four wheels. Returns its number.
static size_t addCar(Level& l, Vec3 at, std::vector<Component> parts, float yaw = 0) {
    auto car = thing("Car", at, {1.8f, .6f, 4}, Body::Dynamic, std::move(parts));
    car.mass = 1200, car.transform.rotation.y = yaw;
    const auto made = add(l, car);
    for (float z : {.35f, -.35f})
        for (float x : {-.5f, .5f})
            add(l, thing("Wheel", {x, -.5f, z}, {.4f, 1.1f, .17f}), made);
    return made;
}
static void waterClothAndWheels() {
    { // A light box floats in the waves, a sinker with little lift goes down, and the surface is where the box floats.
        Level l{.objects = {thing("Lake", {0, -2, 0}, {40, 4, 40}, Body::None, {{"Water", {{"height", .5f}}}}), thing("Box", {3, 2, 1}, {1, 1, 1}, Body::Dynamic)}};
        auto [sim, parts] = Playing(l);
        CHECK(parts.running() == 1)
        frames(parts, 600);
        float low = 9, high = -9, off = 0;
        frames(parts, 600, [&] {
            const auto at = sim.position(1);
            low = std::min(low, at.y), high = std::max(high, at.y), off = std::max(off, std::abs(at.y - parts.water(at).value_or(99)));
        });
        std::cout << "floating box " << low << " to " << high << ", from the surface " << off << "\n";
        CHECK(low > -1 && high < 1 && high - low > .05f && off < .6f)
        CHECK(!parts.water({30, 0, 0}) && !parts.water({0, -5, 0}))
    }
    { // A current takes a box along. With a flow map it goes around a pillar, also when the water is turned and longer than wide.
        Level l{.objects = {thing("Stream", {0, -2, 0}, {24, 4, 48}, Body::None, {{"Water", {{"height", 0.f}, {"flow", 2.f}, {"turn", 90.f}}}}), thing("Box", {-.3f, 0, -16}, {.6f, .6f, .6f}, Body::Dynamic), thing("Pillar", {0, 0, 0}, {6, 10, 6}, Body::Fixed)}};
        l.objects[2].model = "@cylinder";
        auto& water = l.objects[0].components[0];
        auto ride = [&](int steps) {
            auto [sim, parts] = Playing(l);
            float near = 99;
            frames(parts, steps, [&] { near = std::min(near, length(flat(sim.position(1)))); });
            return std::pair{sim.position(1), near};
        };
        const auto [straight, none] = ride(180);
        CHECK(straight.x > 2 && std::abs(straight.z + 16) < .5f)
        water.values["turn"] = 0;
        CHECK(ride(1200).first.z < -2.5f) // It gets stuck at the pillar.
        const std::string file = "aqua-flow.png";
        std::cout << "flow map in " << milliseconds([&] { savePng(flowAround(l, 0, 0), file); }) << " ms\n";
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
            auto [sim, parts] = Playing(turned);
            frames(parts, 1200);
            std::cout << "in turned water to " << sim.position(1).x << " " << sim.position(1).z << ", its z goes along " << turned.matrices()[0].m[8] << "\n";
            CHECK(sim.position(1).x < -6)
        }
        auto closed = l;
        for (float side : {-1.f, 1.f})
            closed.objects.push_back(thing("Wall", {12 * side, 0, 0}, {2, 9, 60}, Body::Fixed)), closed.objects.push_back(thing("Wall", {0, 0, 24 * side}, {60, 9, 2}, Body::Fixed));
        { // A harbour, open to where the water comes from: it is still in there, and the water flows past it.
            auto harbour = l;
            for (auto [at, size] : {std::pair{Vec3{-4, 0, 14}, Vec3{1, 9, 10}}, {{4, 0, 14}, {1, 9, 10}}, {{0, 0, 19}, {9, 9, 1}}})
                harbour.objects.push_back(thing("Wall", at, size, Body::Fixed));
            savePng(flowAround(harbour, 0, 0), file);
            CHECK(length(flow(0, 16)) < .1f && flow(8, 14).z > 1.2f)
        }
        CHECK(rejects([&] { flowAround(closed, 0, 0); }) && rejects([&] { flowAround(l, 1, 0); }))
        fs::remove(file);
    }
    { // A cloth hangs from its top side, follows its object, lies on a ball, and lets rays through.
        Level l{.objects = {thing("Ball", {0, 1, 0}, {2, 2, 2}, Body::Fixed), thing("Sheet", {0, 3, 0}, {4, 4, 1}, Body::None, {{"Cloth", {{"wind", 0}, {"hangs", 2}}}}),
                            thing("Flag", {20, 5, 0}, {3, 2, 1}, Body::None, {{"Cloth", {{"wind", 12}, {"hangs", 1}}}})}};
        l.objects[0].model = "@sphere", l.objects[1].model = l.objects[2].model = "@square", l.objects[1].transform.rotation.x = pi / 2;
        auto [sim, parts] = Playing(l);
        CHECK(parts.running() == 2)
        frames(parts, 180);
        const auto shown = parts.meshes();
        CHECK(shown.size() == 2)
        float inside = 9, low = 9, blown = 0, wide = 0;
        for (auto& v : shown.at(1)) {
            CHECK(std::isfinite(v.pos.x + v.pos.y + v.pos.z + v.normal.x))
            inside = std::min(inside, length(v.pos - Vec3{0, 1, 0})), low = std::min(low, v.pos.y);
        }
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
        Level far_{.objects = {thing("House", {5, 2, 0}, {4, 4, 4}, Body::Fixed), thing("Cup", {0, 0, 0}, {.1f, .1f, .1f}, Body::Fixed), thing("Hidden", {0, 9, 0}, {4, 4, 4}, Body::Fixed)}};
        far_.objects[0].material.color = 0xff0000, far_.objects[2].visible = false;
        StandInParts shared; // Levels in more threads give the same as one alone.
        std::vector<std::future<StandIn>> others;
        for (int k = 0; k < 4; k++)
            others.push_back(std::async(std::launch::async, [&] { return standIn(far_, shared); }));
        const auto stand = standIn(far_, shared);
        for (auto& other : others)
            CHECK(other.get().mesh.size() == stand.mesh.size())
        Level lost = far_; // What cannot be read fails for each level that asks for it, and holds nobody up.
        lost.objects[0].model = "no such.obj";
        for (int k = 0; k < 2; k++)
            CHECK(rejects([&] { standIn(lost, shared); }))
        CHECK(graphicsLevels[2].graphics == GraphicsSettings{} && graphicsLevels[2].textures == normalTextures)
        for (auto& g : graphicsLevels)
            for (auto& o : graphicsOptions)
                CHECK(g.graphics.*o.value >= 0 && g.graphics.*o.value <= o.highest())
        CHECK(stand.mesh.size() == 36 && stand.colors.width == 1 && stand.colors.pixels[0] == 255 && stand.colors.pixels[1] == 0)
        for (auto& v : stand.mesh)
            CHECK(std::abs(v.pos.x - 5) <= 2.01f && std::abs(v.pos.y - 2) <= 2.01f)
    }
    { // A weight swings on a rope that bends: never higher than it began. A slack one lies on the floor.
        Level l{.objects = {thing("Beam", {0, 5, 0}, {.5f, .5f, .5f}, Body::Fixed), thing("Weight", {-3, 4, 0}, {.6f, .6f, .6f}, Body::Dynamic, {{"Cord", {{"bend", 1}, {"width", .06f}}}})}};
        l.objects[1].joints = {{.type = BodyJoint::Type::Rope, .to = 0, .rope = {3, 1, 0}}}, l.objects[1].model = "@sphere";
        auto [sim, parts] = Playing(l);
        CHECK(parts.running() == 1)
        float high = -9, longest = 0;
        frames(parts, 240, [&] {
            high = std::max(high, sim.pose(1).position.y);
            longest = std::max(longest, length(sim.pose(1).position - Vec3{0, 5, 0}));
        });
        std::cout << "weight highest " << high << ", farthest " << longest << "\n";
        CHECK(high < 4.05f && longest < 3.3f)
        l.objects[0].transform.position.y = 1, l.objects[1].model = "@box", l.objects[1].transform.position = {-3, .3f, 0}, l.objects[1].joints[0].rope = {3, .7f, 0};
        l.objects.push_back(flatFloor(20));
        auto [slack, more] = Playing(l);
        slack.impulse(1, {4, 0, 0});
        frames(more, 180);
        const auto shown = more.particles();
        CHECK(shown.size() == 1 && shown[0].all.size() == 24)
        const auto low = std::ranges::min(shown[0].all, {}, [](auto& p) { return p.position.y; }).position.y;
        const auto lying = std::ranges::count_if(shown[0].all, [](auto& p) { return p.position.y < .1f; });
        std::cout << "slack rope lowest " << low << ", pieces on the floor " << lying << ", weight at " << slack.pose(1).position.x << "\n";
        CHECK(low > -.01f && lying > 3)
    }
    { // A weight on a rope over a wall: the rope bends at the corner, and holds the weight beside the wall. A pull back makes it straight.
        Level l{.objects = {thing("Wall", {0, 2, 0}, {2, 4, 4}, Body::Fixed), thing("Weight", {1.5f, 4.5f, 0}, {.3f, .3f, .3f}, Body::Dynamic, {{"Cord", {{"bend", 2}}}})}};
        l.objects[1].joints = {{.type = BodyJoint::Type::Rope, .rope = {-5.5f, 0, 0}}};
        l.validate();
        auto [sim, parts] = Playing(l);
        frames(parts, 60 * 8);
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
        frames(parts, 90, [&] { sim.impulse(1, (Vec3{-.5f, 6, 0} - sim.velocity(1)) * l.objects[1].mass); });
        std::cout << "above the wall it has " << sim.joints().at(0).bends.size() << " corners\n";
        CHECK(sim.joints().at(0).bends.empty())
    }
    { // The corner moves. A lift under the rope takes it up from below and pulls the weight along the shelf, or off it when it goes high. When it is down again, the rope is straight.
        for (float high : {2.5f, 4.f}) {
            Level l{.objects = {thing("Lift", {0, 0, 0}, {1, 1, 4}, Body::Fixed, {{"Move", {{"y", high}, {"seconds", 4}, {"wait", 1}}}}), thing("Weight", {3, 2, 0}, {.3f, .3f, .3f}, Body::Dynamic, {{"Cord", {{"bend", 2}}}})}};
            l.objects[1].joints = {{.type = BodyJoint::Type::Rope, .rope = {-5, .5f, 0}}}, l.objects[1].friction = 2;
            l.objects.push_back(thing("Shelf", {3, 1.35f, 0}, {high > 3 ? 1.f : 4.f, 1, 1}, Body::Fixed));
            l.validate();
            auto [sim, parts] = Playing(l);
            const Vec3 held{-2, 2.5f, 0};
            size_t most = 0;
            float longest = 0, away = 0;
            bool saved = false;
            for (int i = 0; i < 60 * 9; i++) {
                parts.step(1 / 60.f);
                const auto rope = sim.joints().at(0);
                float path = 0;
                auto last = rope.on;
                for (auto& p : rope.bends)
                    path += length(p - last), last = p, away = std::max(away, std::abs(std::abs(p.x) - .5f) + std::abs(std::abs(p.y - sim.pose(0).position.y) - .5f));
                path += length(rope.other - last), longest = std::max(longest, path), most = std::max(most, rope.bends.size());
                if (i == 60 * 4) {
                    const auto kept = parts.memory({0, 1, 2}); // A saved game has the corners, with the thing that they are on.
                    Playing again(l, {}, &kept);
                    for (size_t k : {0, 1})
                        again.sim.pose(k, sim.pose(k));
                    frames(again.parts, 2);
                    const auto after = again.sim.joints().at(0);
                    std::cout << "rope from a saved game has " << after.bends.size() << " of " << rope.bends.size() << " corners\n";
                    saved = rope.bends.size() >= 2 && after.bends.size() == rope.bends.size() && length(after.bends[0] - rope.bends[0]) < .1f && length(again.sim.pose(1).position - sim.pose(1).position) < .1f;
                }
            }
            std::cout << "lift under a rope: " << most << " corners, " << longest << " m of " << length({5, .5f, 0}) << ", corners " << away << " m from the edge, at the end " << sim.joints().at(0).bends.size() << ", weight at " << sim.pose(1).position.x << ", " << sim.pose(1).position.y << "\n";
            CHECK(saved && most == (high > 3 ? 3 : 2) && longest < length({5, .5f, 0}) + .06f && away < .05f)
            CHECK(high > 3 || (sim.joints().at(0).bends.empty() && sim.pose(1).position.x < 2.9f && sim.pose(1).position.y > 1.9f))
            CHECK(length(sim.joints().at(0).other - held) < .01f)
        }
    }
    { // Two cars drive a round by themselves. The second one waits behind a wall that goes away, and nobody leaves the road.
        Level l{.objects = {flatFloor(800), thing("Ring")}};
        std::vector<Vec3> ring;
        for (int k = 0; k < 8; k++) {
            ring.push_back({40 * std::cos(float(k) * pi / 4), 0, 60 * std::sin(float(k) * pi / 4)});
            add(l, thing("Point", ring.back()), 1);
        }
        ring = pathThrough(ring, true, .5f);
        std::vector<size_t> cars;
        for (float z : {0.f, 12.f})
            cars.push_back(addCar(l, {40, 1.1f, z}, {{"Vehicle", {{"speed", 30}}}, {"Driver", {{"speed", 14}}, "", "Ring"}}));
        const size_t wall = add(l, thing("Wall", {35, 1, 32}, {14, 2, 1}, Body::Fixed));
        auto [sim, parts] = Playing(l);
        float off = 0, most = 0, turned[2]{};
        frames(parts, 60 * 6);
        const float near0 = length(flat(sim.pose(cars[1]).position - Vec3{35, 0, 32})), gap = length(flat(sim.pose(cars[0]).position - sim.pose(cars[1]).position));
        std::cout << "cars before a wall: " << near0 << " m from it, " << gap << " m between them, " << length(sim.pose(cars[1]).velocity) << " m/s\n";
        CHECK(length(sim.pose(cars[1]).velocity) < .5f && length(sim.pose(cars[0]).velocity) < .5f && near0 > 2 && near0 < 9 && gap > 4 && gap < 9)
        parts.show(wall, false);
        float before[2]{};
        for (int c : {0, 1})
            before[c] = std::atan2(sim.pose(cars[size_t(c)]).position.z / 60, sim.pose(cars[size_t(c)]).position.x / 40);
        frames(parts, 60 * 45, [&] {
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
            Level l{.objects = {flatFloor(800)}};
            for (auto& [name, a, b] : roads) {
                const auto road = add(l, thing(name));
                for (float f : {0.f, .5f, 1.f})
                    add(l, thing("Point", a + (b - a) * f), road);
            }
            std::vector<size_t> made;
            for (auto& [road, at, yaw, speed, pass] : cars)
                made.push_back(addCar(l, at + Vec3{0, 1.1f, 0}, {{"Vehicle", {{"speed", 30}}}, {"Driver", {{"speed", speed}, {"loop", 0}, {"side", 2}, {"overtake", pass}}, "", road}}, yaw));
            return std::pair{l, made};
        };
        const Vec3 from{0, 0, -200}, to{0, 0, 200};
        auto [l, cars] = scene({{"There", from, to}, {"Back", to, from}}, {{"There", {2, 0, -190}, 0, 5, 0}, {"There", {2, 0, -204}, 0, 14, 4}, {"Back", {-2, 0, -100}, pi, 12, 0}});
        auto [sim, parts] = Playing(l);
        float least = INFINITY, met = 0, passed = 0, most = 0, t = 0;
        frames(parts, 60 * 30, [&] {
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
        auto [cross, drive] = Playing(x);
        float near0 = INFINITY;
        frames(drive, 60 * 25, [&] {
            for (size_t i = 0; i < 4; i++)
                for (size_t k = 0; k < i; k++)
                    near0 = std::min(near0, length(cross.pose(four[i]).position - cross.pose(four[k]).position));
        });
        const float last[]{cross.pose(four[0]).position.z, cross.pose(four[1]).position.x, -cross.pose(four[2]).position.z, cross.pose(four[3]).position.x};
        std::cout << "crossing: nearest " << near0 << " m, then " << last[0] << " " << last[1] << " " << last[2] << " " << last[3] << "\n";
        CHECK(near0 > 3.2f && std::ranges::all_of(last, [](float v) { return v > 30; }))
    }
    { // The air presses a fast car down, so it turns more in the same bend. A slow one feels nothing.
        float across[2]{}, high[2]{}, slow[2]{};
        for (int k : {0, 1}) {
            Level l{.objects = {flatFloor(800)}};
            addCar(l, {0, 1.2f, -380}, {{"Vehicle", {{"speed", 45}, {"torque", 1500}, {"downforce", float(k) * 2}}}});
            auto [sim, parts] = Playing(l);
            auto drive = [&](float seconds, Vec3 way) { frames(parts, int(seconds * 60), [&] { parts.ride(1, {}, 0), parts.steer(way, {0, 0, 1}); }); };
            drive(2, {}), slow[k] = sim.pose(1).position.y;
            drive(10, {0, 0, 1}), high[k] = sim.pose(1).position.y;
            drive(2, {1, 0, .3f}), across[k] = sim.pose(1).position.x;
        }
        std::cout << "downforce: from " << high[0] << " to " << high[1] << " m high, and " << across[0] << " to " << across[1] << " m to the side\n";
        CHECK(slow[0] == slow[1] && high[1] < high[0] - .03f && across[1] > across[0] * 1.1f)
    }
    { // A car stands on its wheels, drives, steers, brakes and stays where it is.
        Level l{.objects = {flatFloor(800)}};
        addCar(l, {0, 1.2f, 0}, {{"Vehicle", {{"speed", 20}}}});
        auto [sim, parts] = Playing(l);
        CHECK(parts.running() == 1)
        auto drive = [&](float seconds, Vec3 way) {
            frames(parts, int(seconds * 60), [&] { parts.ride(1, {}, 0), parts.steer(way, {0, 0, 1}); });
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
        frames(parts, 120); // Without a driver.
        CHECK(length(sim.pose(1).velocity) < .1f && sim.pose(1).position.y < 1.2f)
        parts.remove(std::vector<size_t>{1, 2, 3, 4, 5});
        sim.step(1 / 60.f);
    }
}
static void rooms() {
    Level l;
    auto wall = [&](Vec3 at, Vec3 size, Color color) {
        l.objects.push_back(thing("Wall", at, size, Body::Fixed));
        l.objects.back().material.color = color;
    };
    l.objects.push_back(thing("Room", {0, 1.5f, 0}, {4, 3, 4}, Body::None, {{"RoomLight"}}));
    wall({0, -.5f, 0}, {6, 1, 6}, 0xffffffu), wall({0, 3.5f, 0}, {6, 1, 6}, 0xffffffu), wall({0, 1.5f, 2.5f}, {4, 3, 1}, 0xffffffu), wall({0, 1.5f, -2.5f}, {4, 3, 1}, 0xffffffu);
    wall({-2.5f, 1.5f, 0}, {1, 3, 6}, 0xff0000u), wall({2.5f, 1.5f, 0}, {1, 3, 6}, 0xffffffu);
    l.lights.clear(), l.sunlight = 0, l.ambient = 1;
    const auto sky = buildEnvironment("", {1, 1, 1}, {1, 1, 1}, {1, 1, 1});
    RoomFiles files;
    auto room = [&](Vec3 eye = {}) { return roomsOf(l, l.matrices(), eye).at(0); };
    auto light = [&](const auto& what) { return lightRoom(what, l, l.matrices(), l.lights, sky, files); };
    auto state = [&] { return roomState(room(), l, l.matrices(), l.lights); };
    const auto dark = light(room());
    CHECK(dark.size[0] == 4 && dark.size[1] == 3 && dark.points.size() == 4 * 3 * 4 * 12)
    CHECK(std::ranges::max(dark.points) < 1e-4f && std::ranges::max(dark.mirror) < 1e-4f)
    const auto closed = state();
    l.objects[2].visible = false; // No ceiling.
    CHECK(closed != state())
    const auto open = light(room());
    auto at = [&](const RoomLight& r, int x, int y, int z, int color, int k) { return r.points[size_t(((z * 3 + y) * 4 + x) * 12 + color * 4 + k)]; };
    CHECK(at(open, 1, 2, 1, 1, 0) > at(open, 1, 0, 1, 1, 0) && at(open, 1, 0, 1, 1, 0) > .1f && at(open, 1, 0, 1, 1, 2) > 0) // Brighter near the hole, and from above.
    CHECK(at(open, 0, 1, 1, 0, 0) > at(open, 0, 1, 1, 1, 0) * 1.05f) // Red by the red wall.
    // A white room around a white sky: what is between white walls gets as much as in the open, less what they take.
    for (float v : open.points)
        CHECK(std::isfinite(v) && std::abs(v) < 8)
    // A thin wall, not in the middle between two points: no light goes through it.
    l.objects[2].visible = true;
    wall({.3f, 1.5f, 0}, {.02f, 3, 4}, 0xffffffu), l.objects.back().body = Body::None;
    l.lights = {{.type = Light::Type::Point, .position = {-1, 1.5f, 0}, .intensity = 20, .range = 20}};
    const auto split = light(room());
    for (int i = 0; i < 48; i++)
        CHECK((split.points[size_t(i) * 12] > .1f) == (i % 4 < 2) && (i % 4 < 2 || split.points[size_t(i) * 12] < 1e-4f))
    l.lights.clear();
    // A closed box whose walls glow: with a reflectance of r, the light in it is 1 / (1 - r) times that of black walls.
    {
        Level box;
        box.objects.push_back(thing("Room", {0, 1.5f, 0}, {4, 3, 4}, Body::None, {{"RoomLight"}}));
        for (auto [at, size] : {std::pair{Vec3{0, -.5f, 0}, Vec3{6, 1, 6}}, {{0, 3.5f, 0}, {6, 1, 6}}, {{0, 1.5f, 2.5f}, {6, 3, 1}}, {{0, 1.5f, -2.5f}, {6, 3, 1}}, {{-2.5f, 1.5f, 0}, {1, 3, 6}}, {{2.5f, 1.5f, 0}, {1, 3, 6}}})
            box.objects.push_back(thing("Wall", at, size, Body::Fixed)), box.objects.back().material.emissive = {1, 1, 1};
        box.lights.clear(), box.sunlight = 0;
        auto glow = [&](float r) {
            for (size_t i = 1; i < box.objects.size(); i++)
                box.objects[i].material.color = {r, r, r}, box.objects[i].material.metallic = 0;
            return lightRoom(roomsOf(box, box.matrices(), {}).at(0), box, box.matrices(), box.lights, sky, files).points[0];
        };
        const float black = glow(0), grey = glow(.6f);
        std::cout << "grey walls make it " << grey / black << " times brighter\n";
        CHECK(std::abs(grey / black - 2.5f) < .05f) // With four bounces it was 2.18.
    }
    // Outdoors: the box goes along with the eye in steps, and a red wall in the sun lights the ground beside it.
    l.objects.clear(), l.sunlight = 3, l.sun = {1, 1, 0};
    l.objects.push_back(thing("Outdoors", {}, {48, 16, 48}, Body::None, {{"RoomLight", {{"outdoors", 1}, {"spacing", 4}}}}));
    wall({0, -.5f, 0}, {400, 1, 400}, 0x808080u), wall({-11, 5, 0}, {1, 10, 40}, 0xff0000u);
    const auto here = room({1, 0, 1}), there = room({200, 0, 1});
    CHECK(here.outdoors && !here.mirror && length(here.low - room({-1, 1, -1}).low) == 0 && near(here.low, {-24, -8, -24}, 1e-3f) && there.low.x > 170)
    RoomLight street, field;
    const double spent = milliseconds([&] { street = light(here), field = light(there); });
    std::cout << "outdoors in " << spent / 2 << " ms\n";
    auto redness = [&](const RoomLight& r, int x) { // Just over the ground.
        const size_t i = size_t(((r.size[2] / 2) * r.size[1] + r.size[1] / 2) * r.size[0] + x) * 12;
        return r.points[i] / r.points[i + 4];
    };
    CHECK(street.size[0] == 12 && redness(street, 4) > 1.3f && redness(street, 11) < 1.15f && std::abs(redness(field, 4) - 1) < .02f)
}
// Plants of a terrain hold back a part of the sky, and a roof all of it. Only sky light, and a crown of leaves is no wall.
static void leafShade() {
    Level l;
    l.lights.clear(), l.sunlight = 0, l.ambient = 1;
    auto field = std::make_shared<Terrain>(32, 64.f);
    l.objects = {thing("Ground"), thing("Tree", {100, 0, 100}), thing("Crown", {100, 3, 100}, {4, 2, 4})}; // The tree that is copied stands far away.
    l.objects[0].model = "@terrain", l.objects[1].model = "@cylinder", l.objects[1].transform.scale = {.3f, 3, .3f}, l.objects[2].model = "@sphere", l.objects[2].parent = 1;
    l.objects[2].transform = {{0, .7f, 0}, {}, {13, .7f, 13}};
    l.objects[1].visible = false;
    field->kinds = {{.object = 1}};
    const auto sky = buildEnvironment("", {1, 1, 1}, {1, 1, 1}, {0, 0, 0});
    RoomFiles files;
    const Room box{0, {-12, 0, -12}, {12, 8, 12}, 2, false, 1, true};
    auto grow = [&](std::vector<Terrain::Plant> plants) {
        field = std::make_shared<Terrain>(*field), field->plants = std::move(plants), l.objects[0].terrain = field;
    };
    auto light = [&](size_t limit = Terrain::mostPlants) { return lightRoom(box, l, l.matrices(), l.lights, sky, files, limit); };
    auto state = [&](size_t limit = Terrain::mostPlants) { return roomState(box, l, l.matrices(), l.lights, limit); };
    auto up = [](const RoomLight& r, int x, int z) { // On ground that lies flat, 1 m up.
        auto* p = &r.points[size_t(z * r.size[1] * r.size[0] + x) * 12 + 4];
        return p[0] + p[2];
    };
    grow({});
    const auto bare = light();
    const auto bareState = state();
    const float open = up(bare, 5, 5);
    grow({{-1, -1, 0, 1, 0}});
    const auto tree = light();
    const auto treeState = state();
    CHECK(tree.walls == bare.walls && tree.sees == bare.sees) // Leaves are no wall between two points of the light.
    CHECK(up(tree, 5, 5) < .75f * open && up(tree, 5, 5) > .02f * open && up(tree, 11, 11) > .93f * up(bare, 11, 11))
    CHECK(light().points == tree.points && light(0).points == bare.points && state(0) != treeState && bareState != treeState)
    // The limit counts in the order that they are saved in.
    grow({{-1, -1, 0, 1, 0}, {1, 1, 0, 1, 0}});
    CHECK(light(1).points == tree.points && state(1) != state(2))
    // Fewer leaves let more light through.
    grow({{-1, -1, 0, 1, 0}}), l.objects[2].cast = false;
    const float trunk = up(light(), 5, 5);
    CHECK(trunk > up(tree, 5, 5) * 1.2f && trunk < open && state() != treeState)
    l.objects[2].cast = true;
    CHECK(state() == treeState)
    l.objects[2].transform.scale = {4, .7f, 4}; // A smaller crown on the hidden, far tree.
    CHECK(state() != treeState && up(light(), 5, 5) > up(tree, 5, 5))
    l.objects[2].transform.scale = {13, .7f, 13};
    // A plant far away changes nothing, and one that goes brings the light back.
    grow({{-1, -1, 0, 1, 0}, {31, 31, 0, .1f, 0}});
    const auto far_ = state();
    grow({});
    CHECK(light().points == bare.points && state() == bareState && far_ != bareState)
    l.objects.push_back(thing("Roof", {0, 5, 0}, {16, .4f, 16}));
    const auto roof = light();
    std::cout << "sky on the ground: open " << open << ", trunk " << trunk << ", tree " << up(tree, 5, 5) << ", roof " << up(roof, 5, 5) << "\n";
    CHECK(up(roof, 5, 5) < up(tree, 5, 5) && up(roof, 5, 5) < .5f * open)
    l.objects.pop_back();
    // In the sun, leaves throw on their color.
    l.sunlight = 3, l.sun = {0, 1, 0}, l.objects[2].material.color = {0, 1, 0}, l.objects[2].material.metallic = 0, l.ambient = 0;
    grow({{-1, -1, 0, 1, 0}});
    const auto green = light();
    auto* p = &green.points[size_t((5 * green.size[1] + 2) * green.size[0] + 7) * 12];
    CHECK(p[4] > p[0] * 1.05f)
    // The box that a level can have without an object goes along with the eye, after those that somebody made.
    l.look.natural = 40;
    l.objects.push_back(thing("Room", {0, 1.5f, 0}, {4, 3, 4}, Body::None, {{"RoomLight"}}));
    auto rooms = roomsOf(l, l.matrices(), {1, 2, 1}, Vec3{200, 2, 0});
    CHECK(rooms.size() == 2 && rooms[0].object == 3 && rooms[1].object == naturalRoom && rooms[1].outdoors && near((rooms[1].low + rooms[1].high) * .5f, {200, 2, 0}, 8))
    for (int i = 0; i < 6; i++)
        l.objects.push_back(l.objects.back());
    CHECK(roomsOf(l, l.matrices(), {}).size() == mostRooms + 1 && roomsOf(l, l.matrices(), {}).back().object == naturalRoom)
    l.objects.back().components[0].values["outdoors"] = 1;
    CHECK(std::ranges::none_of(roomsOf(l, l.matrices(), {}), [](auto& r) { return r.object == naturalRoom; }))
    // In that box, a small sign lights a wall 14 m away the same all along it, and a crate is no wall between two points.
    Level night;
    night.lights.clear(), night.sunlight = 0, night.look.natural = 32;
    const auto dark = buildEnvironment("", {0, 0, 0}, {0, 0, 0}, {0, 0, 0});
    night.objects.push_back(thing("Sign", {-7, 1.5f, 0}, {.1f, 1, 1})), night.objects.back().material.emissive = {8, 8, 8};
    night.objects.push_back(thing("Crate", {1, 1, 9}, {1.2f, 1.2f, 1.2f}));
    const auto box_ = roomsOf(night, night.matrices(), {}).at(0);
    const auto lit = lightRoom(box_, night, night.matrices(), night.lights, dark, files);
    CHECK(std::ranges::all_of(lit.walls, [](float w) { return w == 1; }))
    auto facing = [&](int z) { // 7 m before the sign.
        const Vec3 cell = {(box_.high.x - box_.low.x) / float(lit.size[0]), (box_.high.y - box_.low.y) / float(lit.size[1]), 0};
        const int x = int((7 - box_.low.x) / cell.x), y = int((1.5f - box_.low.y) / cell.y);
        auto* p = &lit.points[size_t((z * lit.size[1] + y) * lit.size[0] + x) * 12];
        return p[0] - p[1]; // On a wall that looks to -X.
    };
    const int middle = lit.size[2] / 2;
    std::cout << "a sign at 14 m: " << facing(middle - 1) << " " << facing(middle) << " " << facing(middle + 1) << "\n";
    CHECK(facing(middle) > .02f && facing(middle) < .08f && std::abs(facing(middle - 1) / facing(middle) - 1) < .15f && std::abs(facing(middle + 1) / facing(middle) - 1) < .15f)
}
static void limbs(const fs::path& assets) {
    const auto file = (assets / "walker.glb").string();
    const auto rig = Rig::load(file);
    auto node = [&](const char* name) { return size_t(std::ranges::find(rig->names, name) - rig->names.begin()); };
    auto place = [](const Matrix& m) { return row(m, 3); };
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
        Level l{.objects = importGltf(file)};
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
        l.objects.push_back(flatFloor(20)), l.objects.push_back(thing("Step", {.5f, .1f, 0}, {1, .2f, 2}, Body::Fixed));
        auto stand = [&] {
            auto [physics, parts] = Playing(l);
            frames(parts, 90);
            auto out = bones(parts);
            return std::array{place(out[node("l_foot")]), place(out[node("r_foot")]), place(out[node("hips")]), unit(row(out[node("l_foot")], 1))};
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
        l.objects.push_back(flatFloor(40));
        auto angle = [&](Vec3 at) {
            auto [physics, parts] = Playing(l);
            Character who(physics, at);
            frames(parts, 120, &who);
            const auto now = bones(parts)[node("head")], rest = rig->solve()[node("head")];
            Vec3 ahead{};
            for (int k : {0, 1, 2}) // The figure looks along -Z of its own space.
                ahead += unit(row(now, k)) * -unit(row(rest, k)).z;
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
        const auto root = freshFolder("hero-test");
        const auto copy = (root / "hero.glb").string(), moved = (root / "moved.glb").string();
        fs::copy_file(file, copy);
        CHECK(borrowClips(copy, file) == 4 && borrowClips(copy, file) == 4)
        const auto more = Rig::load(copy);
        CHECK(more->clips.size() == 8 && more->find("walk_2"))
        const auto a = more->solve({{{"walk", 1, 0, true, .4f, 1}}}), b = more->solve({{{"walk_2", 1, 0, true, .4f, 1}}});
        CHECK(length(place(a[node("l_foot")]) - place(b[node("l_foot")])) < .001f)
        packLevel({.objects = importGltf(copy)}, root / "game");
        CHECK(Rig::load(Level::load(root / "game/game.level").objects.back().model)->clips.size() == 8) // A game has them too.
        moveAsset(copy, moved);
        releaseImports();
        CHECK(Rig::load(moved)->clips.size() == 8 && !fs::exists(Rig::borrowedFile(copy)))
        fs::remove_all(root);
        { // Motion capture. Left leg: 40 degrees about X, then 30 about Z. The hips are 90 high, go 45 and start far away. solve() mirrors Z.
            std::ofstream("one step.bvh") << R"(HIERARCHY
ROOT Hips
{
  OFFSET 0 0 0
  CHANNELS 6 Xposition Yposition Zposition Zrotation Xrotation Yrotation
  JOINT Chest
  {
    OFFSET 0 20 0
    CHANNELS 3 Zrotation Xrotation Yrotation
    End Site
    {
      OFFSET 0 30 0
    }
  }
  JOINT LeftHip
  {
    OFFSET 10 0 0
    CHANNELS 3 Zrotation Xrotation Yrotation
    JOINT LeftKnee
    {
      OFFSET 0 -45 0
      CHANNELS 3 Zrotation Xrotation Yrotation
      JOINT LeftAnkle
      {
        OFFSET 0 -40 0
        CHANNELS 3 Zrotation Xrotation Yrotation
        End Site
        {
          OFFSET 0 -5 10
        }
      }
    }
  }
}
MOTION
Frames: 2
Frame Time: .5
500 90 300 0 0 0 0 0 0 0 0 0 0 0 0 0 0 0
500 90 345 0 0 0 0 0 0 30 40 0 0 0 0 0 0 0
)";
            const auto pose = [&] {
                auto r = *rig;
                r.clips = rig->borrow(*Rig::load("one step.bvh"));
                CHECK(r.clips.size() == 1 && r.clips[0].name == "one_step" && r.clips[0].length == .5f)
                return std::pair{r.solve({{{"one_step", 1, 0, false, 0, 1}}}), r.solve({{{"one_step", 1, 0, false, .5f, 1}}})};
            }();
            const auto leg = unit(place(pose.second[node("l_shin")]) - place(pose.second[node("l_thigh")])), went = place(pose.second[node("hips")]) - place(pose.first[node("hips")]);
            const float high = place(rig->solve()[node("hips")]).y, c = std::cos(40 * pi / 180), s = std::sin(40 * pi / 180);
            std::cout << "Motion capture: the leg points to " << leg.x << " " << leg.y << " " << leg.z << ", the hips went " << went.x << " " << went.y << " " << went.z << " and are " << high << " high\n";
            CHECK(length(leg - Vec3{c * .5f, -c * std::cos(pi / 6), s}) < .01f && length(went + Vec3{0, 0, high / 2}) < .01f)
            CHECK(std::abs(place(pose.first[node("hips")]).y - high) < .01f && std::abs(place(pose.first[node("hips")]).x) < .01f)
            std::ofstream("one step.bvh") << "HIERARCHY ROOT My Hips { OFFSET 0 0 0 CHANNELS 3 Zrotation Xrotation Yrotation } MOTION Frames: 1 Frame Time: .1 0 0 0";
            releaseImports();
            CHECK(Rig::load("one step.bvh")->names == std::vector<std::string>{"My Hips"})
            std::ofstream("one step.bvh") << "HIERARCHY ROOT Hips\n{ OFFSET 0 0 0 CHANNELS 3 Zrotation Xrotation Yrotation } MOTION Frames: 9000000 Frame Time: .1 0 0 0";
            releaseImports();
            CHECK(rejects([] { Rig::load("one step.bvh"); }))
            fs::remove("one step.bvh");
        }
        Rig stranger;
        stranger.names = {"a"}, stranger.rest.resize(1), stranger.parents = {-1}, stranger.order = {0};
        CHECK(rejects([&] { stranger.borrow(*rig); }))
    }
    { // A foot goes to an object like a hand, and what swings comes behind and then hangs as before.
        auto l = person({{"HandReach", {{"distance", 5}, {"fade", 0}}, "", "Cup, l_foot"}}, 0);
        const auto rest = place(rig->solve()[node("l_foot")]);
        const auto cup = add(l, thing("Cup", rest + Vec3{.1f, .3f, .2f}, {.1f, .1f, .1f}));
        auto [physics, parts] = Playing(l);
        parts.step(1 / 60.f);
        const float off = length(place(bones(parts)[node("l_foot")]) - parts.position(cup));
        auto [other, swings] = Playing(person({{"SpringBone", {{"gravity", 0}}, "", "l_arm"}}, 0));
        auto lag = [&] { // Of the arm, seen from the character.
            const auto& motion = swings.motions().begin()->second;
            const auto now = rig->solve(motion), free = rig->solve({motion.layers});
            return length(place(now[node("l_fore")]) - place(free[node("l_fore")]));
        };
        frames(swings, 30);
        const float still = lag();
        for (int i = 1; i <= 10; i++)
            swings.move(0, {float(i) * .1f, 0, 0}, {}), swings.step(1 / 60.f);
        const float moving = lag();
        frames(swings, 240);
        std::cout << "The limb is " << off << " m from the object. What swings is " << still << ", " << moving << " and " << lag() << " m off\n";
        CHECK(off < .01f && still < .01f && moving > .05f && lag() < .01f)
        // An arm that hangs loose, while the figure hurries to one side and the other: it stays out of the body, and in its limit.
        auto hurry = [&](float body, float limit) {
            auto [solid, loose] = Playing(person({{"SpringBone", {{"gravity", 0}, {"stiffness", 1}, {"body", body}, {"limit", limit}}, "", "l_arm"}}, 0));
            float near_ = 1e9f, most = 0;
            for (float way : {1.f, -1.f}) {
                loose.move(0, {}, {}), frames(loose, 240);
                for (int i = 1; i <= 40; i++) {
                    loose.move(0, {way * float(i) * .08f, 0, 0}, {}), loose.step(1 / 60.f);
                    const auto& motion = loose.motions().begin()->second;
                    const auto now = rig->solve(motion), free = rig->solve({motion.layers});
                    const Vec3 at = place(now[node("l_fore")]), low = place(now[node("spine")]), high = place(now[node("head")]);
                    near_ = std::min(near_, length(at - low - (high - low) * std::clamp(dot(at - low, high - low) / dot(high - low, high - low), 0.f, 1.f)));
                    most = std::max(most, std::acos(std::clamp(dot(unit(at - place(now[node("l_arm")])), unit(place(free[node("l_fore")]) - place(free[node("l_arm")]))), -1.f, 1.f)) * 180 / pi);
                }
            }
            return std::pair{near_, most};
        };
        const auto through = hurry(0, 0), outside = hurry(1, 0), held = hurry(1, 20);
        std::cout << "The elbow comes " << through.first << " m near the spine, with the body " << outside.first << ". It turns " << through.second << ", with a limit " << held.second << " degrees\n";
        CHECK(outside.first > through.first + .03f && through.second > 30 && held.second < 20.1f)
    }
    { // Two rounds of the clip that goes 1.2 m forward.
        auto l = person({{"RootMotion"}}, 3);
        l.objects[0].transform.rotation.y = pi / 2;
        auto [physics, parts] = Playing(l);
        frames(parts, 150);
        const auto at = parts.position(0);
        const auto hips = place(bones(parts)[node("hips")]);
        std::cout << "The clip moved it " << length(at) << " m\n";
        CHECK(parts.running() == 2 && std::abs(length(at) - 3) < .02f && std::abs(at.z) < .02f && std::abs(hips.x - at.x) < .02f && std::abs(hips.z - at.z) < .02f)
    }
    { // A ball breaks a crate, but only when it is fast enough.
        for (bool round : {false, true})
            for (float height : {.3f, 6.f}) {
                Level l{.objects = {flatFloor(40), thing("Crate", {0, .5f, 0}, round ? Vec3{1.25f, 1.25f, 1.25f} : Vec3{2, 1, 1}, Body::Fixed, {{"Shatter", {{"seconds", 3}}}}), ballOf({0, 1.3f + height, 0}, .5f)}};
                l.objects[1].model = round ? "@sphere" : "@box", l.objects[2].mass = 20;
                auto [physics, parts] = Playing(l);
                std::optional<float> first;
                for (int i = 0; i < 180; i++) {
                    parts.step(1 / 60.f);
                    if (auto now = parts.meshes(); !first && now.contains(1))
                        first = std::abs(volume(now.at(1)));
                }
                CHECK(parts.running() == 1 && first.has_value() == (height > 1))
                if (!first)
                    continue;
                const auto mesh = parts.meshes().at(1);
                const auto [least, most] = std::ranges::minmax(mesh, {}, [](auto& v) { return v.pos.y; });
                std::cout << l.objects[1].model << " in pieces has " << *first << " m3, and lies from " << least.pos.y << " to " << most.pos.y << "\n";
                CHECK(round ? *first > .9f && *first < 1.25f : std::abs(*first - 2) < .02f)
                CHECK(least.pos.y > -.06f && most.pos.y < 1.1f && std::abs(std::abs(volume(mesh)) - *first) < .03f)
                frames(parts, 120);
                CHECK(!parts.meshes().contains(1) && parts.hidden().contains(1))
            }
    }
    { // Pieces that fall far break again. Nothing of them is lost.
        auto fallen = [](float again) {
            auto [physics, parts] = Playing({.objects = {flatFloor(40), thing("Crate", {0, 6, 0}, {2, 1, 1}, Body::Fixed, {{"Shatter", {{"pieces", 6}, {"channel", 1}, {"seconds", 0}, {"again", again}}}})}});
            parts.send(1, true);
            frames(parts, 180);
            const auto mesh = parts.meshes().at(1);
            return std::pair{mesh.size(), std::abs(volume(mesh))};
        };
        const auto [few, whole] = fallen(0);
        const auto [many, same] = fallen(1);
        std::cout << "corners of pieces that break once/again " << few << " " << many << ", m3 " << whole << " " << same << "\n";
        CHECK(many > few * 3 / 2 && std::abs(whole - 2) < .02f && std::abs(same - whole) < .02f)
    }
    { // A pot: thin walls, and what is in it falls out.
        auto [physics, parts] = Playing({.objects = {flatFloor(40), thing("Pot", {0, .5f, 0}, {1, 1, 1}, Body::Fixed, {{"Shatter", {{"pieces", 16}, {"channel", 1}, {"seconds", 0}, {"hollow", .1f}, {"again", 1}}}})}});
        parts.send(1, true);
        parts.step(1 / 60.f);
        const float thin = std::abs(volume(parts.meshes().at(1)));
        frames(parts, 180);
        const auto mesh = parts.meshes().at(1);
        const float all = std::abs(volume(mesh));
        const float top = std::ranges::max(mesh, {}, [](auto& v) { return v.pos.y; }).pos.y;
        std::cout << "a pot has " << thin << " m3 of walls, then " << all << ", and lies up to " << top << " m\n";
        CHECK(std::abs(thin - (1 - .512f)) < .03f && std::abs(all - thin) < .01f && top < 1)
    }
}
struct Listener : Playing { // A level that one hears.
    Sounds sounds;
    std::vector<Matrix> places;
    explicit Listener(const Level& l) : Playing(l), sounds(l, false), places(sim.matrices()) {}
    std::vector<float> run(int count, int calls = 1) { // Left and right in turn. A call has this many of both.
        std::vector<float> all, out;
        for (int i = 0; i < calls; i++) {
            parts.step(1 / 60.f), sounds.update(parts, places, {.eye = {}, .target = {0, 0, 1}});
            out.assign(size_t(count) * 2, 0), sounds.mix(out.data(), count);
            all.insert(all.end(), out.begin(), out.end());
        }
        return all;
    }
};
static float loudest(const std::vector<float>& wave) {
    float most = 0;
    for (float x : wave)
        most = std::max(most, std::abs(x));
    return most;
}
static void voices(const std::string& assets) {
    const std::string file = "tone.wav";
    std::vector<short> tone(44100);
    for (size_t k = 0; k < tone.size(); k++)
        tone[k] = short(12000 * std::sin(double(k) * 2 * pi * 441 / 44100));
    write(file, sounds::wav(tone));
    Level l{.objects = {holder("Car", {{"Doppler"}}, {0, 0, 50}), thing("Music"), holder("Person", {{"Speech"}, {"Lips"}})}};
    l.objects[0].sound = {file, SoundSource::Start::Play, true, 1, 1, 200};
    l.objects[1].sound = {file, SoundSource::Start::Script, true, 1, 1, 0};
    l.objects[2].sound = {file, SoundSource::Start::Script, false, 1, 1, 200};
    Listener w(l);
    auto& parts = w.parts;
    auto run = [&](int steps, float speed) { // Rounds of the tone in a second, and how loud it is.
        size_t rounds = 0, all = 0;
        float before = 0, most = 0;
        for (int i = 0; i < steps; i++) {
            w.places[0].m[14] += speed / 60;
            const auto out = w.run(735);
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
    parts.play(2, 1), w.places[2].m[12] = 199; // Too far away to hear.
    const float under = run(50, 0).second;
    const float voice = parts.voice(2);
    run(60, 0);
    const float again = run(60, 0).second;
    std::cout << "Music " << alone << ", while someone speaks " << under << ", and then " << again << ". The voice is " << voice << "\n";
    CHECK(alone > .3f && std::abs(under / alone - .3f) < .03f && std::abs(again - alone) < .01f && std::abs(voice - .26f) < .03f && parts.voice(2) == 0)
    { // A group makes the music softer with a channel, and with a number that a Slider can change. Not what is beside it.
        Level g{.objects = {holder("All", {{"SoundGroup", {{"volume", .5f}, {"channel", 2}, {"seconds", 0}}, "", "loud.music"}}), holder("Inner", {{"SoundGroup", {{"dull", 1}, {"seconds", 0}}}}), thing("Music"),
                     thing("Beside")}};
        g.objects[2].sound = g.objects[3].sound = {file, SoundSource::Start::Script, true, 1, 1, 0};
        auto loud = [&](size_t which, bool channel, float kept, int parent) {
            g.objects[2].parent = parent;
            Listener w(g);
            w.parts.keep("loud.music", kept), w.parts.play(which);
            if (channel)
                w.parts.send(2, true);
            w.run(735, 10);
            return loudest(w.run(735, 10));
        };
        const float all = loud(2, false, 1, 0), half = loud(2, true, 1, 0), less = loud(2, true, .5f, 0), beside = loud(3, true, .5f, 0);
        g.objects[1].parent = 0;
        const float dull = loud(2, false, 1, 1);
        std::cout << "Group: " << all << ", with its channel " << half << ", and half of that " << less << ". Beside " << beside << ", dull " << dull << "\n";
        CHECK(all > .3f && std::abs(half / all - .5f) < .02f && std::abs(less / all - .25f) < .02f && std::abs(beside - all) < .01f && dull < all * .9f && dull > all * .5f)
    }
    { // The mouth finds its shape, opens with the voice and closes after it.
        Level face{.objects = importGltf(assets + "/face.glb")};
        face.objects[0].components = {{"Lips"}};
        auto [still, talks] = Playing(face);
        auto mouth = [&](float loud) {
            talks.voice(0, loud);
            frames(talks, 60);
            auto it = talks.motions().find(0);
            return it == talks.motions().end() || !it->second.shapes.contains("open") ? 0.f : it->second.shapes.at("open").value;
        };
        CHECK(std::abs(mouth(.1f) - .5f) < .01f && mouth(1) > .99f && mouth(0) == 0)
    }
    fs::remove(file);
}
static void recorder(const std::string& assets) {
    Level l{.objects = {flatFloor(60), thing("Plate", {0, .1f, 0}, {4, .2f, 4}, Body::Fixed, {{"Switch", {{"channel", 3}}}}),
                 thing("Lift", {8, 1, 0}, {2, .2f, 2}, Body::Fixed, {{"Move", {{"y", 3}, {"seconds", 1.5f}, {"wait", .2f}}}}), thing("Glass", {0, 1.2f, 3}, {2, .2f, 2}, Body::Fixed, {{"Vanish", {{"delay", .5f}, {"back", 4}}}}),
                 thing("Child", {0, 1, 0}, {.5f, .5f, .5f})}};
    l.objects[4].parent = 2;
    const auto hero = size_t(appendObjects(l, importGltf(assets + "/walker.glb")));
    l.objects[hero].components = {{"Animate", {{"other", 1}, {"channel", 3}}}};
    for (int i = 0; i < 60; i++)
        l.objects.push_back(thing("Box", {float(i % 6) - 2.5f, 3 + float(i / 6) * 1.1f, float(i % 5) - 1.f}, {.6f, .6f, .6f}, Body::Dynamic));
    struct Play : Playing {
        using Playing::Playing;
        void step(int i) {
            parts.step(1 / 60.f);
            if (i == 200)
                parts.keep("coins", 5), info("test", "A line of step 201");
            if (i > 1000 && i < 1100)
                parts.keep("clock", float(i));
        }
    } seen(l), alone(l);
    Recorder past;
    const Camera eye{};
    std::vector<std::vector<Matrix>> truth;
    std::vector<std::set<size_t>> hidden;
    std::vector<float> clip;
    past.add(seen.parts, eye);
    for (int i = 0; i <= 1800; i++) { // Step i + 1 of the recorder.
        truth.push_back(seen.sim.matrices()), hidden.push_back(seen.parts.hidden());
        auto& motions = seen.parts.motions();
        clip.push_back(motions.contains(hero) ? motions.at(hero).layers.back().time : -1);
        if (i == 1800)
            break;
        seen.step(i), alone.step(i), past.add(seen.parts, eye);
        if (i % 97 == 0 && i > 300) // One looks back in between. The game does not see it.
            past.at(size_t(i) / 2);
    }
    CHECK(past.first() == 0 && past.last() == 1800)
    float worst = 0;
    for (size_t at : {0, 1, 60, 119, 120, 121, 500, 777, 1441, 1800}) {
        const auto then = past.at(at);
        CHECK(then.poses.size() == truth[at].size() && then.hidden == hidden[at])
        for (size_t i = 0; i < then.poses.size(); i++)
            for (int k = 0; k < 16; k++)
                worst = std::max(worst, std::abs(then.poses[i].m[k] - truth[at][i].m[k]));
        CHECK(at == 0 || then.motions.at(hero).layers.back().time == clip[at])
        CHECK((then.kept.contains("coins") ? then.kept.at("coins") : 0) == (at > 200 ? 5 : 0))
    }
    CHECK(worst < .001f && rejects([&] { past.at(1801); }))
    const auto a = seen.sim.matrices(), b = alone.sim.matrices();
    CHECK(std::memcmp(a.data(), b.data(), a.size() * sizeof(Matrix)) == 0) // As without looking back.
    size_t kinds[Recorder::Event::Count]{}, clocks = 0, line = 0;
    std::optional<Recorder::Event> on, gone, other;
    for (auto& e : past.events()) {
        kinds[e.kind]++, clocks += e.text == "clock", line += e.text == "A line of step 201" ? e.step : 0;
        if (e.kind == Recorder::Event::Channel && !on)
            on = e;
        if (e.kind == Recorder::Event::Shown && !gone)
            gone = e;
        if (e.kind == Recorder::Event::Clip && e.object == hero && on)
            other = e;
    }
    CHECK(on && on->value == 3 && on->object == 1 && past.at(on->step).channels.contains(3) && !past.at(on->step - 1).channels.contains(3))
    CHECK(gone && gone->object == 3 && gone->other == 3 && gone->value == 0 && past.at(gone->step).hidden.contains(3) && !past.at(gone->step - 1).hidden.contains(3))
    CHECK(other && other->step >= on->step && kinds[Recorder::Event::Touch] > 60 && clocks == 4 && line == 2 * 201) // Both games write it.
    std::cout << "30 s of 60 falling boxes, a lift and a character: " << past.bytes() / 1024 << " KB, " << past.events().size() << " events\n";
    { // A thousand things that move, and a limit of memory.
        Level big{.objects = {flatFloor(200)}};
        for (int i = 0; i < 1000; i++)
            big.objects.push_back(holder("Lift", {{"Move", {{"y", 3}, {"seconds", 5}, {"wait", 0}}}}, {float(i % 32) * 3 - 48, 5, float(i / 32) * 3 - 48}));
        Play p(big);
        Recorder some(16 << 20);
        double all = 0;
        for (int i = 0; i < 600; i++)
            p.step(i), all += milliseconds([&] { some.add(p.parts, eye); });
        std::cout << "1,000 things that move: " << all / 600 << " ms for each step. In 16 MB fit the last " << some.last() - some.first() + 1 << " steps\n";
        CHECK(all / 600 < 1 && some.bytes() <= 16 << 20 && some.first() > 0 && some.last() == 599)
        CHECK(some.at(some.first()).poses.size() == 1001 && rejects([&] { some.at(some.first() - 1); }))
        CHECK(std::ranges::all_of(some.events(), [&](auto& e) { return e.step >= some.first(); }))
    }
}
static void mixer() {
    constexpr int rate = 44100;
    auto file = [](const std::string& name, int count, auto value) { // Stereo, so that no step changes a sample.
        std::vector<short> wave;
        for (int i = 0; i < count; i++)
            wave.insert(wave.end(), 2, value(i));
        auto bytes = sounds::wav(wave); // For one channel. For two, its header has twice the bytes in a second and in a step.
        bytes.replace(22, 2, bytesOf<uint16_t>({2})).replace(28, 4, bytesOf<uint32_t>({rate * 4})).replace(32, 2, bytesOf<uint16_t>({4}));
        write("mixer " + name + ".wav", bytes);
        return "mixer " + name + ".wav";
    };
    constexpr int two = rate * 2;                                                            // Seconds. 120 beats in a minute, 4 in a bar.
    const auto click = file("click", two, [](int i) { return short(i ? 0 : 6400); });        // One sample at each bar.
    const auto other = file("other", two * 2, [](int i) { return short(i % two ? 0 : 6400); });
    const auto third = file("third", two / 2, [](int i) { return short(i ? 0 : 6400); });
    const auto steady = file("steady", two, [](int) { return short(8192); });
    const auto brief = file("brief", 1000, [](int) { return short(3277); });
    auto layer = [](const std::string& path, float channel, float change, float plays = 0, const std::string& kept = {}) {
        return Component{"MusicLayer", {{"channel", channel}, {"change", change}, {"plays", plays}, {"seconds", 0}}, path, kept};
    };
    { // Ten minutes: the clicks of all three are in the same sample, and that is the first of a bar. In blocks of an odd size.
        Level l{.objects = {holder("Tune", {{"Music"}, layer(click, 0, 2), layer(other, 0, 2), layer(third, 0, 2)})}};
        Listener w(l);
        size_t at = 0, bars = 0, wrong = 0;
        const float whole = 3 * 6400 / 32768.f;
        while (at < size_t(rate) * 600) {
            auto out = w.run(997);
            for (size_t k = 0; k < 997; k++, at++)
                if (at % two == 0)
                    bars++, wrong += std::abs(out[k * 2] - whole) > .001f;
                else if (at % (two / 2))
                    wrong += out[k * 2] != 0;
        }
        std::cout << "Three layers after " << at / rate << " s: " << bars << " bars, " << wrong << " wrong samples\n";
        CHECK(bars >= 300 && wrong == 0 && w.sounds.playing() == 3)
        const auto memory = w.sounds.memory();
        const auto it = std::ranges::find(memory, other, &MemoryUse::name);
        CHECK(memory.size() == 3 && it != memory.end() && it->bytes == two * 2 * 4 && w.sim.memory() == 0)
    }
    auto first = [](const std::vector<float>& wave, float least) { // Where it gets that loud.
        size_t k = 0;
        while (k < wave.size() / 2 && std::abs(wave[k * 2]) < least)
            k++;
        return k;
    };
    { // On the exact sample of the bar and of the beat, also with a tempo that has no whole samples.
        Level l;
        for (float tempo : {120.f, 97.f}) {
            const double beat = 60. * rate / tempo;
            auto next = [&](size_t now, double each) { return size_t(std::llround(std::ceil(double(now) / each) * each)); };
            l.objects = {holder("Tune", {Component{"Music", {{"tempo", tempo}}}, layer(click, 0, 2), layer(steady, 5, 2), layer(brief, 6, 1, 2), layer(steady, 0, 2, 0, "danger")})};
            Listener w(l);
            w.run(735, 10), w.parts.send(5, true);
            auto wave = w.run(735, 300);
            CHECK(7350 + first(wave, .24f) == size_t(std::llround(beat * 4)))
            w.parts.send(5, false), w.parts.send(6, true); // The short piece comes on the next beat, once.
            size_t now = 735 * 310;
            wave = w.run(735, 300);
            const size_t end = next(now, beat * 4), hit = next(now, beat);
            CHECK(std::abs(wave[(end - now - 1) * 2]) > .2f && std::abs(wave[(end - now) * 2] - (end % two ? 0 : 6400 / 32768.f)) < .001f)
            const float before = wave[(hit - now - 1) * 2], with = wave[(hit - now + 1) * 2], after = wave[(hit - now + 1001) * 2];
            CHECK(std::abs(with - before - .1f) < .001f && std::abs(after - before) < .001f)
            now += 735 * 300, w.parts.keep("danger", .5f); // A number brings one in on the bar, and then it follows without waiting.
            wave = w.run(735, 300);
            const size_t start = next(now, beat * 4) - now;
            CHECK(wave[(start - 1) * 2] < .001f && std::abs(wave[(start + 1) * 2] - .125f) < .001f)
            w.parts.keep("danger", 1);
            CHECK(std::abs(w.run(735)[1400] - .25f) < .001f)
        }
    }
    // Each channel of the mixer changes only its own sounds, and they find their own.
    Level l;
    for (const char* name : {"Effect", "Song", "Person", "Wind", "Chosen"})
        l.objects.push_back(thing(name));
    for (auto& o : l.objects)
        o.sound = {steady, SoundSource::Start::Script, false, 1, .5f, 0};
    l.objects[1].sound.loop = true, l.objects[2].components = {{"Speech", {{"music", 1}}}}, l.objects[3].sound.loop = true, l.objects[3].sound.reach = 50, l.objects[4].sound.bus = 3;
    const SoundBus own[]{SoundBus::Effects, SoundBus::Music, SoundBus::Voices, SoundBus::Surroundings, SoundBus::Voices};
    for (size_t i = 0; i < 5; i++)
        CHECK(busOf(l.objects[i], l.objects[i].sound) == own[i])
    const auto back = saved(l);
    CHECK(back.objects[4].sound.bus == 3 && back.objects[1].sound.bus == 0)
    for (size_t i = 0; i < 4; i++)
        for (int k = 0; k < 4; k++) {
            Listener w(l), plain(l);
            plain.run(735), plain.parts.play(i);
            const float full = plain.run(735, 4).back();
            w.run(735), w.parts.play(i), w.sounds.volume(SoundBus(k), .25f);
            const auto wave = w.run(735, 4);
            const auto levels = w.sounds.levels();
            CHECK(full > .1f && std::abs(wave.back() / full - (size_t(own[i]) == size_t(k) ? .25f : 1)) < .02f)
            for (size_t b = 0; b < 4; b++)
                CHECK((levels[b] > .02f) == (b == size_t(own[i])))
        }
    { // The level's own settings, with a channel, and the window Mixer over them.
        Level g = l;
        g.objects.push_back(holder("Mixer", {{"SoundBus", {{"bus", 1}, {"volume", .5f}, {"seconds", 0}}}, {"SoundBus", {{"bus", 1}, {"volume", .1f}, {"channel", 9}, {"seconds", 0}}}}));
        Listener w(g);
        w.run(735), w.parts.play(1);
        CHECK(std::abs(w.run(735, 4).back() - .0625f) < .001f)
        w.parts.send(9, true);
        CHECK(std::abs(w.run(735, 4).back() - .0125f) < .001f)
        w.parts.send(9, false), w.sounds.tune(SoundBus::Music, {{"volume", 1}});
        CHECK(std::abs(w.run(735, 10).back() - .125f) < .001f)
        w.sounds.tune(SoundBus::Music, {});
        CHECK(std::abs(w.run(735, 4).back() - .0625f) < .001f)
    }
    { // Loud noise: a limiter holds one channel, and that of everything holds the rest under 1. Dull takes the treble, and an echo stays after the end.
        const auto noise = file("noise", 4000, [](int i) { return short(i * 7919 % 2 ? 30000 : -30000); });
        Level g;
        for (int i = 0; i < 12; i++)
            g.objects.push_back(thing("Noise")), g.objects.back().sound = {noise, SoundSource::Start::Script, i % 2 == 0, 1, 1, 0};
        Listener w(g);
        w.run(735);
        for (size_t i = 0; i < 12; i++)
            w.parts.play(i);
        const float all = loudest(w.run(735, 20));
        CHECK(all > .5f && all < 1)
        auto one = [&](std::map<std::string, float> values) {
            Listener w(g);
            values["bus"] = 0;
            w.sounds.tune(SoundBus::Effects, values), w.run(735), w.parts.play(1);
            const float during = loudest(w.run(735, 4));
            w.run(735, 6);
            return std::pair{during, loudest(w.run(735, 4))};
        };
        const auto plain = one({}), dull = one({{"dull", 1}}), echo = one({{"echo", 1}}), held = one({{"most", .3f}});
        std::cout << "Twelve loud sounds: " << all << ". One: " << plain.first << ", dull " << dull.first << ", held " << held.first << ", echo after it " << echo.second << "\n";
        CHECK(plain.first > .9f && dull.first < .2f && held.first <= .3001f && held.first > .25f && plain.second == 0 && echo.second > .02f)
        fs::remove(noise);
    }
    for (auto& path : {click, other, third, steady, brief})
        fs::remove(path), fs::remove(path + ".meta");
}
static void handShapes() {
    using Shape = HandShape;
    const auto box = Shape::from(readModel("@box")).scaled({2, 2, 2});
    auto facing = [](const Shape& s, Vec3 way) {
        for (size_t f = 0; f < s.faces.size(); f++)
            if (dot(s.normal(f), way) > .999f)
                return int(f);
        return -1;
    };
    auto is = [](const Shape& s, size_t corners, size_t faces, float volume, bool closed = true) {
        const bool good = s.points.size() == corners && s.faces.size() == faces && std::abs(s.volume() - volume) < 1e-3f && s.closed() == closed && s.problem().empty();
        if (!good)
            std::cout << "corners " << s.points.size() << " faces " << s.faces.size() << " volume " << s.volume() << " closed " << s.closed() << " " << s.problem() << "\n";
        return good;
    };
    CHECK(is(box, 8, 6, 8))
    const int top = facing(box, {0, 1, 0}), below = facing(box, {0, -1, 0}), right = facing(box, {1, 0, 0});
    CHECK(top >= 0 && below >= 0 && right >= 0)
    auto a = box;
    a.pullOut({top}, 1);
    CHECK(is(a, 12, 10, 12) && a.points[size_t(a.faces[size_t(top)].corners[0])].y == 2)
    a = box, a.pullOut({top, right}, 1); // Around a bend, both go out by 1 m.
    CHECK(is(a, 14, 12, 18))
    a = box, a.inset({top}, .5f);
    CHECK(is(a, 12, 10, 8))
    for (int c : a.faces[size_t(top)].corners)
        CHECK(std::abs(std::abs(a.points[size_t(c)].x) - .5f) < 1e-5f && std::abs(std::abs(a.points[size_t(c)].z) - .5f) < 1e-5f)
    a.pullOut({top}, -1);
    CHECK(is(a, 16, 14, 7))
    a = box, a.bevel({*box.edges().begin()}, .5f);
    CHECK(is(a, 10, 7, 7.75f))
    a = box, a.subdivide();
    CHECK(a.points.size() == 26 && a.faces.size() == 24 && a.closed() && a.problem().empty())
    auto away = [&](size_t i) { return std::abs(a.points[i].x) + std::abs(a.points[i].y) + std::abs(a.points[i].z); };
    CHECK(std::abs(away(0) - 5.f / 3) < 1e-5f && std::abs(away(8) - 1) < 1e-5f && std::abs(away(14) - 1.5f) < 1e-5f) // A corner, the middle of a face, and of an edge.
    a.subdivide(), a.subdivide();
    CHECK(a.points.size() == 386 && a.faces.size() == 384 && std::abs(a.volume() - 2.66462f) < 1e-4f && a.faces[0].smooth)
    a = box, a.remove({top}), a.subdivide(); // A rim stays a rim.
    CHECK(!a.closed() && a.faces.size() == 20 && a.problem().empty())
    CHECK(rejects([&] { for (int i = 0; i < 8; i++) a.subdivide(); }) && a.problem().empty())
    a = box, a.bevel(box.edges(), .5f);
    CHECK(is(a, 24, 26, 17.f / 3))
    a = box;
    const auto ring = a.cutRing(*box.edges().begin(), .25f);
    CHECK(is(a, 12, 10, 8) && ring.size() == 4)
    a.removeEdges(ring);
    CHECK(is(a, 8, 6, 8))
    a = box, a.remove({top});
    CHECK(a.faces.size() == 5 && !a.closed())
    auto open = a;
    const auto rim = Shape::edge(box.faces[size_t(top)].corners[0], box.faces[size_t(top)].corners[1]), other = Shape::edge(box.faces[size_t(top)].corners[2], box.faces[size_t(top)].corners[3]);
    a.fill({rim});
    CHECK(is(a, 8, 6, 8))
    open.bridge(rim, other);
    CHECK(is(open, 8, 6, 8))
    a = box, a.inset({top}, .5f), a.inset({below}, .5f), a.bridge(top, below);
    CHECK(is(a, 16, 16, 6))
    const auto tunnel = a;
    a = box, a.join({box.faces[size_t(top)].corners[0], box.faces[size_t(top)].corners[1]});
    CHECK(a.points.size() == 7 && a.faces.size() == 6 && a.closed())
    a = box, a.removePoints({0});
    CHECK(a.points.size() == 7 && a.faces.size() == 4 && a.closed())
    Matrix up;
    up.m[13] = 1;
    a = box, a.move(box.cornersOf({top}), up);
    CHECK(is(a, 8, 6, 12))
    // What cannot be: nothing changes.
    a = box;
    CHECK(rejects([&] { a.bridge(top, below); }) && rejects([&] { a.fill({*box.edges().begin()}); }) && rejects([&] { a.remove({0, 1, 2, 3, 4, 5}); }) && rejects([&] { a.bevel({}, 1); }) && a.faces == box.faces && a.points == box.points)
    // All shapes of AQUA, and the text.
    for (auto& shape : builtInShapes) {
        const auto one = Shape::from(readModel(shape.model));
        CHECK(one.problem().empty() && one.closed() == (std::string(shape.model) != "@sheet"))
        const auto again = Shape::read(one.text());
        CHECK(again.points == one.points && again.faces == one.faces)
        const float drawn = ::volume(readModel(shape.model));
        CHECK(!one.closed() || std::abs(one.volume() - std::abs(drawn)) < 1e-3f || one.volume() > 0)
    }
    for (auto text : {"p 0 0", "p 0 0 0 f 0 0 3 0 0 0", "f 0 0 3 0 1 2", "p 1 1 1", "x", "f 0 0 99999999 1", "p 0 0 0 p 1 0 0 p 0 1 0 f 0 0 3 0 1"})
        CHECK(rejects([&] { Shape::read(text); }))
    // The picture lies in meters, also on an object with a scale, and each side has as much of it as it is large.
    {
        const auto mesh = box.mesh(-1, pose({5, 0, 0}, Quat::euler({0, 30, 0}), {1, 3, 1}), 2);
        for (size_t i = 0; i < mesh.size(); i += 3)
            for (size_t k = 0; k < 3; k++) {
                auto &p = mesh[i + k], &q = mesh[i + (k + 1) % 3];
                CHECK(std::abs(std::hypot(p.u - q.u, p.v - q.v) * 2 - length(p.pos - q.pos)) < 1e-3f)
            }
    }
    // Many tools in a row.
    std::mt19937 random(7);
    std::map<std::string, std::pair<int, int>> done; // Worked, refused.
    auto now = box;
    size_t largest = 0;
    for (int i = 0; i < 2000; i++) {
        if (now.faces.size() > 250)
            now = box;
        auto pick = [&](size_t n) { return int(random() % n); };
        auto edges = now.edges();
        auto anEdge = [&] { return *std::next(edges.begin(), pick(edges.size())); };
        const bool closed = now.closed();
        const auto was = now;
        const char* names[]{"pull out", "inset", "bevel", "ring", "bridge", "move", "remove edge", "remove corner", "join", "remove face and fill"};
        const int tool = pick(10);
        try {
            const float size = .02f + .3f * float(random() % 100) / 100;
            switch (tool) {
            case 0: now.pullOut({pick(now.faces.size()), pick(now.faces.size())}, size); break;
            case 1: now.inset({pick(now.faces.size()), pick(now.faces.size())}, size); break;
            case 2: now.bevel({anEdge(), anEdge()}, size); break;
            case 3: now.cutRing(anEdge(), .3f); break;
            case 4: now.bridge(pick(now.faces.size()), pick(now.faces.size())); break;
            case 5: { Matrix m; m.m[12] = size, m.m[13] = -size / 2; now.move({pick(now.points.size())}, m); break; }
            case 6: now.removeEdges({anEdge()}); break;
            case 7: now.removePoints({pick(now.points.size())}); break;
            case 8: { const auto e = anEdge(); now.join({e.first, e.second}); break; }
            default: {
                const int f = pick(now.faces.size());
                const auto c = now.faces[size_t(f)].corners;
                const auto at = now.points[size_t(c[0])], to = now.points[size_t(c[1])];
                now.remove({f});
                const auto e = now.edges();
                const auto it = std::ranges::find_if(e, [&](auto& x) { return (now.points[size_t(x.first)] == at && now.points[size_t(x.second)] == to) || (now.points[size_t(x.first)] == to && now.points[size_t(x.second)] == at); });
                try {
                    now.fill({it == e.end() ? *e.begin() : *it});
                } catch (const std::exception&) {
                    now = was;
                    throw;
                }
            }
            }
            done[names[tool]].first++;
        } catch (const std::exception&) {
            done[names[tool]].second++;
            CHECK(now.faces == was.faces && now.points == was.points)
        }
        CHECK(now.problem().empty() && (now.closed() || !closed))
        if (i % 40 == 0) {
            auto round = now;
            round.subdivide();
            CHECK(round.closed() == now.closed())
        }
        for (size_t f = 0; f < now.faces.size(); f++)
            if (now.triangles(f).size() != now.faces[f].corners.size() - 2)
                CHECK(false)
        largest = std::max(largest, now.faces.size());
    }
    for (auto& [name, n] : done) {
        std::cout << name << " " << n.first << " times, refused " << n.second << "; ";
        CHECK(n.first > 20)
    }
    std::cout << "at most " << largest << " faces\n";
    // The body: a ball falls through the tunnel, a crate lies on the ground, and a part has its own mesh.
    Level l{.objects = {flatFloor(40), thing("Ring", {0, 3, 0}, {1, 1, 1}, Body::Fixed, {{"HandShape"}}), thing("Crate", {6, 3, 0}, {1, 1, 1}, Body::Dynamic, {{"HandShape"}})}};
    l.objects[1].components[0].text = tunnel.text(), l.objects[2].components[0].text = box.text();
    const auto ball = add(l, ballOf({0, 6, 0}, .3f)), beside = add(l, ballOf({.8f, 6, 0}, .1f));
    l.objects[size_t(ball)].body = l.objects[size_t(beside)].body = Body::Dynamic;
    l.validate();
    Physics sim(l);
    frames(sim, 90);
    std::cout << "ball " << sim.position(ball).y << " beside " << sim.position(beside).y << " crate " << sim.position(2).y << "\n";
    CHECK(sim.position(ball).y < 1 && sim.position(beside).y > 3.9f && std::abs(sim.position(2).y - 1) < .05f)
    auto painted = tunnel;
    painted.faces[3].part = 1;
    l.objects[1].components[0].text = painted.text();
    auto part = thing("Red", {}, {1, 1, 1}, Body::None, {{"HandShape", {{"part", 1}}}});
    const auto red = add(l, part, 1);
    const auto poses = l.matrices();
    CHECK(pathMesh(l, poses, red).size() == 6 && pathMesh(l, poses, red).size() + pathMesh(l, poses, 1).size() == pathMesh(Level{.objects = {[&] { auto o = l.objects[1]; o.components[0].text = tunnel.text(); return o; }()}}, std::array{poses[1]}, 0).size())
}
static void shapes() {
    auto volume = [](const std::vector<LitVertex>& mesh) { // Below zero when the sides are inside out.
        for (size_t i = 0; i + 2 < mesh.size(); i += 3)
            if (dot(cross(mesh[i + 1].pos - mesh[i].pos, mesh[i + 2].pos - mesh[i].pos), mesh[i].normal + mesh[i + 1].normal + mesh[i + 2].normal) < -1e-4f)
                return -1.f;
        return ::volume(mesh);
    };
    auto drop = [](Level l, Vec3 at, int steps = 240) { // Where a ball comes to lie.
        const auto ball = add(l, ballOf(at, .4f));
        Physics sim(l);
        frames(sim, steps);
        return sim.position(ball);
    };
    { // Two balls in one, and then a hole through them.
        Level l{.objects = {thing("Rock", {3, 0, 0}, {1, 1, 1}, Body::Fixed, {{"Blend", {{"smooth", 0}, {"detail", 64}}}})}};
        CHECK(pathMesh(l, l.matrices(), 0).empty())
        add(l, ballOf({}, 2), 0), l.objects[1].body = Body::None;
        const float one = volume(pathMesh(l, l.matrices(), 0));
        add(l, l.objects[1], 0), l.objects[2].transform.position.x = 1.2f;
        const float two = volume(pathMesh(l, l.matrices(), 0));
        l.objects[0].components[0].values["smooth"] = 1;
        const auto soft = pathMesh(l, l.matrices(), 0);
        add(l, thing("Hole", {}, {.8f, 4, .8f}), 0);
        const auto holed = pathMesh(l, l.matrices(), 0);
        std::cout << "m3 of one ball/two/melted/with a hole " << one << " " << two << " " << volume(soft) << " " << volume(holed) << "\n";
        CHECK(std::abs(one - 4.19f) < .06f && two > one * 1.6f && two < one * 2 && volume(soft) > two + .1f && volume(holed) < volume(soft) - .8f)
        CHECK(std::ranges::all_of(soft, [](auto& v) { return std::abs(length(v.normal) - 1) < .01f && v.pos.x > 1.9f; }))
        CHECK(isHole(l, 1) && isHole(l, 3) && !isHole(l, 0))
        CHECK(drop(l, {3, 3, 0}, 60).y < -1 && drop(l, {4.2f, 3, 0}, 45).y > 1) // Through the hole, and onto the rock.
    }
    { // One can walk up the stairs, straight and around.
        for (float turn : {0.f, 270.f}) {
            Level l{.objects = {flatFloor(40), thing("Stairs", {0, 1.5f, 0}, turn ? Vec3{4, 3, 4} : Vec3{2, 3, 5}, Body::Fixed, {{"Stairs", {{"turn", turn}}}})}};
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
    { // Shapes from a lathe: a cylinder of the outline 0 0, 1 0, 1 1, 0 1, and each of the known ones is closed and has its sides out.
        Level l{.objects = {thing("Pot", {3, 1, 0}, {2, 2, 2}, Body::Fixed, {{"Lathe", {{"kind", 0}, {"sides", 64}}}})}};
        auto& pot = l.objects[0].components[0];
        pot.text = "0 0, 1 0, 1 1, 0 1";
        const auto round = pathMesh(l, l.matrices(), 0);
        CHECK(std::abs(volume(round) - 2 * pi) < .02f && round.size() == 64 * 12)
        CHECK(std::ranges::all_of(round, [](auto& v) { return std::abs(v.normal.y) > .999f || std::abs(dot(v.normal, unit(Vec3{v.pos.x - 3, 0, v.pos.z})) - 1) < .001f; }))
        for (int kind = 1; kind <= 5; kind++) {
            pot.values["kind"] = float(kind);
            const auto mesh = pathMesh(l, l.matrices(), 0);
            size_t good = 0;
            for (size_t i = 0; i < mesh.size(); i += 3)
                good += dot(cross(mesh[i + 1].pos - mesh[i].pos, mesh[i + 2].pos - mesh[i].pos), mesh[i].normal + mesh[i + 1].normal + mesh[i + 2].normal) > 0;
            std::cout << "lathe " << kind << ": " << volume(mesh) << " m3, " << good << " of " << mesh.size() / 3 << " triangles\n";
            CHECK(volume(mesh) > .3f && volume(mesh) < 6.3f && good == mesh.size() / 3)
        }
        CHECK(drop(l, {3, 4, 0}, 60).y > 1.5f) // The bottle carries a ball.
    }
    { // A building: solid floors, an open door, and a roof over all.
        Level l{.objects = {thing("House", {0, 3, 0}, {12, 6, 9}, Body::Fixed, {{"Building"}})}};
        for (float part : {1.f, 2.f, 3.f})
            add(l, holder("Part", {{"Building", {{"part", part}}}}), 0);
        auto set = [](Level& level, std::map<std::string, float> values) { // For all parts of the building.
            for (auto& o : level.objects)
                for (auto& [name, value] : values)
                    o.components[0].values[name] = value;
        };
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
            for (float pitch : {0.f, 35.f}) {
                set(bent, {{"corner_x", .4f}, {"corner_z", .5f}, {"pitch", pitch}});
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
        set(l, {{"round", 1}, {"pitch", 0}});
        l.objects[0].transform = {{0, 3, 0}, {}, {12, 6, 12}};
        const auto bare = pathMesh(l, l.matrices(), 3).size();
        set(l, {{"rail", 1}});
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
}
static void elements() {
    { // Fire goes along a row of crates, but not over a gap. One in the rain under the open sky goes out.
        Level l{.objects = {flatFloor(60)}};
        for (float x : {0.f, 1.5f, 3.f, 12.f})
            l.objects.push_back(thing("Crate", {x, .5f, 0}, {1, 1, 1}, Body::Fixed, {{"Fire", {{"burning", x == 0.f}, {"warm", 2}, {"seconds", 8}, {"gone", 1}}}}));
        auto burns = [&](Components& parts) {
            std::vector<bool> out;
            for (size_t i = 1; i < 5; i++)
                out.push_back(valueOf(parts.object(i).components[0], "burning", 0) >= 1);
            return out;
        };
        auto [sim, parts] = Playing(l);
        auto run = [](Components& on, float seconds) { frames(on, int(seconds * 60)); };
        run(parts, 1);
        CHECK(burns(parts) == std::vector<bool>({true, false, false, false}) && parts.lamps(l.matrices()).size() == 1 && !parts.particles().empty())
        run(parts, 2);
        CHECK(burns(parts) == std::vector<bool>({true, true, false, false}))
        run(parts, 2.5f);
        CHECK(burns(parts) == std::vector<bool>({true, true, true, false}))
        run(parts, 10);
        CHECK(burns(parts) == std::vector<bool>({false, false, false, false}) && parts.hidden() == std::set<size_t>({1, 2, 3}) && parts.running() == 4)
        l.objects.push_back(holder("Sky", {{"Weather", {{"rain", 1}, {"fade", 0}}}}));
        auto [wet, rain] = Playing(l);
        run(rain, 7);
        CHECK(burns(rain) == std::vector<bool>({false, false, false, false}) && rain.hidden().empty())
    }
    { // Lightning is bright for a moment, hurts what it strikes, and sets it on fire.
        Level l{.objects = {thing("Tower", {}, {80, 1, 80}, Body::Fixed, {{"Fire"}}), holder("Sky", {{"Storm", {{"every", 1}, {"reach", 10}}}})}};
        auto [sim, parts] = Playing(l);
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
        auto [sim, parts] = Playing({.objects = {flatFloor(60), ballOf({0, 10, 0}), holder("Time", {{"Rewind", {{"channel", 3}, {"tell", 4}, {"speed", 2}}}})}});
        auto run = [&](int steps) {
            frames(parts, steps);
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
            l.objects.clear();
            control(l, control(l, noParent, {"Canvas", {{"menu", 1}}}), {"Button", {{"does", does}}});
            Page page(l);
            auto& parts = page.parts;
            parts.step(1 / 60.f);
            CHECK(parts.asked() == Components::Ask::None)
            for (bool down : {false, true, false, false})
                page.turn({.x = 640, .y = 360, .down = down});
            CHECK(parts.asked() == Components::Ask(int(does)))
        }
        { // Or go to a level, with a saved game of its own.
            l.objects.clear();
            control(l, control(l, noParent, {"Canvas", {{"menu", 1}, {"title", 1}}}), {"Button", {{"game", 2}}, "Other.level"});
            Page page(l);
            for (bool down : {false, true, false})
                page.turn({.x = 640, .y = 360, .down = down});
            CHECK(page.parts.leaving() && page.parts.leaving()->level == "Other.level" && page.parts.leaving()->game == 2)
        }
        l.objects = {holder("Loading", {{"Canvas", {{"loading", 1}}}}), holder("Hud", {{"Canvas"}}), holder("A", {{"Text"}}), holder("B", {{"Text"}})};
        l.objects[2].parent = 0, l.objects[3].parent = 1;
        auto [sim, parts] = Playing(l);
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
        Level l{.objects = {thing("Rooms", {0, 1.5f, 0}, {60, 3, 44}, Body::Fixed, {{"Rooms"}}), holder("Floor", {{"Rooms", {{"part", 1}}}})}};
        l.objects[1].parent = 0;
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
        freshFolder("maker-test");
        write("maker-test/a.wav", sounds::wav(sounds::make(tone)));
        CHECK(keptRecipe("maker-test/a.wav").empty())
        const auto id = assetId("maker-test/a.wav");
        keepRecipe("maker-test/a.wav", sounds::text(tone));
        moveAsset("maker-test/a.wav", "maker-test/b.wav");
        CHECK(assetId("maker-test/b.wav") == id && sounds::recipe(keptRecipe("maker-test/b.wav")) == tone)
        fs::remove_all("maker-test");
    }
    { // Down a hill of 200 m the player stays on it. Beside the land the player comes back.
        auto land = std::make_shared<Terrain>(32, 1000);
        for (size_t i = 0; i < land->heights.size(); i++)
            land->heights[i] = 200 - float(i % 33) * 200 / 32;
        Level l{.objects = {thing("Land", {}, {1, 1, 1}, Body::Fixed)}};
        l.objects[0].model = "@terrain", l.objects[0].terrain = land;
        Physics sim(l);
        CHECK(!fellOut(sim, l, {0, 100, 0}, {0, 100, 0}) && !fellOut(sim, l, {400, 21, 0}, {-400, 180, 0}) && fellOut(sim, l, {600, 21, 0}, {-400, 180, 0}) && fellOut(sim, l, {400, -30, 0}, {-400, 180, 0}))
    }
    { // Recorded play goes the same way again, and says what differs after a change.
        const auto rules = (freshFolder("play-test") / "Level.brain").string();
        auto giveCoins = [&](int coins) {
            Brain::parse(std::format("brain 1\nrules \"\"\n  when \"Crate\" what 14 value 100 times 1\n    number \"coins\" value {}\n  when \"\" what 15 value 3\n    number \"jumps\"\n", coins)).save(rules);
        };
        giveCoins(2);
        Level l{.objects = {flatFloor(60), holder("Rules", {{.type = "Rules", .file = rules}}), thing("Crate", {0, .5f, 4}, {1, 1, 1}, Body::Dynamic)}};
        PlayRecord record{.level = "Levels/A.level", .start = {0, .05f, 0}};
        {
            playByNumbers();
            auto [sim, parts] = Playing(l);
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
        std::string same;
        const double spent = milliseconds([&] { same = checkPlay(again, l); });
        std::cout << "recorded play again, in " << spent << " ms: " << (same.empty() ? "the same" : same) << "\n";
        CHECK(same.empty())
        auto other = l;
        other.objects.push_back(thing("Wall", {0, 1, 6}, {40, 4, 1}, Body::Fixed));
        const auto wall = checkPlay(again, other);
        giveCoins(3);
        const auto number = checkPlay(again, l);
        std::cout << wall << "\n" << number << "\n";
        CHECK(wall.starts_with("After ") && number.find("coins is 3") != std::string::npos)
        for (const char* wrong : {"", "play 2\n", "play 1\nlevel \"a\"\n", "play 1\nlevel \"a\"\nstart 0 0 0 0\ndo 99999999 0 0 0 0 0\n", "play 1\nlevel \"a\"\nstart 0 0 0 0\ndo 120 0 0 0 0 0\n"}) {
            write("play-test/wrong.play", wrong);
            CHECK(rejects([] { PlayRecord::load("play-test/wrong.play"); }))
        }
        fs::remove_all("play-test");
    }
    { // Rules without code: once at 1 s, they move a door, count, hide a lamp and make a copy. Time that goes back undoes that.
        const auto file = (freshFolder("rules-test") / "Level.brain").string();
        Brain::parse("brain 1\nrules \"\"\n  when \"\" what 17 value 1 times 1\n    number \"coins\" value 5\n    show \"Lamp\" on 0\n    move \"Nothing\"\n    move \"Door\" y 2 seconds 1\n    channel \"\" channel 9\n"
                     "  when \"coins\" what 8 value 5\n    brain \"Inner\"\n  when \"Lamp\" what 16\n    note \"seen\" add 1\n").save(file);
        Brain::parse("brain 1\nsteps \"\"\n  wait \"\" low 0.1 high 0.1\n  number \"inner\"\n").save("rules-test/Inner.brain");
        Level l{.objects = {holder("Rules", {{.type = "Rules", .file = file}}), thing("Door", {0, 1, 0}, {1, 1, 1}, Body::Fixed), thing("Lamp", {5, 1, 0}, {1, 1, 1}, Body::Fixed),
                     holder("Time", {{"Rewind", {{"channel", 3}}}})}};
        auto [sim, parts] = Playing(l);
        CHECK(parts.running() == 2)
        auto run = [&](int steps) { frames(parts, steps); };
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
            auto [next, later] = Playing(l, kept, &memory);
            frames(later, 150);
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
        Level l{.objects = {flatFloor(60), ballOf({0, 6, 0}), thing("Plate", {0, .05f, 0}, {2, .5f, 2}, Body::Fixed, {{"Switch", {{"channel", 3}}}}), holder("Time", {{"Rewind", {{"channel", 3}}}})}};
        l.objects[2].trigger = true;
        auto [sim, parts] = Playing(l);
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
        Level l{.objects = {holder("Time", {{"Rewind", {{"channel", 3}, {"seconds", 2}}}}), thing("Crate", {0, 1, 0}, {1, 1, 1}, Body::Fixed, {{"TestLeaver"}}),
                     holder("Maker", {{"TestMaker"}}), holder("Last", {{"TestLeaver"}})}};
        Jobs jobs;
        auto [sim, parts] = Playing(l);
        Sounds sounds(l, false);
        Regions world(l, sim, parts, sounds, jobs);
        auto run = [&](int steps) {
            for (int i = 0; i < steps; i++)
                parts.step(1 / 60.f), world.update({});
        };
        auto counted = [&](size_t i) { return parts.memory({i}).saved.at(0).at(0); };
        auto press = [&](int channel, int then) { parts.send(channel, true), run(1), parts.send(channel, false), run(then); };
        run(20), press(5, 39);
        CHECK(l.objects.size() == 5 && !parts.hidden().contains(4) && counted(4) == 39)
        press(6, 20);
        CHECK(l.objects[4].name != "(empty)" && parts.hidden().contains(4) && parts.leaving(4) && world.copies().first.empty() && counted(4) == 40) // It stands still.
        parts.send(3, true), run(30);
        std::cout << "after going back 30 steps the crate has counted " << counted(4) << ", and the last one " << counted(3) << "\n";
        CHECK(!parts.hidden().contains(4) && !parts.leaving(4) && world.copies().first.size() == 1 && std::abs(counted(4) - 31) < 3 && std::abs(counted(3) - 51) < 3)
        run(35);
        CHECK(parts.hidden().contains(4) && std::abs(counted(3) - 16) < 3)
        parts.send(3, false), run(5);
        CHECK(!parts.hidden().contains(1) && parts.hidden().contains(4))
        press(5, 10);
        CHECK(l.objects.size() == 6 && !parts.hidden().contains(5))
        press(6, 100);
        CHECK(l.objects[5].name != "(empty)")
        run(40);
        CHECK(l.objects[4].name == "(empty)" && l.objects[5].name == "(empty)" && l.objects[3].name == "Last")
        parts.send(3, true), run(20), parts.send(3, false), run(20); // The list of components is shorter now.
        CHECK(parts.running() == 4)
    }
    { // Plants bend for the nearest things that can move, and for nothing else.
        Level l{.objects = {thing("Land", {}, {1, 1, 1}, Body::Fixed), thing("Wall", {3, 1, 0}, {1, 1, 1}, Body::Fixed), thing("Far", {200, 1, 0}, {1, 1, 1}, Body::Dynamic), thing("Ball", {6, 1, 0}, {2, 2, 2}, Body::Dynamic)}};
        l.objects[0].model = "@terrain", l.objects[3].model = "@sphere";
        auto land = std::make_shared<Terrain>(32, 64.f);
        l.objects[0].terrain = land;
        CHECK(Physics(l).matrices().size() == 4)
        {
            Physics sim(l);
            CHECK(Components(sim).pushing({}).empty())
        }
        // A field with only procedural ground cover still receives the player's feet.
        land->kinds.push_back({.object = 1, .distance = 40, .sway = .15f, .density = 3});
        {
            auto [sim, parts] = Playing(l);
            Character person(sim, {-5, 0, 0});
            parts.step(1 / 60.f, &person);
            const auto contacts = parts.pushing({});
            CHECK(contacts.size() == 2 && std::abs(contacts.front()[0] + 5) < .01f)
        }
        land->kinds.front().density = 0;
        land->plants.push_back({0, 0, 0, 1, 0});
        auto [sim, parts] = Playing(l);
        Character person(sim, {-5, 0, 0});
        parts.step(1 / 60.f, &person);
        const auto all = parts.pushing({});
        CHECK(all.size() == 2 && std::abs(all[0][0] + 5) < .01f && std::abs(all[1][0] - 6) < .01f && all[1][1] < .1f && all[1][3] > 1)
    }
}
static void makers(const std::string& assets) {
    { // The colors of a real sky: blue above at noon, a red sun and a warm horizon in the evening, and pale with much haze.
        auto at = [](float degrees, float haze) {
            Level l;
            l.sun = {0, std::sin(degrees * pi / 180), std::cos(degrees * pi / 180)};
            realSky(l, haze);
            for (auto c : {l.sunColor, l.zenith, l.horizon})
                CHECK(std::min({c.r, c.g, c.b}) >= 0 && std::max({c.r, c.g, c.b}) <= 1.0001f)
            std::cout << degrees << " deg, haze " << haze;
            for (auto c : {l.sunColor, l.zenith, l.horizon})
                std::cout << " | " << c.r << " " << c.g << " " << c.b;
            std::cout << "\n";
            return l;
        };
        const auto noon = at(60, 3), evening = at(3, 3), thick = at(60, 9);
        for (float d : {1.f, 10.f, 20.f, 40.f, 89.f})
            at(d, 2.5f);
        CHECK(noon.zenith.b > noon.zenith.r * 1.5f && noon.sunColor.b > .8f && evening.sunColor.b < .3f)
        CHECK(evening.horizon.r / evening.horizon.b > 1.3f * noon.horizon.r / noon.horizon.b)
        CHECK(thick.zenith.r / thick.zenith.b > noon.zenith.r / noon.zenith.b)
    }
    { // Warm light is red, cold light is blue, and 6500 K is almost white. It goes over without a step.
        const Color candle = warmth(1900), day = warmth(6500), sky = warmth(12000);
        CHECK(candle.r == 1 && candle.g < .4f && candle.b < .05f && sky.b == 1 && sky.r < .6f)
        CHECK(std::min({day.r, day.g, day.b}) > .9f)
        for (float k = 100; k < 20000; k += 5) {
            const Color a = warmth(k), b = warmth(k + 5);
            CHECK(std::min({a.r, a.g, a.b}) >= 0 && std::max({a.r, a.g, a.b}) == 1)
            CHECK(std::abs(a.r - b.r) + std::abs(a.g - b.g) + std::abs(a.b - b.b) < .03f)
        }
    }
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
    // The ready ones: heard, never cut off by the limit, each variant another sound, and a loop has no step at its seam.
    for (size_t kind = 0; kind < sounds::nature().size(); kind++) {
        const auto& n = sounds::nature()[kind];
        const auto one = sounds::natural(kind, 0);
        const auto loudest = std::abs(int(*std::ranges::max_element(one, {}, [](short s) { return std::abs(int(s)); })));
        int step = 0;
        for (size_t i = 1; i < one.size(); i++)
            step = std::max(step, std::abs(one[i] - one[i - 1]));
        CHECK(!n.name.empty() && one.size() > 2000 && loudest > 15000 && loudest < 32000)
        CHECK(!n.loop || std::abs(one.front() - one.back()) <= step)
        CHECK(n.variants == 1 || n.name.starts_with("Music") || sounds::natural(kind, 1) != one)
    }
    CHECK(sounds::nature().size() == 43 && sounds::natural(0, 0) == sounds::natural(0, sounds::nature()[0].variants))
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
    for (auto pattern : {textures::Pattern::Bricks, textures::Pattern::Tiles, textures::Pattern::Planks, textures::Pattern::Cobbles, textures::Pattern::Plaster})
        for (float bend : {0.f, 1.f}) {
            textures::Recipe recipe;
            recipe.pattern = pattern, recipe.values[textures::Bend] = bend;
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
            CHECK(textures::make(recipe, 128).color.pixels == maps.color.pixels && textures::recipe(textures::text(recipe)) == recipe)
            recipe.values[textures::Bend] = 1 - bend;
            CHECK(textures::make(recipe, 128).color.pixels != maps.color.pixels)
        }
    CHECK(rejects([] { textures::make({}, 4); }))
    const auto old = textures::recipe("texture 2 4 8 0.08 0.06 1 0.35 0.35 0.8 0.25 0.1 0.2 0.3 0.4 0.5 0.6 7"); // From before Bend.
    CHECK(old && old->values[textures::Metal] == .25f && old->values[textures::Bend] == 0 && old->color.r == .1f && old->gap.b == .6f && old->seed == 7)

    // What goes out comes back: places, shapes, materials and pictures.
    const std::string file = "out.glb";
    Level l{.objects = {thing("House \"A\"", {3, 1, -2}, {1, 2, 1}), thing("Crate", {1, .5f, 2}, {1, .5f, 2}), thing("Stairs", {-4, 1, 5}, {2, 2, 3}, Body::None, {{"Stairs"}}), thing("Hidden"), thing("Other")}};
    l.objects[0].model.clear(), l.objects[0].transform.rotation = {.2f, .9f, 0};
    l.objects[1].model = "@sphere", l.objects[1].parent = 0, l.objects[1].transform.rotation = {0, .4f, .3f};
    l.objects[2].transform.rotation.y = .7f;
    l.objects[3].parent = 0, l.objects[3].visible = false;
    auto& look = l.objects[1].material;
    look.texture = assets + "/grid.ppm", look.color = {.5f, .25f, 1}, look.metallic = .7f, look.roughness = .2f, look.emissive = {4, 2, 0};
    look.coat = .5f, look.sheen = .25f, look.grain = -.75f, look.film = .125f, look.specular = 1.5f, look.cutout = .375f;
    l.objects[2].material.specular = .5f;
    auto outAndBack = [&](const Level& level, const std::vector<int>& objects) {
        writeFile(file, writeGlb(level, objects)), releaseImports();
        return Level{.objects = importGltf(file)};
    };
    const auto back = outAndBack(l, {0, 1, 2});
    CHECK(back.objects.size() == 3 && back.objects[0].name == "House \"A\"" && back.objects[1].parent == 0 && back.objects[2].parent < 0)
    auto corners = [](const Level& level, size_t i, bool path) { // Around it, in the world.
        const auto poses = level.matrices();
        std::vector<Vec3> all;
        for (auto& v : path ? pathMesh(level, poses, i) : readModel(level.objects[i].model))
            all.push_back(path ? v.pos : through(poses[i], v.pos));
        Vec3 turns{};
        for (size_t k = 0; k + 2 < all.size(); k += 3)
            turns += cross(all[k + 1] - all[k], all[k + 2] - all[k]) * (all[k].x + 2 * all[k].y);
        const auto [low, high] = around(all);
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
        Level lit{.objects = {holder("Bulb", {{"Lamp", {{"range", 9}, {"red", .5f}}}}, {1, 2, 3}), holder("Beam", {{"Lamp", {{"kind", 1}, {"angle", 40}, {"soft", .25f}, {"intensity", 7}}}}, {0, 1, 0}),
                       holder("Eye", {{"Camera", {{"angle", 40}}}}, {4, 1, 0})}};
        for (auto& o : lit.objects)
            o.model.clear(); // Without any shape.
        lit.objects[1].transform.rotation = lit.objects[2].transform.rotation = {.3f, 1, 0};
        const auto again = outAndBack(lit, {0, 1, 2});
        const auto a = lamps(lit, lit.matrices()), b = lamps(again, again.matrices());
        CHECK(again.objects.size() == 3 && a.size() == 2 && b.size() == 2)
        for (size_t i = 0; i < 2; i++)
            CHECK(a[i].type == b[i].type && length(a[i].position - b[i].position) < 1e-4f && length(a[i].direction - b[i].direction) < 1e-4f && std::abs(a[i].intensity - b[i].intensity) < 1e-3f && std::abs(a[i].outer - b[i].outer) < 1e-4f && std::abs(a[i].inner - b[i].inner) < 1e-3f && a[i].range == b[i].range && std::abs(a[i].color.g - b[i].color.g) < 1e-5f)
        const auto x = lit.matrices()[2], y = again.matrices()[2];
        CHECK(std::abs(again.objects[2].components.at(0).values.at("angle") - 40) < .01f && length(Vec3{x.m[8] - y.m[8], x.m[9] - y.m[9], x.m[10] - y.m[10]}) < 1e-4f)
    }
    for (const char* name : {"/walker.glb", "/face.glb"}) { // A character keeps its bones, clips and shapes: each corner is in the same place at each time.
        Level from{.objects = importGltf(assets + name)};
        from.objects[0].transform = {{3, 1, -2}, {0, .8f, 0}, {1, 1, 1}};
        const auto to = outAndBack(from, {0});
        const auto a = Rig::load(assets + name), b = Rig::load(file);
        CHECK(a->clips.size() == b->clips.size() && !a->clips.empty())
        auto cloud = [](const Level& level, const Rig& rig, const std::string& clip, float time) { // Around all parts, in the world, and the middle.
            const auto poses = level.matrices();
            std::vector<Rig::Node> now;
            const auto nodes = rig.solve({{{.clip = clip, .time = time}}}, &now);
            std::vector<Vec3> all;
            Vec3 sum{};
            for (size_t i = 0; i < level.objects.size(); i++)
                if (isRigModel(level.objects[i].model)) {
                    const auto skin = RigSkin::load(level.objects[i].model);
                    std::vector<LitVertex> mesh;
                    deform(skin, nodes, mesh, now[skin.node].shapes);
                    for (auto& v : mesh)
                        all.push_back(through(poses[i], v.pos)), sum += all.back();
                }
            const auto [low, high] = around(all);
            return std::array{low, high, sum * (1 / float(std::max<size_t>(all.size(), 1)))};
        };
        float moved = 0;
        for (size_t c = 0; c < a->clips.size(); c++) {
            CHECK(a->clips[c].name == b->clips[c].name && std::abs(a->clips[c].length - b->clips[c].length) < 1e-5f)
            const auto still = cloud(from, *a, a->clips[c].name, 0);
            for (float part : {0.f, .3f, .7f}) {
                const auto was = cloud(from, *a, a->clips[c].name, part * a->clips[c].length), is = cloud(to, *b, b->clips[c].name, part * a->clips[c].length);
                for (size_t k = 0; k < 3; k++)
                    CHECK(length(was[k] - is[k]) < .002f)
                moved = std::max(moved, length(was[2] - still[2]));
            }
        }
        CHECK(moved > .001f)
    }
    releaseImports(), fs::remove(file);
}
static void paths() {
    // A valley of 10 m between two banks, and a road over it.
    auto field = std::make_shared<Terrain>(64, 128);
    for (int z = 0; z <= 64; z++)
        for (int x = 0; x <= 64; x++)
            field->heights[size_t(z * 65 + x)] = std::abs(x - 32) < 10 ? -10.f : 0.f;
    Level l{.objects = {thing("Ground", {}, {1, 1, 1}, Body::Fixed), thing("Road", {}, {1, 1, 1}, Body::Fixed, {{"Road", {{"width", 6}, {"bridges", 1}}}})}};
    l.objects[0].model = "@terrain", l.objects[0].terrain = field;
    for (float x : {-50.f, 0.f, 50.f})
        add(l, thing("Point", {x, 1, 0}), 1);
    l.objects.push_back(thing("Box", {0, 3, 0}, {1, 1, 1}, Body::Dynamic)), l.objects.push_back(thing("Beside", {0, 3, 8}, {1, 1, 1}, Body::Dynamic));
    auto settle = [&] {
        Physics sim(l);
        frames(sim, 300);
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
    l.objects[1].components = {{"Row", {{"spacing", 2}}}}, l.objects[1].transform.scale = {.2f, 1.5f, .2f};
    for (float x : {-60.f, -51.f, -42.f})
        add(l, thing("Point", {x / .2f, 7, 0}), 1);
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
        Level w{.objects = {thing("Wall", {0, 1.5f, 0}, {6, 3, .3f}, Body::Fixed, {{"Cut"}}), thing("Hole", {0, -.15f, 0}, {1 / 6.f, .7f, 1}), thing("Lamp", {.4f, 0, 0}, {.1f, .1f, 2})}};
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
        Level w{.objects = {holder("River", {{"River", {{"speed", 2}}}})}};
        for (Vec3 at : {Vec3{0, 0, 0}, {20, 0, 0}, {40, -1, 5}})
            add(w, thing("Point", at), 0);
        w.objects.push_back(thing("Box", {2, .2f, 0}, {1, 1, 1}, Body::Dynamic));
        auto [sim, parts] = Playing(w);
        frames(parts, 600);
        const auto at = sim.position(4);
        std::cout << "The river took the box to " << at.x << " " << at.y << " " << at.z << "\n";
        CHECK(at.x > 10 && at.x < 38 && std::abs(at.y) < .6f && std::abs(at.z) < 4)
        CHECK(std::abs(parts.water({10, 0, 1}).value_or(9)) < .2f && !parts.water({10, 0, 5}) && !parts.water({10, -3, 0}))
    }

    // Heights from a picture with 16 bits, and rain on a hill.
    std::string picture = "P5 3 3 65535\n" + std::string(18, '\0');
    picture[picture.size() - 10] = char(0x80); // The one in the middle.
    write("heights.pgm", picture);
    Terrain t(64, 128);
    t.fromImage("heights.pgm", 40);
    fs::remove("heights.pgm");
    CHECK(std::abs(t.height(0, 0) - 20) < .1f && std::abs(t.height(-32, 0) - 10) < .1f && t.height(-64, -64) == 0)
    CHECK(rejects([&] { t.fromImage("absent.png", 40); }))
    t.hills(3, 20, 60);
    auto rough = t;
    const double spent = milliseconds([&] { rough.erode(25000, 1); });
    rough.validate();
    double before = 0, after = 0;
    float most = 0;
    for (size_t i = 0; i < t.heights.size(); i++)
        before += t.heights[i], after += rough.heights[i], most = std::max(most, std::abs(rough.heights[i] - t.heights[i]));
    std::cout << "Rain moved at most " << most << " m, and took " << (before - after) / before * 100 << " percent, in " << spent << " ms\n";
    CHECK(most > .5f && most < 20 && std::abs(before - after) < before * .3)
    auto again = t;
    again.erode(25000, 1);
    CHECK(again.heights == rough.heights)

    // Mountains: the same for the same seed, as high as asked, with both low land and peaks, and without steps between the cells.
    Terrain range(256, 1024), other(256, 1024);
    range.mountains(3, 200, 300), other.mountains(4, 200, 300);
    range.validate();
    const auto [lowest, peak] = std::ranges::minmax(range.heights);
    const auto plain = std::ranges::count_if(range.heights, [](float h) { return std::abs(h) < 20; });
    float jump = 0;
    for (size_t i = 0; i + 1 < range.heights.size(); i++)
        if ((i + 1) % 257)
            jump = std::max(jump, std::abs(range.heights[i + 1] - range.heights[i]));
    std::cout << "Mountains from " << lowest << " to " << peak << " m, " << plain * 100 / std::ssize(range.heights) << " percent low land, steepest step " << jump << " m\n";
    CHECK(lowest > -20 && peak > 100 && peak < 220 && plain > 3000 && jump < 20 && range.heights != other.heights)
    other.mountains(3, 200, 300);
    CHECK(range.heights == other.heights && rejects([&] { other.mountains(3, 200, 0); }))

    // A pillar becomes a heap: no slope is steeper than asked, and no soil is lost.
    Terrain heap(64, 64);
    for (int z = 28; z <= 36; z++)
        for (int x = 28; x <= 36; x++)
            heap.heights[size_t(z * 65 + x)] = 12;
    auto sum = [](const Terrain& of) { double all = 0; for (float h : of.heights) all += h; return all; };
    auto steepest = [](const Terrain& of) {
        float worst = 0;
        for (int z = 0; z <= of.cells; z++)
            for (int x = 0; x < of.cells; x++)
                worst = std::max({worst, std::abs(of.heights[size_t(z * 65 + x)] - of.heights[size_t(z * 65 + x + 1)]), std::abs(of.heights[size_t(x * 65 + z)] - of.heights[size_t((x + 1) * 65 + z)])});
        return worst;
    };
    const auto pillar = heap;
    heap.slump(1000, 45);
    heap.validate();
    std::cout << "Slope " << steepest(pillar) << " became " << steepest(heap) << "\n";
    CHECK(steepest(pillar) == 12 && steepest(heap) < 1.05f && std::abs(sum(heap) - sum(pillar)) < .01 * sum(pillar))
    CHECK(heap.heights[32 * 65 + 24] > 1 && std::abs(heap.heights[32 * 65 + 24] - heap.heights[32 * 65 + 40]) < .001f) // The same on both sides.
    auto gentle = heap;
    gentle.slump(50, 60);
    CHECK(gentle.heights == heap.heights && rejects([&] { gentle.slump(1, 90); }))
}
static void brains() {
    // The file: what is written comes back, and wrong ones say why.
    for (auto& ready : Brain::ready()) {
        auto b = Brain::parse(ready.text, ready.name);
        CHECK(b.nodes.size() > 3 && Brain::parse(b.text()).text() == b.text())
    }
    for (const char* wrong : {"states 1\n", "brain 1\n", "brain 1\nfly \"\"\n", "brain 1\nif \"\" what 18\n", "brain 1\nwait \"\"\n  wait \"\"\n", "brain 1\nfirst \"\"\nwait \"\"\n",
                              "brain 1\nif \"\"\n  wait \"\"\n  wait \"\"\n", "brain 1\nfirst \"\"\n    wait \"\"\n", "brain 1\nwait \"\" low nan\n"})
        CHECK(rejects([&] { Brain::parse(wrong); }))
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
        write("feature.brain", tree);
        Level l{.objects = {flatFloor(40), thing("Wall", {0, 1.5f, walls ? 0.f : 19.f}, {6, 3, .5f}, Body::Fixed),
                            holder("Area", {{"Navigation", {{"width", 42}, {"depth", 42}, {"height", 6}}}}, {0, 2, 0})}};
        l.objects.insert(l.objects.end(), all.begin(), all.end());
        l.validate();
        auto [physics, parts] = Playing(l);
        for (int i = 0; i < int(seconds * 60); i++)
            parts.step(1 / 60.f), each(parts, float(i) / 60);
    };
    const auto man = [](const char* name, Vec3 at, int team, std::vector<Component> more = {}) {
        auto o = thing(name, at, {.6f, 1.8f, .6f}, Body::Fixed, {{"Team", {{"team", float(team)}}}});
        o.transform.rotation.y = 3.14159f; // To -z.
        o.components.insert(o.components.end(), more.begin(), more.end());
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
    auto bench = holder("Bench", {{"Spot", {{"low", 1}, {"high", 1}, {"channel", 7}}}}, {-8, 0, -8});
    auto bar = bench;
    bar.transform.position = {-8, 0, 8};
    play({bench, bar, man("A", {-6, .9f, -2}, 0, {brain}), man("B", {-6, .9f, 2}, 0, {brain})}, "brain 1\nuse \"Bench\" speed 4\n", 12, [&](Components& c, float) {
        used |= c.on(7);
        both |= apart(c, id(c, "A"), id(c, "B")) < .5f;
    });
    CHECK(used && !both)

    // Mud between here and there: around it when that is shorter, and through it when it costs little.
    for (const float cost : {1.2f, 10.f}) {
        const auto mud = holder("Mud", {{"Zone", {{"width", 6}, {"depth", 6}, {"cost", cost}}}}, {-10, 0, 0});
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
        write("feature.brain", Brain::ready()[0].text);
        for (const bool wall : {false, true}) {
            Level l{.objects = {man("Bot", {0, 0, 0}, 2, {senses, brain}), man("Foe", {6, 0, 0}, 1), thing("Wall", {3, wall ? 0.f : 30.f, 0}, {.5f, 12, 1}, Body::Fixed)}};
            l.plane = Plane::Above;
            for (auto& o : l.objects)
                o.transform.rotation = {};
            l.validate();
            auto [physics, parts] = Playing(l);
            bool knew = false, hit = false;
            for (int i = 0; i < 240; i++)
                parts.step(1 / 60.f), knew |= parts.minds()->minds.at(0).foe.has_value(), hit |= parts.minds()->attackers.contains(1) && !parts.minds()->attackers.at(1).empty();
            CHECK(wall ? !knew && !hit : knew && hit && length(parts.position(0) - parts.position(1)) < 2)
        }
    }
    std::vector<Object> crowd;
    for (int k = 0; k < 100; k++)
        crowd.push_back(man(("Man " + std::to_string(k)).c_str(), {-18.f + 4 * float(k % 10), .9f, -18.f + 4 * float(k / 10) + (k >= 50 ? 1 : 0)}, k < 50 ? 3 : 4, {senses, brain}));
    const double each = milliseconds([&] { play(crowd, Brain::ready()[1].text, 5, [](Components&, float) {}); }) / 300;
    std::cout << "100 soldiers in a fight: " << each << " ms a step\n";
    CHECK(each < 15)
    fs::remove("feature.brain");
}
// Two players at one screen, and the lens of a mirror.
static void together() {
    Level l{.objects = {flatFloor(60), holder("Friend", {{"SecondPlayer"}}, {5, 0, 0}),
                 thing("Plate", {5, .5f, 6}, {2, 1, 2}, Body::Fixed, {{"Switch", {{"channel", 3}}}}), holder("Door", {{"Press", {{"channel", 4}}, "", "Open"}}, {0, 1, 2}),
                 thing("Pad", {5, .5f, -8}, {2, 1, 2}, Body::Fixed, {{"Hurt"}}), thing("Enemy", {5, .9f, 8.5f}, {1, 1.8f, 1}, Body::Fixed, {{"Team", {{"team", 2}}}})}};
    l.objects[2].trigger = l.objects[4].trigger = true;
    l.validate();
    auto [physics, parts] = Playing(l);
    Character first(physics, {0, .1f, 0});
    Partner in;
    auto play = [](Components& level, const Partners& others, const Character& body, int steps) {
        for (int i = 0; i < steps; i++)
            level.partners(others), level.step(1 / 60.f, &body);
    };
    auto go = [&](int steps) { play(parts, {in}, first, steps); };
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
        auto [other, stands] = Playing(l);
        frames(stands, 30, &first);
        CHECK(std::abs(stands.position(1).y - .9f) < .05f && std::abs(stands.others()[0].middle.y - .9f) < .05f)
    }
    { // Next to the door, the second player opens it alone.
        l.objects[1].transform.position = {0, 0, 3.2f};
        auto [other, beside] = Playing(l);
        Character away(other, {20, .1f, 20});
        Partner keys;
        play(beside, {keys}, away, 3);
        keys.acts[size_t(Act::Use)] = true, play(beside, {keys}, away, 1);
        CHECK(beside.on(4))
    }
    { // Four players: each moves alone, the nearest one opens the door, and what hurts sends back only who touched it.
        auto f = l;
        f.objects[1].transform.position = {-5, 0, 0};
        add(f, holder("Third", {{"SecondPlayer"}}, {0, 0, 3.2f})), add(f, holder("Fourth", {{"SecondPlayer"}}, {5, 0, -5}));
        auto [other, four] = Playing(f);
        Character away(other, {20, .1f, 20});
        Partners all;
        auto go = [&](int steps) { play(four, all, away, steps); };
        go(5);
        CHECK(four.others().size() == 3 && four.others()[1].object == 6 && four.others()[2].number == 2 && four.players().size() == 4)
        all[0].acts[size_t(Act::Use)] = true, go(2);
        CHECK(!four.on(4)) // The second player is not the nearest one.
        all[0] = {}, all[1].acts[size_t(Act::Use)] = true, go(2);
        CHECK(four.on(4))
        all = {}, all[0].side = 1, go(20);
        CHECK(four.position(1).x < -5.5f || four.position(1).x > -4.5f)
        CHECK(std::abs(four.position(6).x) < .1f && std::abs(four.position(7).x - 5) < .1f)
        const auto before = four.position(1);
        all = {}, all[2].ahead = -1;
        float least = 0;
        for (int i = 0; i < 120; i++)
            go(1), least = std::min(least, four.position(7).z);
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
        Level f{.objects = {thing("Floor", {0, -.5f, 0}, {90, 1, 1}, Body::Fixed), holder("Friend", {{"SecondPlayer"}}, {30, 0, 0}), holder("Eye", {{"Camera2D", {{"everyone", 1}, {"smooth", 0}, {"offset_y", 0}}}})}};
        f.plane = Plane::Side;
        f.validate();
        auto [other, flat] = Playing(f);
        std::optional<Character> one;
        FlatPlayer(f).enter(one, other, {0, .1f, 0});
        frames(flat, 5, &*one);
        CHECK(std::abs(flat.look().at.x - 15) < .1f && flat.look().size * 16 / 9 > 32 && flat.look().size < 30 && !flat.splits())
    }
    // A mirror: its corners are the corners of its picture, from anywhere.
    Level m{.objects = {thing("Mirror", {0, 1, 5}, {2, 1, .2f}, Body::None, {{"Monitor", {{"kind", 1}}}}), thing("Screen", {0, 1, 5}, {2, 1, .2f}, Body::None, {{"Monitor", {}, "", "Eye"}}),
                 holder("Eye", {{"Camera", {{"angle", 40}, {"on", 0}}}}, {9, 9, 9})}};
    for (int i : {0, 1})
        m.objects[size_t(i)].transform.rotation.y = pi; // It looks at the camera.
    m.validate();
    auto [still, shows] = Playing(m);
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
}
// Things placed by rules: where, how far apart, and twice the same.
static void scatters() {
    Level l{.objects = {flatFloor(40), holder("Forest", {{"Scatter", {{"wide", 20}, {"deep", 20}, {"high", 10}, {"density", 100}, {"apart", 1}}, "", "Tree x3\nStone"}}, {0, 2, 0}),
                        thing("Tree", {100, 1, 0}, {.5f, 2, .5f}, Body::Fixed), thing("Leaf", {0, .5f, 0}, {1, .2f, 1}), thing("Stone", {110, .5f, 0}),
                        holder("Path", {{"Scatter", {{"kind", 1}, {"wide", 10}, {"deep", 20}, {"high", 4}}}}, {5, 0, 0})}};
    l.objects[3].parent = 2;
    int at = 1;
    const auto count = scatter(l, at);
    const auto poses = l.matrices();
    std::vector<Vec3> feet;
    size_t trees = 0;
    for (size_t i = 0; i < l.objects.size(); i++) {
        auto& o = l.objects[i];
        const bool stone = o.parent == at, wood = o.name == "Forest: Tree";
        if (!stone && !wood)
            continue;
        CHECK(!wood || (l.objects[i + 1].name == "Leaf" && l.objects[i + 1].parent == int(i)))
        const auto foot = row(poses[i], 3) - Vec3{0, length(row(poses[i], 1)) / 2, 0};
        feet.push_back(foot), trees += wood;
        CHECK(std::abs(foot.y) < .01f && std::abs(foot.x) <= 10 && std::abs(foot.z) <= 10 && !(foot.x > 0))
    }
    float nearest = 1000;
    for (size_t i = 0; i < feet.size(); i++)
        for (size_t k = 0; k < i; k++)
            nearest = std::min(nearest, length(feet[i] - feet[k]));
    std::cout << count << " things, " << trees << " trees, " << nearest << " m apart\n";
    CHECK(count == feet.size() && count > 60 && trees > count / 2 && trees < count && nearest >= .999f && at == 1)
    const auto first = l;
    CHECK(scatter(l, at) == count && std::ranges::equal(l.objects, first.objects, [](auto& a, auto& b) { return a.name == b.name && a.parent == b.parent && length(a.transform.position - b.transform.position) < 1e-4f; }))
    l.objects[size_t(at)].components[0].text = "Nothing";
    CHECK(rejects([&] { scatter(l, at); }) && l.objects.size() == first.objects.size())
}
// Fields of a script that are a color, an object and words: their defaults, and through a file.
static void fields() {
    static std::vector<std::string> seen;
    struct Code : Behaviour {
        explicit Code(const Component& c) {
            const auto color = colorOf(c, "glow");
            seen = {std::format("{:.2f} {:.2f} {:.2f}", color.r, color.g, color.b), c.words.at("target"), c.words.at("title")};
        }
    };
    using Field = ComponentType::Field;
    registerComponent({"FieldTest", "Test", {Field::color("glow", 0xff8000, "A color"), Field::object("target", "An object"), Field::text("title", "Hello there", "Words")}, ComponentType::Needs::Nothing, makeBehaviour<Code>});
    Level l{.objects = {holder("Lamp post", {{"FieldTest"}})}};
    auto run = [](const Level& level) {
        Playing game(level);
        return seen;
    };
    CHECK((run(l) == std::vector<std::string>{"1.00 0.50 0.00", "", "Hello there"}))
    CHECK(std::ranges::count(wordsOf(l), "Hello there") == 1)
    auto& c = l.objects[0].components[0];
    c.values["glow"] = float(0x0180ff), c.words = {{"target", "Lamp post"}, {"title", "Say \"two\" words"}};
    const auto back = saved(l);
    CHECK(back.objects[0].components == l.objects[0].components)
    CHECK((run(back) == std::vector<std::string>{"0.00 0.50 1.00", "Lamp post", "Say \"two\" words"}))
}
// A movie of 2 seconds with a tone: Windows can read what it wrote.
static void movies() {
    const fs::path file = "Test movie.mp4", sound = "Test movie.m4a";
    {
        Movie m(file, 320, 180);
        std::vector<uint32_t> pixels(320 * 180, 0xffff8020u);
        std::vector<float> tone(735 * 2);
        for (int i = 0; i < 120; i++) {
            for (int k = 0; k < 735; k++)
                tone[size_t(k) * 2] = tone[size_t(k) * 2 + 1] = .4f * std::sin(float(i * 735 + k) * .06f);
            m.picture(pixels.data(), 320 * 4), m.sound(tone.data(), 735);
        }
        CHECK(m.pictures() == 120)
        m.finish();
    }
    fs::rename(file, sound);
    const auto heard = loadSound(sound).samples;
    fs::remove(sound);
    int most = 0;
    for (size_t i = heard.size() / 4; i < heard.size() / 2; i++)
        most = std::max(most, std::abs(int(heard[i])));
    std::cout << heard.size() / 2 / 44100. << " s, loudest " << most << "\n";
    CHECK(heard.size() / 2 > 44100 * 19 / 10 && heard.size() / 2 < 44100 * 23 / 10 && most > 10000 && most < 16000)
}
// A camera looks at a thing that moves, and the view goes from one camera to another.
static void cameras() {
    auto [physics, parts] = Playing({.objects = {holder("Car", {{"Camera", {{"on", 0}}}}, {0, 0, 10}), holder("First", {{"Camera", {{"follow", 0}, {"soft", .1f}}, "", "Car"}}, {0, 4, 0}),
                                                 holder("Second", {{"Camera", {{"follow", 1}, {"soft", 0}, {"blend", 1}, {"channel", 5}, {"angle", 30}}, "", "Car"}}, {8, 0, 0})}});
    auto run = [&](int steps) {
        std::optional<Camera> seen;
        for (int i = 0; i < steps; i++)
            parts.step(1 / 60.f, nullptr), seen = parts.view(nullptr, 0, 0, 70, 1.6f);
        return *seen;
    };
    auto looks = [](const Camera& c, Vec3 at) { return dot(unit(c.target - c.eye), unit(at - c.eye)); };
    CHECK(looks(run(60), {0, 0, 10}) > .9999f)
    CHECK(std::abs(run(1).up.x) < 1e-3f)
    parts.move(0, {20, 0, 10}, {});
    const auto late = looks(run(2), {20, 0, 10});
    CHECK(late < .99f && looks(run(60), {20, 0, 10}) > .9999f && std::abs(dot(run(1).up, unit(Vec3{10, 0, -20}))) < 1e-3f)
    parts.send(5, true);
    const auto half = run(31);
    std::cout << "half way " << half.eye.x << " " << half.eye.y << " " << half.fov;
    CHECK(half.eye.x > 5 && half.eye.x < 23 && half.eye.y > 1 && half.eye.y < 3 && half.fov > 35 && half.fov < 55)
    const auto there = run(60);
    std::cout << ", at the end " << there.eye.x << " " << there.eye.y << "\n";
    CHECK(length(there.eye - Vec3{28, 0, 0}) < .01f || length(there.eye - Vec3{8, 0, 0}) < .01f)
    parts.move(0, {25, 0, 10}, {});
    CHECK(std::abs(run(2).eye.x - there.eye.x - 5) < .01f)
}
// Two computers in one program, with a bad line between them.
static void matches() {
    Level l{.objects = {flatFloor(60), holder("Guest", {{"SecondPlayer"}}, {5, 0, 0}),
                 thing("Box", {5, .5f, 3}, {1, 1, 1}, Body::Dynamic), holder("Menu", {{"Canvas"}}),
                 holder("Lamp", {{"Toggle", {{"channel", 7}}}})}};
    l.objects[4].parent = 3;
    l.validate();
    struct Side {
        Level level;
        std::optional<Physics> physics;
        std::optional<Components> parts;
        std::optional<Character> body;
        Vec3 velocity{}, home{0, .1f, 0};
        size_t steps = 0;
        void enter(const Progress* p) {
            body.reset(), parts.reset(), physics.reset();
            physics.emplace(level);
            if (p)
                placeBodies(*physics, level, *p);
            parts.emplace(*physics, p ? p->kept : std::map<std::string, float>{}, p ? &p->own.memory : nullptr);
            body.emplace(*physics, p ? p->feet : home), velocity = {}, steps = 0;
        }
        void step(Match& match, const PlayTurn& t) {
            playTurn({*physics, *parts, *body, nullptr, velocity, home}, t, 1 / 60.f);
            if (++steps % PlayRecord::rate == 0)
                match.check(sumOf(*physics, *parts));
        }
    } host{l}, guest{l};
    host.enter(nullptr);
    Match a("Test 1", "Here", 1, 27145), b("Test 1", "127.0.0.1:27145"), wrong("Test 2", "127.0.0.1:27145");
    a.trouble({.2f, .05, .02}), b.trouble({.2f, .05, .02});
    double now = 1;
    int began = 0, most = 0;
    PlayMoment there;
    std::vector<ScreenTouch> clicks;
    auto run = [&](int frames) {
        for (int i = 0; i < frames; i++, now += 1 / 60.) {
            a.update(now), b.update(now), wrong.update(now);
            if (a.somebodyWaits()) {
                const auto text = progressOf("game.level", l.objects.size(), *host.physics, *host.parts, nullptr);
                auto p = text;
                p.feet = host.body->feet(), p.home = host.home, p.kept = host.parts->kept();
                const auto sent = p.text();
                a.state(sent);
                const auto again = Progress::read(sent);
                host.enter(&again);
            }
            host.step(a, a.turn({.ahead = -.5f}, {}));
            if (auto text = b.begin()) {
                const auto p = Progress::read(*text);
                guest.enter(&p), began++;
            }
            b.say(there, std::exchange(clicks, {}));
            for (int k = 0; k < 3; k++)
                if (auto t = b.next())
                    guest.step(b, *t);
            most = std::max(most, int(b.ready()));
        }
    };
    run(120);
    CHECK(began == 1 && b.number() == 1 && a.players() == 2 && b.players() == 2 && b.problem().empty() && wrong.problem().starts_with("The host has another"))
    there.ahead = 1, clicks = {{.object = 4, .clicks = 1, .value = 1}};
    run(150); // Into the box.
    there.ahead = 0;
    run(60);
    CHECK(guest.parts->position(2).z > 3.5f && host.parts->on(7) && guest.parts->on(7) && b.unused().size() < 20 && most < 60)
    PlayMoment none;
    while (guest.steps < host.steps) { // To the same step.
        now += 1 / 60., a.update(now), b.update(now), b.say(none, {});
        if (auto t = b.next())
            guest.step(b, *t);
        else
            a.turn(none, {});
        if (now > 60)
            break;
    }
    CHECK(sumOf(*host.physics, *host.parts) == sumOf(*guest.physics, *guest.parts) && began == 1)
    host.enter(nullptr), a.state(progressOf("game.level", l.objects.size(), *host.physics, *host.parts, nullptr).text()), now += 1;
    run(30), guest.parts->keep("odd", 1), run(400); // The host sees that they differ.
    CHECK(began == 3 && !guest.parts->kept().contains("odd"))
    { // Recorded play with a menu.
        l.objects[4].components = {{"Slider", {}, "", "power"}};
        l.objects.erase(l.objects.begin() + 1);
        for (auto& o : l.objects)
            o.parent -= o.parent > 0;
        PlayRecord r{.level = "a.level", .start = {0, .1f, 0}, .moments = std::vector<PlayMoment>(120, PlayMoment{.ahead = 1})};
        r.touches[60] = {{.object = 3, .value = .75f}};
        auto [physics, parts] = Playing(l);
        Character body(physics, r.start);
        Vec3 velocity{}, home{};
        for (size_t i = 0; i < r.moments.size(); i++) {
            playTurn({physics, parts, body, nullptr, velocity, home}, {{r.moments[i]}, i == 60 ? r.touches[60] : std::vector<ScreenTouch>{}}, float(FixedClock<>::step));
            if ((i + 1) % r.rate == 0)
                r.places.push_back(body.feet());
        }
        r.kept = parts.kept();
        CHECK(r.kept.at("power") == .75f)
        r.save("menu.play");
        auto again = PlayRecord::load("menu.play");
        CHECK(again.touches == r.touches && checkPlay(again, l).empty())
        auto more = l; // With other objects before the menu, the touch still finds it.
        more.objects.insert(more.objects.begin(), 2, {.name = "New", .model = ""});
        for (auto& o : more.objects)
            o.parent += o.parent < 0 ? 0 : 2;
        CHECK(!checkPlay(again, more).empty()) // Without the names, as older files are.
        r.meet(l), r.touches[70] = {{.object = l.objects.size() + 2}}, r.save("menu.play"); // The second one is on the screen of a talk.
        auto named = PlayRecord::load("menu.play");
        CHECK(named.names == r.names && checkPlay(named, more).empty())
        named.fit(more);
        CHECK(named.touches[60][0].object == 5 && named.touches[70][0].object == more.objects.size() + 2)
        again.touches.clear();
        CHECK(checkPlay(again, l).find("power") != std::string::npos)
    }
}
// Two players over IPv6, far from each other: the ground under each of them is there on both computers.
static void matchFar() {
    const auto root = freshFolder("match-far");
    Level{.objects = {flatFloor(40)}}.save(root / "far.level");
    Level l{.objects = {thing("Road", {0, -.5f, 25}, {6, 1, 80}, Body::Fixed), holder("Guest", {{"SecondPlayer"}}, {0, 0, 55}),
                 holder("Far", {{"Region", {{"distance", 40}}, "match-far/far.level"}}, {0, 0, 85})}};
    l.validate();
    std::optional<PlayWorld> host, guest;
    host.emplace(l, Vec3{0, .1f, 0});
    Match a("Test 1", "Here", 1, 27146), b("Test 1", "[::1]:27146");
    double now = 1;
    size_t hosted = 0, done = 0, same = 0;
    std::map<size_t, uint64_t> sums;
    for (int i = 0; i < 1200; i++, now += 1 / 120.) {
        a.update(now), b.update(now);
        if (a.somebodyWaits())
            a.state("start"), host.emplace(l, Vec3{0, .1f, 0}), hosted = 0;
        host->step(a.turn({}, {})), sums[++hosted] = sumOf(host->sim, host->parts);
        if (b.begin())
            guest.emplace(l, Vec3{0, .1f, 0}), done = 0;
        b.say({.ahead = 1}, {});
        while (auto t = guest ? b.next() : std::nullopt)
            guest->step(*t), same += sumOf(guest->sim, guest->parts) == sums.at(++done);
    }
    CHECK(b.problem().empty() && a.players() == 2 && done > 1000 && same == done)
    for (auto* world : {&*host, &*guest}) {
        const auto at = world->parts.others().at(0).middle;
        std::cout << "guest at " << at.y << " " << at.z << ", host at " << world->body->feet().z << "\n";
        CHECK(world->regions.loaded() == 1 && at.z > 70 && at.y > .5f && length(world->body->feet()) < 1)
    }
    // A game in the network shows in the list.
    Match open("Test 3", "Here", 1);
    MatchFinder finder("Test 3");
    for (int i = 0; i < 50 && finder.found().empty(); i++, now += .1)
        finder.update(now), open.update(now), std::this_thread::sleep_for(std::chrono::milliseconds(2));
    for (int i = 0; i < 20; i++, now += .1)
        finder.update(now), open.update(now), std::this_thread::sleep_for(std::chrono::milliseconds(2));
    std::cout << finder.found().size() << " ways to the game, with an address of its own: " << !localAddress().empty() << "\n";
    CHECK(std::ranges::count(finder.found(), "127.0.0.1:27045", &MatchFinder::Found::address) == 1)
    // Addresses in all their forms. Nobody is at the port, but each finds its way.
    for (const char* where : {"::1", "[::1]", "127.0.0.1", "127.0.0.1:27146", "localhost", "localhost:27146"})
        CHECK(!rejects([&] { Match("Test 1", where); }))
    for (const char* where : {"", ":27146", "[]:27146", "no such computer"})
        CHECK(rejects([&] { Match("Test 1", where); }))
}
static void speech() { // A menu with keys: the words come in the right order, and only what is new. Then the voice of Windows itself, without sound.
    Level form;
    const auto menu = control(form, noParent, {"Canvas", {{"menu", 1}, {"key", 1}}});
    control(form, menu, {"Text", {{"y", -200}}, "", "Settings"});
    control(form, menu, {"Text", {{"x", -250}, {"y", -100}, {"width", 200}, {"height", 28}}, "", "Loudness"});
    control(form, menu, {"Slider", {{"y", -100}, {"value", .5f}}, "", "setting.sound"});
    control(form, menu, {"Toggle", {{"y", 0}, {"on", 1}}, "", "Subtitles"});
    const auto home = control(form, menu, {"Button", {{"y", 100}}});
    control(form, home, {"Image", {{"width", 40}, {"height", 40}}, "", "A house"});
    control(form, menu, {"Text", {{"y", 200}}, "", "Coins {coins}"});
    control(form, control(form, noParent, {"Canvas"}), {"Text", {{"y", 0}}, "", "A score that nobody asked for"});
    Page page(form);
    MenuReader reader;
    std::vector<std::string> said;
    std::map<std::string, std::string> other;
    auto turn = [&](ScreenInput in = {}) {
        page.turn(in);
        if (auto text = reader.next(page.view.words(page.parts.kept(), [&](auto& w) { return other.contains(w) ? other[w] : w; }), "of"); !text.empty())
            said.push_back(text);
    };
    turn(), turn();
    CHECK(said.empty())
    turn({.screen = true}), turn(), turn();
    CHECK(said == std::vector<std::string>{"Settings. Coins 0. Loudness. slider. 50 %. 1 of 3"})
    said.clear();
    turn({.across = 1}), turn();
    page.parts.keep("coins", 7), turn(), turn();
    turn({.along = 1}), turn(), turn({.accept = true}), turn();
    turn({.along = 1}), turn(), turn({.along = 1}), turn(), turn({.back = true}), turn();
    CHECK((said == std::vector<std::string>{"55 %", "Subtitles. switch. On. 2 of 3", "Off", "A house. button. 3 of 3", "Loudness. slider. 55 %. 1 of 3"}))
    other["slider"] = "reglage", said.clear();
    turn({.screen = true});
    CHECK(said.size() == 1 && said[0].find("reglage") != std::string::npos)
    MenuReader texts; // A new line in the same menu, as when people talk.
    CHECK(texts.next({"1", {"Ann: Hello"}, "Continue", "button", "", 1, 1}) == "Ann: Hello. Continue. button. 1 of 1")
    CHECK(texts.next({"1", {"Ann: Are you 5?"}, "Continue", "button", "", 1, 1}) == "Ann: Are you 5?" && texts.next({"1", {"Ann: Are you 6?"}, "Continue", "button", "", 1, 1}).empty())
    Voice nobody(0, "Name=Nobody Has This Voice");
    nobody.say("One"), nobody.say("Two", true);
    std::this_thread::sleep_for(std::chrono::milliseconds(700));
    CHECK(nobody.missing() && !nobody.speaks())
    Voice voice(0);
    std::string words;
    for (int i = 0; i < 40; i++)
        words += "This sentence is long and takes some seconds. ";
    auto wait = [&](float most) { // Seconds until it is silent.
        const auto began = std::chrono::steady_clock::now();
        auto spent = [&] { return std::chrono::duration<float>(std::chrono::steady_clock::now() - began).count(); };
        while (voice.speaks() && spent() < most)
            std::this_thread::sleep_for(std::chrono::milliseconds(20));
        return spent();
    };
    voice.say(words);
    const float first = wait(3);
    if (voice.missing())
        std::cout << "No voice here, so stopping one is not tested\n";
    else {
        CHECK(first >= 3)
        voice.say("Yes");
        const float then = wait(10);
        CHECK(then < 5)
        voice.say(words), voice.stop();
        CHECK(wait(5) < 2)
        std::cout << "The second text stopped the first and was done after " << then << " s\n";
    }
}
// A cup holds a ball, a ball rolls between the legs of a table, both stand, a group falls with all that is in it, a large model is quick
// and comes from its file the next time, and an open mesh gives a body.
static void solidParts() {
    const auto root = freshFolder("parts-test");
    using Shape = std::vector<LitVertex>;
    auto quad = [](Shape& out, Vec3 a, Vec3 b, Vec3 c, Vec3 d) {
        for (auto p : {a, b, c, a, c, d}) {
            LitVertex v{};
            v.pos = p, out.push_back(v);
        }
    };
    auto box = [&](Shape& out, Vec3 l, Vec3 h) {
        quad(out, l, {l.x, h.y, l.z}, {h.x, h.y, l.z}, {h.x, l.y, l.z}), quad(out, {l.x, l.y, h.z}, {h.x, l.y, h.z}, h, {l.x, h.y, h.z});
        quad(out, l, {h.x, l.y, l.z}, {h.x, l.y, h.z}, {l.x, l.y, h.z}), quad(out, {l.x, h.y, l.z}, {l.x, h.y, h.z}, h, {h.x, h.y, l.z});
        quad(out, l, {l.x, l.y, h.z}, {l.x, h.y, h.z}, {l.x, h.y, l.z}), quad(out, {h.x, l.y, l.z}, {h.x, h.y, l.z}, h, {h.x, l.y, h.z});
    };
    auto write = [&](const char* name, const Shape& mesh) {
        std::string text;
        for (auto& v : mesh)
            text += std::format("v {} {} {}\n", v.pos.x, v.pos.y, v.pos.z);
        for (size_t i = 1; i <= mesh.size(); i += 3)
            text += std::format("f {} {} {}\n", i, i + 1, i + 2);
        writeFile(root / name, text);
        return (root / name).string();
    };
    auto turned = [](float r, float y, int k, int n) { return Vec3{r * std::cos(2 * pi * float(k) / float(n)), y, r * std::sin(2 * pi * float(k) / float(n))}; };
    Shape cup, bowl, table, tube;
    for (int k = 0, n = 32; k < n; k++) {
        auto at = [&](float r, float y, int d) { return turned(r, y, k + d, n); };
        quad(cup, at(.5f, 0, 0), at(.5f, 1, 0), at(.5f, 1, 1), at(.5f, 0, 1)), quad(cup, at(.42f, .1f, 1), at(.42f, 1, 1), at(.42f, 1, 0), at(.42f, .1f, 0));
        quad(cup, at(.42f, 1, 1), at(.5f, 1, 1), at(.5f, 1, 0), at(.42f, 1, 0)), quad(cup, {0, 0, 0}, at(.5f, 0, 0), at(.5f, 0, 1), {0, 0, 0}), quad(cup, {0, .1f, 0}, at(.42f, .1f, 1), at(.42f, .1f, 0), {0, .1f, 0});
        quad(bowl, at(.5f, 0, 0), at(.5f, 1, 0), at(.5f, 1, 1), at(.5f, 0, 1)); // Without a bottom, and without thickness.
    }
    box(table, {-.6f, .7f, -.6f}, {.6f, .8f, .6f});
    for (float x : {-.55f, .45f})
        for (float z : {-.55f, .45f})
            box(table, {x, 0, z}, {x + .1f, .7f, z + .1f});
    for (int a = 0; a < 250; a++) // A ring with 50,000 triangles.
        for (int b = 0; b < 100; b++) {
            auto at = [&](int i, int k) {
                const float r = .7f + .3f * std::cos(2 * pi * float(k) / 100);
                return Vec3{r * std::cos(2 * pi * float(i) / 250), .3f * std::sin(2 * pi * float(k) / 100), r * std::sin(2 * pi * float(i) / 250)};
            };
            quad(tube, at(a, b), at(a, b + 1), at(a + 1, b + 1), at(a + 1, b));
        }
    const auto cupFile = write("cup.obj", cup), tableFile = write("table.obj", table), tubeFile = write("tube.obj", tube), bowlFile = write("bowl.obj", bowl);
    for (auto& [file, few, many] : {std::tuple{cupFile, size_t(6), size_t(16)}, {tableFile, size_t(5), size_t(8)}, {tubeFile, size_t(6), size_t(16)}, {bowlFile, size_t(4), size_t(16)}}) {
        std::shared_ptr<const ConvexParts> parts;
        const double once = milliseconds([&] { parts = partsOfModel(file); }) / 1000;
        std::cout << "  " << fs::path(file).filename().string() << ": " << parts->parts.size() << " parts in " << once << " s\n";
        CHECK(parts->parts.size() >= few && parts->parts.size() <= many && once < 5 && fs::exists(partsFile(file)))
    }
    CHECK(partsOfModel(cupFile, 5)->parts.size() <= 5 && partsOfModel(cupFile)->most == 5 && partsOfModel(cupFile, ConvexParts::normal)->most == 16)
    writeFile(partsFile(bowlFile), "PARTS1 16 1 5\n9999999"); // Damaged, and of another mesh.
    Level level;
    add(level, flatFloor(40));
    auto inParts = [&](const char* name, const std::string& model, Vec3 at, float size = 1) {
        auto o = thing(name, at, {size, size, size}, Body::Dynamic);
        o.model = model, o.collider = Collider::Parts;
        return add(level, o);
    };
    const auto cupAt = inParts("Cup", cupFile, {0, .3f, 0}), ball = add(level, ballOf({.1f, 2, 0}, .5f));
    const auto tableAt = inParts("Table", tableFile, {5, .2f, 0}, 2), roller = add(level, ballOf({5, .4f, -4}, .8f));
    const auto open = inParts("Bowl", bowlFile, {-5, .5f, 0}), ring = inParts("Ring", tubeFile, {-9, 1, 0}), through = add(level, ballOf({-9, 3, 0}, .5f));
    const auto group = inParts("Group", "", {9, 1, 0}); // A table of two objects.
    add(level, thing("Foot", {0, -3, 0}, {.5f, 5, .5f}), add(level, thing("Top", {0, 1, 0}, {2, .2f, 2}), group));
    level.validate();
    CHECK(!colliderEdges(level, group).empty() && !colliderEdges(level, cupAt).empty())
    std::optional<Physics> physics;
    const double start = milliseconds([&] { physics.emplace(level); }) / 1000;
    std::cout << "  all bodies in " << start << " s\n";
    CHECK(start < 1)
    auto pose = physics->pose(roller);
    pose.velocity = {0, 0, 3}, physics->pose(roller, pose);
    steps(*physics, 480);
    auto at = [&](size_t i) { return physics->pose(i).position; };
    auto upright = [&](size_t i) { return physics->matrices()[i].m[5] / level.objects[i].transform.scale.y > .999f; };
    for (size_t i = 1; i <= group; i++)
        std::cout << "  " << level.objects[i].name << " " << at(i).x << " " << at(i).y << " " << at(i).z << "\n";
    CHECK(upright(cupAt) && std::abs(at(cupAt).y) < .03f)
    CHECK(std::abs(at(ball).y - .35f) < .05f && std::hypot(at(ball).x - at(cupAt).x, at(ball).z - at(cupAt).z) < .2f)
    CHECK(upright(tableAt) && std::abs(at(tableAt).y) < .03f && std::abs(at(tableAt).x - 5) < .05f)
    CHECK(at(roller).z > 3 && std::abs(at(roller).x - 5) < .3f && std::abs(at(roller).y - .4f) < .03f)
    CHECK(std::abs(at(ring).y - .3f) < .05f && std::abs(at(through).y - .25f) < .05f) // Through the hole, down to the ground.
    CHECK(at(open).y > -.1f && at(open).y < .6f)
    CHECK(upright(group) && std::abs(at(group).y - .1f) < .02f) // The foot goes from .9 down to -.1.
    level.objects.resize(group + 1);
    CHECK(rejects([&] { Physics empty(level); }))
    fs::remove_all(root);
}
// Ground of cells: a tunnel is dug, walked through, saved and found again, bodies fall into a crater, fills leave the player free, the pieces
// stay closed, and a crater in a large ground is quick.
static void voxels() {
    auto ground = [](Vec3 size, std::map<std::string, float> values) {
        return thing("Ground", {}, size, Body::Fixed, {{"Voxels", std::move(values)}});
    };
    auto closed = [](const Voxels& v) { // Each side of each triangle has another one beside it.
        std::map<std::array<int, 6>, int> sides;
        auto of = [&](Vec3 p) { return std::array<int, 3>{int(std::lround(p.x / v.size * 4096)), int(std::lround(p.y / v.size * 4096)), int(std::lround(p.z / v.size * 4096))}; };
        const auto mesh = v.mesh(-1);
        for (size_t i = 0; i < mesh.size(); i += 3)
            for (size_t k = 0; k < 3; k++) {
                const auto a = of(mesh[i + k].pos), b = of(mesh[i + (k + 1) % 3].pos);
                if (a != b)
                    sides[{a[0], a[1], a[2], b[0], b[1], b[2]}]++, sides[{b[0], b[1], b[2], a[0], a[1], a[2]}]--;
            }
        return !mesh.empty() && std::ranges::all_of(sides, [](auto& s) { return s.second == 0; });
    };
    for (float look : {0.f, 1.f}) {
        Level level{.objects = {ground({40, 16, 40}, {{"look", look}, {"cell", .5f}, {"hills", 0}, {"ground", .75f}, {"top", 1}}), ballOf({12, 4.6f, 12})}};
        auto [physics, parts] = Playing(level);
        CHECK(parts.running() == 1)
        if (look == 0)
            CHECK(closed(*parts.voxels().at(0)))
        frames(parts, 60);
        CHECK(std::abs(physics.pose(1).position.y - 4.5f) < .06f) // The box goes from -8 to 8, and three quarters are 4.
        const auto top = parts.cell({0, 7, 0}, {0, -1, 0}, 20), wrong = parts.cell({12, 7, 12}, {0, -1, 0}, 20);
        CHECK(top && top->object == 0 && top->material == 0 && std::abs(top->point.y - 4) < .05f && std::abs(top->middle.y - 3.75f) < .01f && std::abs(top->beside.y - 4.25f) < .01f && !wrong)
        const auto side = parts.cell({-23, 1, 0}, {1, 0, 0}, 8);
        CHECK(side && std::abs(side->point.x + 20) < .05f && side->normal.x < -.9f && std::abs(side->middle.x + 19.75f) < .01f)
        // A tunnel of 24 m from an open end, 3 m wide.
        float taken = 0;
        for (float x = -14; x <= 10; x += .5f)
            for (float m : parts.dig({x, 1, 0}, 1.5f))
                taken += m;
        CHECK(std::abs(taken - (pi * 2.25f * 24 + pi * 4.5f)) < taken * .16f)
        parts.dig({-14, 3.5f, 0}, 3);
        CHECK(look > 0 || closed(*parts.voxels().at(0)))
        auto walk = [&](Physics& p, Components& c) {
            Character body(p, {-13, .2f, 0});
            Vec3 speed{};
            for (int i = 0; i < 60 * 9; i++) {
                speed = {body.feet().x < 9 ? 3.f : 0.f, body.grounded() ? -.5f : speed.y - 10 / 60.f, 0};
                c.step(1 / 60.f, &body);
                body.move(speed, 1 / 60.f);
            }
            return body.feet();
        };
        const auto end = walk(physics, parts);
        std::cout << "  walked to " << end.x << " " << end.y << ", " << taken << " m3\n";
        CHECK(end.x > 8.5f && end.y > -1 && end.y < .3f)
        const auto memory = parts.memory({0, 1});
        // The ball falls into a crater, also when it sleeps.
        frames(parts, 120);
        parts.dig({12, 4, 12}, 3);
        frames(parts, 180);
        CHECK(physics.pose(1).position.y < 2.3f && physics.pose(1).position.y > 1)
        // Filled, but not where the ball is. It is still there after that.
        const auto filled = parts.fill({12, 3, 12}, 3, 3);
        std::cout << "  filled " << filled[0] << " " << filled[1] << " " << filled[2] << " " << filled[3] << "\n";
        CHECK(filled[3] > 30 && filled[0] + filled[1] + filled[2] < filled[3] * .15f) // Those of the cells at the edge, which were there in part.
        frames(parts, 60);
        CHECK(physics.pose(1).position.y > .9f && physics.pose(1).position.y < 2.5f)
        // The same tunnel after a load, and no crater.
        auto [other, again] = Playing(level);
        CHECK(again.voxels().at(0)->ground({0, 1, 0}))
        auto loaded = again.memory({0, 1});
        loaded.saved = memory.saved;
        again.hold(loaded), again.remove({0, 1});
        auto copy = level;
        other.add({0, 1}, copy), again.add({0, 1}, copy, &loaded);
        CHECK(!again.voxels().at(0)->ground({0, 1, 0}) && again.voxels().at(0)->ground({12, 3, 12}))
        const auto same = walk(other, again);
        CHECK(length(same - end) < .05f)
        // The text of a component has the same changes, and one of another size is left out.
        auto& now = *again.voxels().at(0);
        auto edited = level.objects[0];
        edited.components[0].text = Voxels::text(now.changes(*Voxels::of(level.objects[0])));
        const auto read = Voxels::of(edited);
        CHECK(read->solid == now.solid && read->kind == now.kind)
        edited.components[0].values["cell"] = 1;
        CHECK(Voxels::of(edited)->ground({0, 1, 0}))
        // One cell comes and goes.
        const auto spot = again.cell({-5, 7, -5}, {0, -1, 0}, 20);
        CHECK(spot && !now.ground(spot->beside) && std::abs(again.fill(spot->beside, 0, 2)[2] - .125f) < .07f && again.voxels().at(0)->ground(spot->beside))
        CHECK(again.cell({-5, 7, -5}, {0, -1, 0}, 20)->material == 2 && again.dig(spot->beside, 0)[2] > .05f && !again.voxels().at(0)->ground(spot->beside))
    }
    Level large{.objects = {ground({64, 32, 64}, {{"cell", .5f}, {"caves", .5f}, {"veins", .3f}})}};
    std::optional<Playing> game;
    std::cout << "  128 x 64 x 128 cells begin in " << milliseconds([&] { game.emplace(large); }) << " ms\n";
    auto& parts = game->parts;
    CHECK(closed(*parts.voxels().at(0)))
    std::vector<double> times;
    for (int i = 0; i < 25; i++) {
        const auto place = parts.cell({float(i % 5) * 9 - 18, 15, float(i / 5) * 9 - 18}, {0, -1, 0}, 40);
        CHECK(place)
        times.push_back(milliseconds([&] { parts.dig(place->point, 3); }));
    }
    std::ranges::sort(times);
    std::cout << "  a crater of 3 m takes " << times[12] << " ms, at most " << times.back() << "\n";
    CHECK(times[12] < 6)
    CHECK(closed(*parts.voxels().at(0)))
    large.objects[0].components[0].values["cell"] = .1f;
    CHECK(rejects([&] { Voxels::of(large.objects[0]); }))
}
// A script names its variables once: they make its fields, take what the level has, can change, go into a saved game, and come back
// after a new build that has others.
static void variables() {
    struct Old : Behaviour {
        float speed = 2, fuel = 5;
        int kind = 1, count = 0;
        bool loud = false;
        Color glow{0xff8000};
        std::string title = "Hello", target;
        Vec3 home{1, 2, 3};
        void inspect(Values& v) override {
            v("speed", speed, 0, 10, "Meters per second"), v("kind", kind, 0, 2, "Which", "A\0B\0C\0"), v("loud", loud, "It is heard");
            v("glow", glow, "Its light"), v("title", title, "What it says"), v.object("target", target, "Goes there");
            v("fuel", fuel), v("count", count), v("home", home), v("shown", title + "!");
        }
        void update(float) override { count++, fuel -= .5f; }
    };
    struct New : Old { // The next build: a variable more in front, one with another kind, and another default.
        float heat = 7;
        New() { speed = 3; }
        void inspect(Values& v) override {
            float parts = float(count);
            v("speed", speed, 0, 10, "Meters per second"), v("title", title, "What it says"), v("loud", loud, "It is heard");
            v("heat", heat), v("fuel", fuel), v("count", parts), v("home", home);
        }
    };
    const auto before = componentTypes().size();
    registerComponent(scriptOf<Old>("VariableTest", "Help", ComponentType::Needs::Still));
    const auto& type = *findComponent("VariableTest");
    using Kind = ComponentType::Field::Kind;
    CHECK(type.fields.size() == 6 && type.needs == ComponentType::Needs::Still && type.fields[0].value == 2 && type.fields[0].high == 10 && !type.fields[0].whole)
    CHECK(type.fields[1].whole && type.fields[1].choices && type.fields[2].whole && type.fields[2].high == 1 && type.fields[3].kind == Kind::Color && type.fields[3].value == 0xff8000)
    CHECK(type.fields[4].kind == Kind::Words && type.fields[4].words == "Hello" && type.fields[5].kind == Kind::Object && type.fields[5].help == "Goes there")
    Level level;
    Object o;
    o.name = "Lamp", o.components = {{"VariableTest", {{"speed", 4}, {"glow", 0x0000ff}}, "", "", {{"title", "Bye"}}}};
    add(level, o);
    auto valueOf = [](Components& parts, const char* name) {
        for (auto& v : parts.values(0, 0))
            if (v.name == name)
                return v.text();
        return std::string("none");
    };
    auto change = [](Components& parts, const char* name, Vec3 to, std::string words = {}) {
        for (auto v : parts.values(0, 0))
            if (v.name == name)
                v.now = to, v.words = words, parts.change(0, 0, v);
    };
    std::map<std::pair<size_t, size_t>, Components::Live> live;
    Components::Memory saved;
    {
        auto [physics, parts] = Playing(level);
        CHECK(valueOf(parts, "speed") == "4" && valueOf(parts, "glow") == "0 0 1" && valueOf(parts, "title") == "Bye" && valueOf(parts, "shown") == "Bye!" && valueOf(parts, "kind") == "1")
        CHECK(parts.live().at({0, 0}).values.size() == 4) // No setting is changed.
        steps(parts, 4);
        change(parts, "speed", {99, 0, 0}), change(parts, "kind", {2, 0, 0}), change(parts, "title", {}, "New"), change(parts, "home", {4, 5, 6});
        CHECK(valueOf(parts, "speed") == "10" && valueOf(parts, "kind") == "2" && valueOf(parts, "fuel") == "3")
        live = parts.live(), saved = parts.memory({0});
        CHECK(live.at({0, 0}).values.size() == 7 && saved.saved.at(0).size() == 6) // Fuel, count, home and the sign of their names.
    }
    auto again = [&](std::vector<float> values) { // As a saved game. The settings are those of the level.
        auto memory = saved;
        memory.saved[0] = std::move(values);
        Physics physics(level);
        Components parts(physics, {}, &memory);
        CHECK(valueOf(parts, "speed") == "4")
        return valueOf(parts, "fuel") + "|" + valueOf(parts, "count") + "|" + valueOf(parts, "home");
    };
    const auto all = saved.saved[0];
    CHECK(again(all) == "3|4|4 5 6" && again({3, 4, 4, 5, 6}) == "3|4|4 5 6" && again({3, 4}) == "5|0|1 2 3" && again({3, 4, 4, 5, 6, 1}) == "5|0|1 2 3")
    keepComponents(before);
    registerComponent(scriptOf<New>("VariableTest", "Help"));
    CHECK(again(all) == "5|0|1 2 3") // A saved game of other variables: anew.
    {
        auto [physics, parts] = Playing(level);
        parts.recall(live);
        CHECK(valueOf(parts, "fuel") == "3" && valueOf(parts, "home") == "4 5 6" && valueOf(parts, "heat") == "7" && valueOf(parts, "count") == "0")
        CHECK(valueOf(parts, "speed") == "10" && valueOf(parts, "title") == "New" && valueOf(parts, "loud") == "0")
        live.at({0, 0}).object = "Another", change(parts, "fuel", {1, 0, 0}), parts.recall(live);
        CHECK(valueOf(parts, "fuel") == "1")
    }
    keepComponents(before);
}
// Named values are read and changed, a stop comes at the exact step, a script that throws stops time, and the slow type is first in the costs.
static void inspection() {
    static float held = 0;
    struct Tank : Behaviour {
        float fuel = 1;
        int step = 0;
        bool empty = false;
        Vec3 home{1, 2, 3};
        explicit Tank(const Component&) {}
        void update(float) override {
            held = fuel += .25f, step++;
            if (empty)
                throw std::runtime_error("nothing left");
        }
        void inspect(Values& v) override { v("fuel", fuel), v("step", step), v("empty", empty), v("home", home); }
    };
    struct Slow : Behaviour {
        explicit Slow(const Component&) {}
        void update(float) override {
            for (const auto until = std::chrono::steady_clock::now() + std::chrono::microseconds(200); std::chrono::steady_clock::now() < until;)
                ;
        }
    };
    const auto before = componentTypes().size();
    registerComponent({.name = "TankTest", .make = makeBehaviour<Tank>}), registerComponent({.name = "SlowTest", .make = makeBehaviour<Slow>});
    Level level;
    for (auto [name, type] : {std::pair{"Car", "TankTest"}, {"Stone", "SlowTest"}, {"Ball", ""}}) {
        auto o = ballOf({float(level.objects.size()) * 4, 100, 0});
        o.name = name;
        if (*type)
            o.body = Body::None, o.components = {{type}};
        add(level, o);
    }
    auto [physics, parts] = Playing(level);
    auto run = [&](int most) {
        for (int i = 1; i <= most; i++) {
            parts.step(1 / 120.f);
            if (const auto why = parts.stopped(); !why.empty())
                return std::cout << "  step " << i << ": " << why << "\n", i;
        }
        return 0;
    };
    const auto values = parts.values(0, 0);
    CHECK(values.size() == 4 && values[0].name == "fuel" && values[0].now.x == 1 && values[1].kind == Value::Kind::Whole && values[2].kind == Value::Kind::Switch && values[3].now.z == 3)
    CHECK(parts.values(2, 0).empty() && parts.values(0, 5).empty())
    parts.change(0, 0, {Value::Kind::Number, "fuel", {10, 0, 0}});
    CHECK(run(1) == 0 && held == 10.25f)
    parts.watch({Stop::parse("fuel of Car > 12")}, false);
    CHECK(run(100) == 8 && held == 12.25f && run(100) == 0) // Only once.
    parts.change(0, 0, {Value::Kind::Number, "fuel", {11, 0, 0}});
    CHECK(run(100) == 5) // And again when it passes the limit again: 11.25, .5, .75, 12, 12.25.
    parts.watch({Stop::parse("home.y of Car = 5"), Stop::parse(" speed of  Ball > 20 ")}, true);
    const int fell = run(1000); // The ball has fallen for a second and a half already.
    CHECK(fell > 0 && std::abs(engine::length(physics.pose(2).velocity) - 20) < .3f)
    parts.change(0, 0, {Value::Kind::Place, "home", {1, 5, 3}});
    CHECK(run(2) == 1)
    parts.change(0, 0, {Value::Kind::Switch, "empty", {1, 0, 0}});
    CHECK(run(2) == 1 && parts.running() == 1)
    auto fails = [](auto call) {
        try {
            call();
        } catch (const std::invalid_argument&) {
            return true;
        }
        return false;
    };
    for (auto text : {"speed", "speed of Ball", "speed of Ball > ten", "of Ball > 1", "speed of Ball > 1 2"})
        CHECK(fails([&] { Stop::parse(text); }))
    CHECK(fails([&] { parts.watch({Stop::parse("speed of Nobody > 1")}, false); }) && fails([&] { parts.watch({Stop::parse("taste of Ball > 1")}, false); }))
    parts.watch({}, false), parts.measure(true);
    run(50);
    const auto costs = parts.costs();
    CHECK(costs.size() == 1 && costs[0].type == "SlowTest" && costs[0].count == 1 && costs[0].mean > .19f && costs[0].mean < 1 && costs[0].worst >= costs[0].mean)
    keepComponents(before);
}
static void searching() {
    auto better = [](const char* query, const char* a, const char* b) { return searchScore(query, a) > searchScore(query, b); }; // None is the lowest.
    CHECK(better("rot", "Rotate tool", "Brain of the robot") && better("scripts", "Scripts", "Build scripts"))
    CHECK(searchScore("reslay", "Reset layout") && searchScore("tool rot", "Rotate tool") && searchScore("ROTATE", "Rotate tool") && searchScore("", "Any") == 0)
    CHECK(better("rotate tool", "Rotate tool", "Tool to rotate"))
    CHECK(searchScore("maximise view", "Maximize viewport") && !searchScore("max viewportq", "Mixer") && !searchScore("zz", "Rotate tool") && !searchScore("q", "Rotate tool"))
    CHECK(better("door", "Levels/Door.glb", "Doors/Readme.png") && !searchScore("roo", "Rot")) // The name of the file counts more than its folder.
    CHECK(!searchScore("rotate rotate", "Rotate tool")) // Two words cannot share letters.
    const int scores[]{200, 190, 20, 8};
    CHECK(searchCut(scores) == 30 && searchCut({}) == 0 && searchCut(std::array{8}) == 8)
}
static void stlFiles() {
    const auto root = freshFolder("stl");
    // One side of a roof, seen from above. Z is up in the file.
    write(root / "words.stl", "solid roof\n facet normal 0 0 1\n  outer loop\n   vertex 0 0 5\n   vertex 2 0 5\n   vertex 0 1 5e0\n  endloop\n endfacet\nendsolid\n");
    const auto seen = readModel((root / "words.stl").string());
    CHECK(seen.size() == 3 && near(seen[0].pos, {0, 5, 0}) && near(seen[1].pos, {0, 5, 1}) && near(seen[2].pos, {2, 5, 0}) && near(seen[0].normal, {0, 1, 0}))
    CHECK(near(unit(cross(seen[1].pos - seen[0].pos, seen[2].pos - seen[0].pos)), {0, 1, 0})) // The front is up too.
    const auto binary = [](std::string title, uint32_t count, std::vector<float> numbers, size_t less = 0) {
        title.resize(80);
        title.append(reinterpret_cast<const char*>(&count), 4).append(reinterpret_cast<const char*>(numbers.data()), numbers.size() * 4).append(2, 0);
        return title.substr(0, title.size() - less);
    };
    const std::vector<float> roof{0, 0, 0, 0, 0, 5, 2, 0, 5, 0, 1, 5}; // Without a normal.
    for (auto title : {"made by a printer", "solid but binary"}) {
        write(root / "bytes.stl", binary(title, 1, roof)), fs::last_write_time(root / "bytes.stl", fs::file_time_type::clock::now() + std::chrono::seconds(title[0]));
        const auto same = readModel((root / "bytes.stl").string());
        CHECK(same.size() == 3 && near(same[2].pos, seen[2].pos) && near(same[0].normal, {0, 1, 0}))
    }
    write(root / "print.stl", "solid\nfacet normal 0 0 1\nvertex 0 0 0\nvertex 50 0 0\nvertex 0 20 0\nendfacet\n");
    CHECK(near(readModel((root / "print.stl").string())[2].pos, {.05f, 0, 0}, 1e-5f)) // Millimeters.
    for (auto [name, bytes] : {std::pair{"short.stl", binary("cut", 1, roof, 1)}, {"many.stl", binary("many", 4000000000u, roof)}, {"empty.stl", std::string()}, {"none.stl", std::string("solid x\nendsolid\n")},
                               {"two.stl", std::string("solid\nfacet normal 0 0 1\nvertex 0 0 0\nvertex 1 0 0\nendfacet\n")}, {"letters.stl", std::string("solid\nfacet normal 0 0 1\nvertex a b c\n")}}) {
        write(root / name, bytes);
        CHECK(rejects([&] { readModel((root / name).string()); }))
    }
    CHECK(previewLevel(root / "words.stl").objects.size() == 1 && assetFolder("a.STL") == "Models")
}
static void copyNames() {
    Level level;
    level.objects.resize(3);
    level.objects[0].name = "Box", level.objects[1].name = "Box (2)", level.objects[2].name = "Tree copy (x)";
    auto clone = [&](std::vector<int> from) {
        const auto made = duplicateObjects(level, from);
        nameCopies(level, made);
        return level.objects[size_t(made.back())].name;
    };
    CHECK(clone({0}) == "Box copy" && clone({0}) == "Box copy (1)" && clone({3}) == "Box copy (2)" && clone({4}) == "Box copy (3)")
    CHECK(clone({1}) == "Box (2) copy" && clone({0, 0, 1}) == "Box (2) copy (1)" && level.objects[size_t(level.objects.size() - 2)].name == "Box copy (4)")
}
static void colors() {
    CHECK(readColor("tomato") == 0xff6347u && readColor("DarkSlateGray") == 0x2f4f4fu && readColor("black") == 0u)
    CHECK(readColor("#15BDD2") == 0x15bdd2u && readColor("#f80") == 0xff8800u && readColor("#000") == 0u)
    for (auto text : {"", "#", "#12345", "#12345g", "#-12", "#ff", "15bdd2", "tomat", "#1234567"})
        CHECK(!readColor(text))
}
static void sums() {
    auto is = [](const char* text, double want) {
        const auto got = calculate(text);
        return got && std::abs(*got - want) < 1e-9;
    };
    CHECK(is("2+3*4", 14) && is("(2 + 3) * 4", 20) && is("10-4-3", 3) && is("12/4/3", 1) && is("7 % 4", 3) && is("1/4", .25))
    CHECK(is("-2**2", -4) && is("2**3*2", 16) && is("2*-3", -6) && is("3--2", 5) && is("+5", 5) && is(".5e1", 5) && is("--1", 1) && is("2 ** 3 ** 2", 64))
    CHECK(is("pi/2", 1.5707963267948966) && is("TAU", 6.283185307179586) && is("1.5", 1.5))
    for (auto text : {"", " ", "2+", "*3", "2 3", "(2", "2)", "()", "1/0", "2**-1", "two", "2x", "PIE", "1e999", "nan", "inf"})
        CHECK(!calculate(text))
    CHECK(!calculate(std::string(100000, '(')) && !calculate(std::string("1\xff", 2)))
}
// The black of a cutscene that closes as a circle, comes from the side or in strips.
static void blackShapes() {
    const auto q = Sequence::parse("length 9\nfade 0 0\nfade 2 1 circle\nfade 4 0 circle\nfade 5 1\n");
    CHECK(q.text().find("fade 2 1 circle\n") != std::string::npos && q.text().find("fade 5 1\n") != std::string::npos)
    CHECK(rejects([] { Sequence::parse("length 9\nfade 0 1 star\n"); }) && rejects([] { Sequence::parse("length 9\nfade 0 1 circle 2\n"); }))
    auto dark = [](const Sequence::Frame& f, float at) { // At this place of the stops, for a picture of 400 x 300.
        const auto stops = f.stops(400, 300);
        for (size_t k = 1; k < stops.size(); k++)
            if (at >= stops[k - 1].at && at <= stops[k].at)
                return mix(stops[k - 1].black, stops[k].black, (at - stops[k - 1].at) / std::max(stops[k].at - stops[k - 1].at, 1e-6f));
        return at < stops.front().at ? 0.f : 1.f;
    };
    CHECK(q.sample(1).shape == Sequence::Circle && q.sample(4.5f).shape == Sequence::Even)
    float last = 251;
    for (float t = 0; t <= 2; t += .25f) { // From the middle to a corner it is 250 pixels.
        float r = 0;
        while (r < 251 && dark(q.sample(t), r) < .5f)
            r++;
        CHECK(r <= last && (t > 0 || r == 251) && (t < 2 || r == 0))
        last = r;
    }
    const auto s = Sequence::parse("length 9\nfade 0 0\nfade 2 1 sweep\nfade 4 0 sweep\nfade 6 1 blinds\nfade 8 0 blinds\n");
    CHECK(s.text().find("fade 2 1 sweep\n") != std::string::npos && s.text().find("fade 8 0 blinds\n") != std::string::npos)
    CHECK(dark(s.sample(1), 50) == 1 && dark(s.sample(1), 350) == 0 && dark(s.sample(3), 50) == 0 && dark(s.sample(3), 350) == 1) // It goes on to the right.
    CHECK(dark(s.sample(.05f), 5) < .1f && dark(s.sample(1.95f), 395) > .9f)
    for (float t = 4.1f; t < 8; t += .1f) { // Twelve strips, each as black as the whole.
        float sum = 0, least = 1, most = 0;
        for (float at = .5f; at < 400; at++) {
            const float v = dark(s.sample(t), at);
            sum += v / 400;
            if (at > 200 && at < 233)
                least = std::min(least, v), most = std::max(most, v);
        }
        CHECK(std::abs(sum - s.sample(t).black) < .03f && least >= 0 && most <= 1)
        CHECK(std::abs(s.sample(t).black - .5f) > .3f || (least == 0 && most == 1))
    }
    CHECK(std::abs(q.sample(1).stops(400, 300)[1].at - q.sample(3).stops(400, 300)[1].at) < .5f) // It opens as it closed.
}
static void flowingKeys() { // A motion through a key, without a stop there.
    const std::string rest = " 0 0 turn 0 0 0 scale 1 1 1 ";
    auto k = Keyframes::parse("length 4\nkey 0 move 0" + rest + "smooth\nkey 1 move 1" + rest + "smooth\nkey 3 move 5" + rest + "smooth\nkey 4 move 5" + rest + "hold\n");
    auto speed = [&](float t) { return (k.sample(t + .01f).move.x - k.sample(t).move.x) / .01f; };
    CHECK(speed(.985f) < .2f && speed(1.005f) < .2f)
    k.flow(1);
    CHECK(speed(.985f) > .8f && std::abs(speed(.985f) - speed(1.005f)) < .15f * speed(1.005f) && std::abs(k.sample(1).move.x - 1) < 1e-4f)
    CHECK(speed(0) < .2f && speed(2.985f) < .2f) // The other ends are as they were.
    float last = 0;
    for (float t = 0; t <= 4; t += .05f) {
        const float x = k.sample(t).move.x;
        CHECK(x >= last - 1e-4f && x < 5.001f)
        last = x;
    }
    CHECK(Keyframes::parse(k.text()).text() == k.text())
    k.flow(2); // After it the object stands still.
    CHECK(speed(2.985f) < .1f && k.keys[2].way == Keyframes::Way::Smooth)
    k.flow(0), k.flow(3);
    CHECK(speed(0) > .4f && k.keys[3].way == Keyframes::Way::Hold)
}
static void linesToWrite() { // The keys for the cursor of an Entry, with letters of more than one byte.
    Level form;
    control(form, noParent, {"Canvas", {{"menu", 1}}}), control(form, 0, {"Entry", {{"most", 5}}, "", "hero"});
    Page page(form), other(form);
    page.turn(), other.turn();
    using C = Control;
    auto type = [](std::string keys) { return ScreenInput{.typed = std::move(keys)}; };
    page.play(2, type("bår"));
    page.play(2, type({C::Left, C::Left}));
    CHECK(page.count("b|år"))
    page.play(2, type("å")), page.play(2, type({C::Right}));
    CHECK(page.count("båå|r"))
    page.play(2, type("\b"));
    CHECK(page.count("bå|r"))
    page.play(2, type({C::Home, C::Right, C::Delete}));
    CHECK(page.count("b|r") && page.parts.kept("hero") == 2)
    page.play(2, type({C::Home, C::Left, '\b'})), page.play(2, type("å"));
    CHECK(page.count("å|br"))
    page.play(2, type({C::End, C::Right, C::Delete})), page.play(2, type("€xy")); // Five letters are the most.
    CHECK(page.count("åbr€x|") && keptWords(page.parts.kept(), "hero") == "åbr€x")
    page.play(2, type({C::Home}));
    page.parts.controls()[1].second->typed = "a"; // A script writes there.
    page.play(2, type("å"));
    CHECK(page.count("å|a"))
    // A game for more players sends the keys, also those that only move the cursor.
    for (const std::string keys : {std::string("åä"), std::string{C::Left}, std::string("ö"), std::string{C::Home, C::Delete}}) {
        ScreenTouches all(other.parts.controls());
        const Control before = *other.parts.controls()[1].second;
        other.look(type(keys));
        const auto touches = all.take(keys);
        CHECK(touches.size() == 1 && touches[0].typed == keys && other.parts.controls()[1].second->typed == before.typed && other.parts.controls()[1].second->caret == before.caret)
        touch(other.parts.controls(), touches[0]);
    }
    CHECK(other.parts.controls()[1].second->typed == "öä")
}
static void springyKeys() { // It swings around the next key, less and less.
    const std::string rest = " 0 0 turn 0 0 0 scale 1 1 1 ";
    const auto k = Keyframes::parse("length 1\nkey 0 move 0" + rest + "spring\nkey 1 move 1" + rest + "hold\n");
    CHECK(k.text().find(" spring\n") != std::string::npos && Keyframes::parse(k.text()).text() == k.text())
    CHECK(std::abs(k.sample(0).move.x) < .001f && k.sample(1).move.x == 1 && std::abs(k.sample(.999f).move.x - 1) < .002f)
    int crossed = 0;
    float most = 0, least = 2;
    for (float t = .01f; t < 1; t += .01f) {
        const float was = k.sample(t - .01f).move.x - 1, now = k.sample(t).move.x - 1;
        crossed += was * now < 0, most = std::max(most, now + 1);
        if (t > .15f)
            least = std::min(least, now + 1);
    }
    CHECK(crossed >= 5 && most > 1.3f && most < 1.4f && least > .8f && least < .95f)
}
// What Docs/Engine-62-expansions.md adds to what came from other engines. The number is that of the engine.
static bool same(float a, float b) { return std::abs(a - b) < .01f; }
static void expandedScreens() { // 17, 46 and 55.
    auto across = [](const std::vector<std::array<float, 2>>& dial) { // Of the unit square, below zero against the clock.
        float out = 0;
        for (size_t k = 0; k < dial.size(); k++) {
            const auto a = dial[k], b = dial[(k + 1) % dial.size()];
            out += (a[0] * b[1] - b[0] * a[1]) / 2;
        }
        return out;
    };
    CHECK(same(across(dialOf(.25f)), .25f) && same(across(dialOf(.75f, -.375f)), .75f) && same(across(dialOf(-.25f)), .25f) && same(across(dialOf(.5f, .9f)), .5f) && same(across(dialOf(1, .3f)), 1))
    CHECK(same(dialOf(.75f, -.375f)[1][0], 0) && same(dialOf(.75f, -.375f)[1][1], 1) && same(dialOf(.75f, -.375f).back()[0], 1) && same(dialOf(.75f, -.375f).back()[1], 1)) // A speedometer.
    CHECK(same(dialOf(-.25f)[1][0], 0) && same(dialOf(-.25f)[1][1], .5f) && same(dialOf(-.25f).back()[1], 0)) // From the top to the left.
    Level hud;
    control(hud, noParent, {"Canvas", {}});
    for (float from : {3.f, 4.f, 5.f})
        control(hud, 0, {"Image", {{"width", 200}, {"height", 100}, {"filled", from}, {"full", 50}}, "", "", {{"filled_by", "health"}}});
    control(hud, 0, {"Image", {{"filled", 2}, {"dial_from", -135}, {"dial_wide", 270}}});
    hud = saved(hud);
    Page bars(hud);
    bars.parts.keep("health", 10), bars.look();
    CHECK(bars.shapes.size() == 4)
    auto shown = [&](size_t k) { // Left, top, right and bottom of what shows, from the corner of the picture.
        auto& s = bars.shapes[k];
        return std::array{std::max(s.cut[0], s.x) - s.x, std::max(s.cut[1], s.y) - s.y, std::min(s.cut[2], s.x + s.w) - s.x, std::min(s.cut[3], s.y + s.h) - s.y};
    };
    auto are = [](std::array<float, 4> a, std::array<float, 4> b) { return same(a[0], b[0]) && same(a[1], b[1]) && same(a[2], b[2]) && same(a[3], b[3]); };
    CHECK(are(shown(0), {160, 0, 200, 100}) && are(shown(1), {0, 0, 200, 20}) && are(shown(2), {80, 0, 120, 100}))
    CHECK(same(bars.shapes[3].around, .75f) && same(bars.shapes[3].begin, -.375f)) // An arc without a number.
    auto form = [](const char* code, double n) { return pluralOf(code, n); };
    CHECK(form("sl", 101) == 0 && form("sl", 2) == 1 && form("sl", 4) == 2 && form("sl", 5) == 3 && form("cy", 0) == 0 && form("cy", 3) == 3 && form("cy", 6) == 4 && form("cy", 4) == 5)
    CHECK(form("ga", 6) == 2 && form("ga", 7) == 3 && form("ga", 11) == 4 && form("mt", 0) == 2 && form("mt", 11) == 3 && form("mt", 20) == 4 && form("is", 21) == 0 && form("is", 11) == 1)
    std::string row;
    for (int n : {1, 2, 3, 4, 11, 12, 13, 21, 22, 23, 101, 111})
        row += fillText("{place}{place#|st|nd|rd|th} ", {{"place", float(n)}});
    CHECK(row == "1st 2nd 3rd 4th 11th 12th 13th 21st 22nd 23rd 101st 111th ")
    CHECK(fillText("{place}{place#@sv|:a|:e}", {{"place", 2}}) == "2:a" && fillText("{place}{place#@sv|:a|:e}", {{"place", 12}}) == "12:e" && fillText("{place}{place#@fr|er|e}", {{"place", 1}}) == "1er")
    CHECK(pluralOf("it", 8, true) == 0 && pluralOf("it", 9, true) == 1 && pluralOf("pl", 3, true) == 0)
}
static void expandedShapes() { // 33, 52 and 61.
    Level l{.objects = {thing("Pot", {3, 1, 0}, {2, 2, 3}, Body::Fixed, {{"Lathe", {{"sides", 32}, {"smooth", 0}}}})}};
    auto& pot = l.objects[0].components[0];
    for (int kind = 1; kind <= 5; kind++) { // A piece has its part of the volume, all sides out and no hole.
        pot.values["kind"] = float(kind), pot.values["turn"] = 360;
        const float whole = volume(pathMesh(l, l.matrices(), 0));
        for (float turn : {45.f, 180.f, 270.f}) {
            pot.values["turn"] = turn;
            const auto mesh = pathMesh(l, l.matrices(), 0);
            const size_t good = [&] {
                size_t n = 0;
                for (size_t i = 0; i < mesh.size(); i += 3)
                    n += dot(cross(mesh[i + 1].pos - mesh[i].pos, mesh[i + 2].pos - mesh[i].pos), mesh[i].normal + mesh[i + 1].normal + mesh[i + 2].normal) > 0;
                return n;
            }();
            // Each side is flat, so that a slice of 32 sides has the volume of 32 narrower wedges.
            const float step = turn / 360 * 2 * pi / 32, all = 2 * pi / 32, want = whole * std::sin(step) / std::sin(all);
            const auto print = writeStl(l, {0});
            std::cout << "lathe " << kind << ", " << turn << " deg: " << volume(mesh) << " of " << want << " m3, " << mesh.size() / 3 - good << " wrong, " << print.holes << " open\n";
            CHECK(std::abs(volume(mesh) - want) < .002f * whole && good == mesh.size() / 3 && print.holes == 0)
        }
    }
    // An STL file and back: the same volume and size, on the ground, with what is inside the object and not what is hidden.
    Level box{.objects = {thing("Box", {5, 7, 1}, {.2f, .1f, .3f}), holder("Hidden", {}), thing("Knob", {0, 1, 0}, {.5f, 1, .5f})}};
    box.objects[0].transform.rotation = {0, .5f, 0}, box.objects[1].model = "@box", box.objects[1].visible = false, box.objects[1].parent = box.objects[2].parent = 0;
    const auto print = writeStl(box, {0});
    const auto file = fs::absolute("feature-print.stl").string();
    writeFile(file, print.bytes);
    const auto back = readModel(file);
    std::vector<Vec3> corners;
    for (auto& v : back)
        corners.push_back(v.pos);
    const auto [low, high] = around(corners);
    std::cout << "print " << print.triangles << " triangles, " << back.size() << " corners, " << print.holes << " open, " << volume(back) << " m3, " << low.y << " to " << high.y << ", " << print.size.x << " x " << print.size.y << " x " << print.size.z << "\n";
    CHECK(print.triangles == 24 && back.size() == 72 && print.holes == 0 && std::abs(volume(back) - .2f * .1f * .3f * 1.25f) < 1e-6f)
    CHECK(std::abs(low.y) < 1e-6f && std::abs(high.y - .2f) < 1e-5f && length(high - low - print.size) < 1e-5f && std::abs(low.x + high.x) < 1e-5f)
    for (auto& shape : builtInShapes) { // All shapes of AQUA can be printed, but for the flat one.
        Level one{.objects = {thing("One", {}, {.1f, .1f, .1f})}};
        one.objects[0].model = shape.model;
        const auto p = writeStl(one, {0});
        writeFile(file, p.bytes), fs::last_write_time(file, fs::file_time_type::clock::now() + std::chrono::seconds(10 + &shape - &builtInShapes[0]));
        const float full = volume(readModel(file));
        std::cout << shape.model << ": " << p.holes << " open, " << full * 1e6f << " cm3\n";
        CHECK(std::string(shape.model) == "@sheet" || (p.holes == 0 && full > 1e-5f))
    }
    box.objects[2].model = "@sheet";
    CHECK(writeStl(box, {0}).holes == 4 && rejects([&] { writeStl(box, {1}); }))
    fs::remove(file);
    // A cylinder gets rounder and keeps its flat ends. Those of a cube all stay, and with a larger angle all go.
    using Shape = HandShape;
    const auto can = Shape::from(readModel("@cylinder"));
    auto softer = can, round = can;
    softer.subdivide(40), softer.subdivide(40), round.subdivide();
    float top = -INFINITY, wide = 0, flat_ = 0, end = 0;
    for (auto& p : can.points)
        top = std::max(top, p.y);
    for (size_t f = 0; f < softer.faces.size(); f++) {
        const auto n = softer.normal(f);
        if (std::abs(n.y) > .5f)
            end += std::abs(std::abs(n.y) - 1), flat_ += softer.faces[f].smooth;
    }
    for (auto& p : softer.points)
        if (std::abs(p.y - top) < 1e-5f)
            wide = std::max(wide, std::hypot(p.x, p.z));
    std::cout << "cylinder " << can.volume() << " m3, softer " << softer.volume() << ", round " << round.volume() << ", its end " << wide << " m wide\n";
    CHECK(softer.closed() && softer.problem().empty() && end < 1e-4f && flat_ == 0 && wide > .48f && softer.volume() > .97f * can.volume() && round.volume() < .95f * can.volume())
    auto cube = Shape::from(readModel("@box"));
    const float before = cube.volume();
    cube.subdivide(40), cube.subdivide(40);
    CHECK(cube.faces.size() == 96 && std::abs(cube.volume() - before) < 1e-5f && !cube.faces[0].smooth)
    auto all = Shape::from(readModel("@box")), same2 = all;
    all.subdivide(100), same2.subdivide();
    CHECK(all.points == same2.points && all.faces == same2.faces)
}
static void expandedLooks() { // 24, 65, 72 and 93.
    for (auto [k, t] : {std::pair{0.f, 0.f}, {.4f, -.3f}, {-.2f, .2f}}) { // What was white and has a tint gets back to white, from any balance.
        PostSettings look{.warmth = k, .magenta = t};
        const Color seen{.74f, .72f, .68f};
        const float cast = balance(look, seen);
        const float again = balance(look, {.7f, .7f, .7f}); // Now it is grey: nothing changes any more.
        std::cout << "white from " << k << " " << t << ": " << look.warmth << " " << look.magenta << ", left " << cast << " and " << again << "\n";
        CHECK(cast < .01f && again < .01f && std::abs(look.warmth) <= 1 && std::abs(look.magenta) <= 1)
    }
    PostSettings warm, cold, strong;
    balance(warm, {.8f, .75f, .65f}), balance(cold, {.65f, .75f, .8f});
    CHECK(warm.warmth < -.05f && cold.warmth > .05f && balance(strong, {1, 0, 0}) > .5f && rejects([&] { balance(warm, {0, 0, 0}); }))
    { // The note in a round picture: the file is whole, and the picture is the same.
        Image image{8, 4, std::vector<uint8_t>(8 * 4 * 4, 200)};
        const auto file = fs::absolute("feature-round.png");
        savePng(image, file);
        CHECK(readFile(file.string()).find("GPano") == std::string::npos)
        savePng(image, file, true);
        const auto bytes = readFile(file.string());
        auto number = [&](size_t at) { return uint32_t(uint8_t(bytes[at])) << 24 | uint32_t(uint8_t(bytes[at + 1])) << 16 | uint32_t(uint8_t(bytes[at + 2])) << 8 | uint8_t(bytes[at + 3]); };
        std::string names;
        size_t at = 8;
        while (at + 12 <= bytes.size()) {
            uint32_t sum = ~0u;
            for (size_t i = at + 4; i < at + 8 + number(at); i++)
                for (int k = (sum ^= uint8_t(bytes[i]), 0); k < 8; k++)
                    sum = sum >> 1 ^ (sum & 1 ? 0xedb88320u : 0);
            names += bytes.substr(at + 4, 4) + " ";
            CHECK(number(at + 8 + number(at)) == ~sum)
            at += 12 + number(at);
        }
        CHECK(at == bytes.size() && names.starts_with("IHDR iTXt ") && names.ends_with("IEND ") && bytes.find("GPano:FullPanoWidthPixels=\"8\"") != std::string::npos && readImage(file.string()).pixels == image.pixels)
        fs::remove(file);
    }
    { // The day with a real sky: blue at noon, a red sun in the evening, no jump at any time, and the night as before.
        Level base;
        base.zenith = base.horizon = Color(0x00ff00);
        auto at = [&](float hour, float haze) {
            Level l;
            setAir(l, base, {.hour = hour, .haze = haze});
            return l;
        };
        const auto noon = at(12, 3), evening = at(17.8f, 3), night = at(0, 3), plain = at(0, 0);
        for (auto c : {noon.zenith, noon.horizon, noon.sunColor, evening.zenith, evening.horizon, evening.sunColor, night.zenith, night.horizon})
            std::cout << c.r << " " << c.g << " " << c.b << " | ";
        std::cout << "\n";
        CHECK(noon.zenith.b > noon.zenith.r * 1.3f && noon.zenith.b > noon.zenith.g && evening.sunColor.b < .5f && evening.sunColor.r == 1)
        CHECK(length(Vec3{night.zenith.r - plain.zenith.r, night.zenith.g - plain.zenith.g, night.zenith.b - plain.zenith.b}) < .35f && night.sunColor == plain.sunColor)
        float jump = 0;
        for (float h = 0; h < 24; h += .01f) {
            const auto a = at(h, 3), b = at(h + .001f, 3);
            for (auto [x, y] : {std::pair{a.zenith, b.zenith}, {a.horizon, b.horizon}, {a.sunColor * a.sunlight, b.sunColor * b.sunlight}})
                jump = std::max({jump, std::abs(x.r - y.r), std::abs(x.g - y.g), std::abs(x.b - y.b)});
        }
        std::cout << "real day: noon " << noon.zenith.r << " " << noon.zenith.g << " " << noon.zenith.b << ", largest step in 4 s " << jump << "\n";
        CHECK(jump < .01f && at(12, 0).zenith.g > at(12, 0).zenith.b)
        Level day{.objects = {holder("Time", {{"Day", {{"hour", 8}, {"haze", 4}}}})}};
        CHECK(startAir(day).haze == 4 && startAir(saved(day)).hour == 8)
    }
    for (Color c : {Color{.8f, .2f, .1f}, Color{.1f, .5f, .3f}, Color{4, 2, .4f}}) { // As light to the eye. The one a third on from the one a third back is the color itself.
        auto light = [](Color a) { return .4122f * a.r + .5363f * a.g + .0514f * a.b; };
        const auto all = matching(c);
        for (auto& m : all)
            CHECK(std::min({m.r, m.g, m.b}) >= 0 && std::max({m.r, m.g, m.b}) <= std::max({c.r, c.g, c.b, 1.f}) && light(m) > light(c) * .5f && light(m) < light(c) * 2)
        CHECK((all[0].r > all[0].b) != (c.r > c.b) || std::abs(c.r - c.b) < .25f)
    }
    CHECK(matching({.5f, .5f, .5f})[0] == (Color{.5f, .5f, .5f}))
}
static void expandedMotion() { // 18, 77, 79 and 82.
    { // The air holds a car back, and less behind another one. Without drag nothing changes.
        float fast[4]{};
        for (int k = 0; k < 4; k++) {
            Level l{.objects = {flatFloor(1000)}};
            const std::map<std::string, float> own{{"speed", 90}, {"torque", 500}, {"drag", k ? 4.f : 0.f}, {"slipstream", 1}};
            const size_t car = addCar(l, {0, 1.2f, -480}, {{"Vehicle", own}});
            size_t other = 0;
            if (k > 1) // The one ahead: in its way, or at its side.
                other = addCar(l, {k == 2 ? 0.f : 6.f, 1.2f, -470}, {{"Vehicle", {{"speed", 90}, {"torque", 500}, {"drag", 4}}}});
            auto [sim, parts] = Playing(l);
            float most = 0;
            frames(parts, 60 * 12, [&] {
                parts.ride(car, {}, 0), parts.steer({0, 0, 1}, {0, 0, 1});
                if (k > 1) { // It keeps 10 m ahead.
                    auto p = sim.pose(car);
                    p.position = p.position + Vec3{k == 2 ? 0.f : 6.f, 0, 10};
                    sim.pose(other, p);
                }
                most = std::max(most, parts.kept("slipstream"));
            });
            fast[k] = sim.pose(car).velocity.z;
            std::cout << "air " << k << ": " << fast[k] << " m/s, shelter " << most << "\n";
            CHECK(k == 2 ? most > .5f && most <= .61f : most == 0)
        }
        CHECK(fast[1] < fast[0] * .9f && fast[2] > fast[1] * 1.05f && std::abs(fast[3] - fast[1]) < .3f)
    }
    { // The black of a cutscene comes from each side, and a circle closes on an object.
        const std::string text = "length 9\nshot 0 eye 0 0 0 look 0 0 10 fov 90\nfade 0 0\nfade 2 1 circle on \"The door\"\nfade 4 0 sweep from right\nfade 6 1 blinds from bottom\nfade 8 0 sweep\n";
        const auto q = Sequence::parse(text);
        const auto again = Sequence::parse(q.text());
        CHECK(again.fades[1].on == "The door" && again.fades[2].side == Sequence::Right && again.fades[3].side == Sequence::Bottom && again.fades[4].side == Sequence::Left && again.text() == q.text())
        for (auto bad : {"circle from left", "circle on", "sweep from here", "sweep from", "sweep on \"A\"", "even from left"})
            CHECK(rejects([&] { Sequence::parse(std::string("length 9\nfade 0 1 ") + bad + "\n"); }))
        auto closes = [&](Vec3 door) {
            Matrix m;
            m.m[12] = door.x, m.m[13] = door.y, m.m[14] = door.z;
            return q.sample(1, [&](const std::string& name) { return name == "The door" ? std::optional(m) : std::nullopt; });
        };
        auto at = [&](Vec3 door) { return closes(door).middle(400, 200); };
        CHECK(same(at({0, 0, 5})[0], 200) && same(at({5, 0, 5})[0], 300) && same(at({5, 0, 5})[1], 100) && same(at({0, 5, 10})[1], 50) && same(at({-99, 0, 5})[0], 0) && same(at({3, 0, -5})[0], 200) && same(q.sample(1).middle(400, 200)[0], 200))
        CHECK(closes({5, 0, 5}).stops(400, 200).back().at > std::hypot(300.f, 100.f)) // To the farthest corner.
        CHECK(q.sample(3).side == Sequence::Right && same(q.sample(5).stops(400, 200).back().at, q.sample(5).stops(200, 200).back().at)) // Strips go down the picture.
    }
    { // They rise 1 m. A pull to the line leaves that as it is, and one to the middle does not.
        for (float line : {0.f, 1.f}) {
            auto [still, parts] = Playing({.objects = {holder("Storm", {{"Particles", {{"rate", 0}, {"burst", 200}, {"loop", 0}, {"life", 9}, {"vary", 0}, {"speed", 2}, {"cone", 0}, {"radius", 4}, {"gravity", 0}, {"pull", 4}, {"pull_reach", 9}, {"pull_line", line}}}})}});
            auto run = [&](float seconds) { return frames(parts, int(std::lround(seconds * 60)), [] {}), parts.particles(); };
            const auto before = run(.05f), after = run(.5f);
            float up = 0, in = 0;
            for (size_t k = 0; k < 200; k++) {
                const Vec3 a = before[0].all[k].position, b = after[0].all[k].position;
                up = std::max(up, std::abs(b.y - a.y - 1)), in += std::hypot(a.x, a.z) - std::hypot(b.x, b.z);
            }
            std::cout << "pull line " << line << ": up to " << up << " m from the height without a pull, " << in << " m inward\n";
            CHECK(in > 30 && (line > 0 ? up < 1e-4f : up > .1f))
        }
    }
}
static void weatherOf(const WeatherPlan& plan) { // Every state, and the way from each one to each other.
    using P = WeatherPlan;
    const size_t many = plan.states.size();
    float steepest = 0;
    for (size_t a = 0; a < many; a++)
        for (size_t b = 0; b < many; b++) {
            WeatherCycle sky(plan, uint32_t(1 + a * many + b));
            sky.hold(a, 0);
            for (size_t q = 0; q < P::Count; q++)
                CHECK(sky.values()[q] >= plan.states[a].values[q].low - 1e-5f && sky.values()[q] <= plan.states[a].values[q].high + 1e-5f)
            if (a == b)
                continue;
            const auto from = sky.values();
            sky.hold(b);
            CHECK(sky.values() == from && sky.state() == b) // No jump.
            auto last = from;
            for (int i = 0; sky.arrived() < 1; i++) {
                sky.step(.25f);
                const auto now = sky.values();
                for (size_t q = 0; q < P::Count; q++)
                    steepest = std::max(steepest, std::abs(now[q] - last[q]) / (weatherQuantities[q].high - weatherQuantities[q].low));
                last = now;
                CHECK(i < 20000)
            }
            for (size_t q = 0; q < P::Count; q++)
                CHECK(sky.values()[q] >= plan.states[b].values[q].low - 1e-5f && sky.values()[q] <= plan.states[b].values[q].high + 1e-5f)
        }
    const float shortest = std::ranges::min(plan.states, {}, [](auto& s) { return s.fade.low; }).fade.low;
    CHECK(steepest < 1.51f * .25f / (.6f * shortest)) // The top of a smooth step, for what comes late.
    std::vector<double> time(many); // Two weeks by itself: only what the file allows, and all of it comes.
    WeatherCycle sky(plan, 5);
    size_t was = sky.state(), changes = 0;
    for (int i = 0; i < 14 * 24 * 3600; i++) {
        sky.step(1);
        time[sky.state()]++;
        if (sky.state() == was)
            continue;
        auto& next = plan.states[was].next;
        CHECK(std::ranges::any_of(next, [&](auto& n) { return n.first == sky.state(); }))
        was = sky.state(), changes++;
    }
    std::cout << changes << " changes in two weeks, steepest " << steepest << " in a quarter of a second:";
    for (size_t s = 0; s < many; s++) {
        std::cout << " " << plan.states[s].name << " " << int(100 * time[s] / (14 * 24 * 3600) + .5) << "%";
        CHECK(time[s] > 0)
    }
    std::cout << "\n";
}
static void weather() {
    using P = WeatherPlan;
    const std::string text = "# A test\n[normal]\nminutes = 1\nfade = 10\nwind = 4\ngusts = 0\n[dry]\nclouds = .2 to .4\nnext = wet 3, storm\n[wet]\nclouds = 1\ngloom = .5\nrain = .8\nsea = 2\nnext = dry\n"
                             "[storm]\nclouds = 1\nrain = 1\nwind = 24\ngusts = 0\nlightning = 30\nsea = 4\nnext = wet 2, dry 1\n[sounds]\nDrops = rain 0 0, 1 .5\nDrops = wind 4 1, 24 .5\n";
    const auto plan = P::parse(text);
    CHECK(plan.states.size() == 3 && plan.find("storm") == 2 && plan.states[0].next == (std::vector<std::pair<size_t, float>>{{1, 3.f}, {2, 1.f}}))
    CHECK(plan.states[1].values[P::Wind] == (P::Range{4, 4}) && plan.states[0].values[P::Clouds] == (P::Range{.2f, .4f}) && plan.states[0].fade == (P::Range{10, 10}))
    CHECK(same(plan.sounds[0].at(.5f), .25f) && same(plan.sounds[0].at(-1), 0) && same(plan.sounds[1].at(99), .5f))
    auto said = [](const std::string& bad) {
        try {
            P::parse(bad);
        } catch (const std::exception& e) {
            return std::string(e.what());
        }
        return std::string("nothing");
    };
    for (auto [bad, why] : {std::pair{"", "no weather"}, {"rain = 1", "line 1"}, {"[a]\nrain = 2", "line 2: it must be from 0 to 1"}, {"[a]\nrain = .5 to .2", "line 2"}, {"[a]\nrain = x", "not a number"}, {"[a]\nhail = 1", "no hail"},
                            {"[a]\nnext = b", "line 2: there is no weather b"}, {"[a]\nnext = a\n[b]", "b has no next"}, {"[a]\n[a]", "two of a"}, {"[a]\nnext = a -1", "more than 0"}, {"[a\n", "between"}, {"[a]\nrain", "name = value"},
                            {"[sounds]\nx = rain", "amounts"}, {"[sounds]\nx = mud 0 1", "mud"}, {"[sounds]\nx = rain 1 0, 0 1", "more than the one before"}, {"[sounds]\nx = rain 0 7", "from 0 to 1"}, {"[a]\nrain = nan", "not a number"}})
        CHECK(said(bad).find(why) != std::string::npos)
    weatherOf(plan);
    if (auto* file = std::getenv("WEATHER_FILE")) // The one of a game.
        weatherOf(P::load(file));
    { // Clouds come before the rain, and the rain goes before the clouds.
        WeatherCycle sky(plan, 1);
        sky.hold(1);
        for (int i = 0; i < 35; i++)
            sky.step(.1f);
        CHECK(sky.values()[P::Rain] == 0 && sky.values()[P::Clouds] > .4f)
        for (int i = 0; i < 100; i++)
            sky.step(.1f);
        CHECK(same(sky.values()[P::Rain], .8f))
        sky.hold(0);
        for (int i = 0; i < 65; i++)
            sky.step(.1f);
        CHECK(sky.values()[P::Rain] == 0 && sky.values()[P::Clouds] > .5f)
        const float before = sky.values()[P::Clouds]; // Another one in the middle of the way.
        sky.hold(2, 5);
        CHECK(same(sky.values()[P::Clouds], before))
        for (int i = 0; i < 2000; i++)
            sky.step(1);
        CHECK(sky.state() == 2 && sky.holds()) // It stays.
        sky.release(); // It has its own time first.
        for (int i = 0; i < 70; i++)
            sky.step(1);
        CHECK(sky.state() != 2)
    }
    { // A saved one goes on in the same way. One of another file does not load.
        WeatherCycle a(plan, 77), b(plan, 3);
        for (int i = 0; i < 1003; i++)
            a.step(.5f);
        CHECK(b.load(a.save()))
        for (int i = 0; i < 5000; i++) {
            a.step(.5f), b.step(.5f);
            CHECK(a.state() == b.state() && a.values() == b.values())
        }
        auto wrong = a.save();
        wrong[3] = 9;
        CHECK(!b.load(wrong) && !b.load({}) && !b.load({1, 2, 3}))
    }
    const auto file = std::filesystem::temp_directory_path() / "aqua-test.weather";
    std::ofstream(file) << text;
    auto sea = thing("Sea", {0, -2, 0}, {200, 4, 200}, Body::None, {{"Water", {{"height", .2f}, {"rings", 0}}}});
    auto drops = holder("Drops", {});
    drops.sound = {.file = "drops.wav", .start = SoundSource::Start::Script, .loop = true, .volume = 1, .reach = 0};
    auto sky = holder("Sky", {{"Climate", {{"seed", 4}}}, {"Storm", {{"reach", 50}, {"harm", 0}}}});
    sky.components[0].file = file.string();
    Level l{.objects = {sea, drops, sky, holder("Ship", {{"Afloat"}}, {10, 0, 10}), flatFloor(4)}};
    {
        auto [sim, parts] = Playing(l, {{"weather", 3.f}}); // The storm, at once.
        float most = 0, turned = 0, flash = 0;
        std::vector<Components::Heard> heard = parts.sounds();
        CHECK(std::ranges::any_of(heard, [](auto& h) { return h.object == 1 && !h.keep && same(h.volume, .25f); })) // Half for the rain, and half of that for the wind.
        for (int i = 0; i < 1200; i++) {
            parts.step(1 / 60.f);
            most = std::max(most, parts.air().breeze), flash = std::max(flash, parts.air().flash);
            turned = std::max(turned, std::abs(parts.object(3).transform.rotation.z));
        }
        CHECK(parts.running() == 4 && same(most, 24) && parts.air().rain == 1 && parts.air().clouds == 1 && parts.air().wet == 1 && parts.air().soak > 1 && flash > 1 && turned > .05f)
        CHECK(same(valueOf(parts.object(0).components[0], "height", 0), .8f))
        parts.keep("weather", 1), parts.keep("weather.fade", 2);
        frames(parts, 200);
        CHECK(parts.air().rain == 0 && same(parts.air().breeze, 4) && same(valueOf(parts.object(0).components[0], "height", 0), .2f) && valueOf(parts.object(2).components[1], "every", 9) == 0)
        parts.sounds();
        frames(parts, 60);
        CHECK(parts.sounds().empty()) // What does not change says nothing.
        parts.keep("weather", 0);
        const auto memory = parts.memory({0, 1, 2, 3, 4});
        auto [sim2, again] = Playing(l, parts.kept(), &memory); // A saved game.
        for (int i = 0; i < 9000; i++) {
            parts.step(1 / 60.f), again.step(1 / 60.f);
            CHECK(same(parts.air().rain, again.air().rain) && same(parts.air().breeze, again.air().breeze))
        }
        CHECK(again.running() == 4)
    }
    { // The wind takes the player along, but not behind a wall.
        for (bool wall : {false, true}) {
            auto open = l;
            open.objects = {flatFloor(60), sky};
            if (wall)
                open.objects.push_back(thing("Wall", {3, 2, 0}, {.5f, 6, 20}, Body::Fixed));
            auto [sim, parts] = Playing(open, {{"weather", 3.f}});
            Character body(sim, {0, .1f, 0});
            Vec3 velocity, home;
            for (int i = 0; i < 120; i++) {
                parts.step(1 / 60.f, &body);
                velocity = walk(body, velocity, {}, false, 1 / 60.f), parts.settle(body, velocity, home);
            }
            std::cout << "wind took the player " << body.feet().x << " m\n";
            CHECK(wall ? std::abs(body.feet().x) < .05f : body.feet().x < -.8f)
        }
    }
    { // Dark clouds without rain, and the look of AQUA before play.
        Level grey = l;
        Air air;
        air.gloom = 1, setAir(grey, l, air);
        CHECK(grey.sunlight < .2f * l.sunlight && grey.zenith.b - grey.zenith.r < .3f * (l.zenith.b - l.zenith.r) && grey.horizon.b < l.horizon.b && grey.ground.g < l.ground.g && grey.look.fog == l.look.fog)
        CHECK(same(startAir(l).clouds, .3f) && same(startAir(l).breeze, 4) && startAir(l).rain == 0)
    }
    { // The time of the day: a lamp whose glass shows only at night, a sun that passes in the south, and a sound of the hour.
        Level l{.objects = {holder("Time", {{"Day", {{"hour", 17.9f}, {"minutes", 1}, {"channel", 7}, {"lean", -.5f}}}}), holder("Glass", {{"Lamp", {{"channel", 7}, {"hides", 1}}}})}};
        auto [sim, parts] = Playing(l);
        parts.step(1 / 60.f);
        CHECK(parts.hidden().contains(1))
        for (int i = 0; i < 60; i++) // .4 hours.
            parts.step(1 / 60.f);
        CHECK(!parts.hidden().contains(1) && parts.air().lean == -.5f)
        Level noon = l;
        Air air;
        air.hour = 12, air.lean = -.5f, setAir(noon, l, air);
        CHECK(noon.sun.z < 0 && noon.sun.y > .9f)
        const auto plan = WeatherPlan::parse("[a]\n[sounds]\nBirds = hour 5 0, 6 1");
        CHECK(plan.sounds[0].quantity == WeatherPlan::Hour && same(plan.sounds[0].at(5.5f), .5f))
    }
    std::filesystem::remove(file);
}
// Plants that cover the ground by rules, see cover.hpp.
static void groundCover() {
    Terrain t(64, 64.f);
    for (int z = 0; z <= 64; z++)
        for (int x = 0; x <= 64; x++) {
            const size_t at = size_t(z) * 65 + size_t(x);
            t.heights[at] = x > 48 ? float(x - 48) * 1.5f : 0; // Steep at the right side.
            t.weights[at] = x < 12 ? std::array<uint8_t, 4>{0, 255, 0, 0} : std::array<uint8_t, 4>{255, 0, 0, 0};
        }
    t.kinds = {{.object = 1, .trunk = .3f, .canopy = 5}, {.object = 2, .steep = .7f, .distance = 40, .density = 4, .gather = 0}, {.object = 2, .distance = 40, .density = 1, .gather = 0, .layers = {1, 1, 1, 1}, .shade = 1, .seed = 9}};
    t.plants = {{8, 8, 0, 1, 0}};
    t.validate();
    auto of = [](const Terrain& t) { return Cover(std::make_shared<Terrain>(t)); };
    auto varied = t;
    varied.kinds.resize(32, t.kinds[1]);
    varied.validate();
    std::vector<CoverPlant> last;
    of(varied).grow(31, -2, -2, 2, 2, {}, last);
    CHECK(!last.empty() && last.front().kind == 31)
    varied.kinds.push_back(t.kinds[1]);
    CHECK(rejects([&] { varied.validate(); }))
    const auto rules = of(t);
    std::vector<CoverPlant> all, again, parts;
    rules.grow(1, -32, -32, 32, 32, {}, all), of(t).grow(1, -32, -32, 32, 32, {}, again);
    CHECK(all.size() > 5000 && all == again)
    for (float z = -32; z < 32; z += 6.4f) // Parts have each plant once, also where x and z are below 0.
        for (float x = -32; x < 32; x += 6.4f)
            rules.grow(1, x, z, x + 6.4f, z + 6.4f, {}, parts);
    auto order = [](std::vector<CoverPlant>& v) { std::ranges::sort(v, {}, [](auto& p) { return std::pair{p.x, p.z}; }); };
    order(all), order(parts);
    CHECK(all == parts)
    float nearest = 100;
    for (size_t i = 0; i < 600; i++)
        for (size_t k = i + 1; k < all.size() && all[k].x - all[i].x < .5f; k++)
            nearest = std::min(nearest, std::hypot(all[i].x - all[k].x, all[i].z - all[k].z));
    CHECK(nearest > .16f)
    // Not on the other layer, the steep part and the trunk, and less in the shade for what likes it.
    CHECK(std::ranges::none_of(all, [](auto& p) { return p.x < -21 || p.x > 17 || std::hypot(p.x - 8, p.z - 8) < .2f; }))
    CHECK(rules.at(1, -28, 0).second == CoverSays::Layer && rules.at(1, 25, 0).second == CoverSays::Steep && rules.at(1, 40, 0).second == CoverSays::Outside && rules.at(1, 8, 8).second == CoverSays::Trunk && rules.at(1, 0, 0).second == CoverSays::Grows)
    CHECK(rules.shade(8, 9) > .7f && rules.shade(-8, -9) == 0 && rules.at(2, -8, -9).second == CoverSays::Shade && rules.at(2, 9, 10).first > .5f)
    // 30 of 100 are all among 60 of 100.
    size_t few = 0, some = 0;
    for (auto& p : all)
        few += p.rank < .3f, some += p.rank < .6f;
    CHECK(std::abs(double(few) / double(all.size()) - .3) < .03 && std::abs(double(some) / double(all.size()) - .6) < .03)
    // A stroke changes only the plants under it. Another tree changes only its shade.
    auto less = t;
    less.apply({.kind = Terrain::Brush::Kind::Grow, .x = -10, .z = -10, .radius = 4, .amount = -4});
    std::vector<CoverPlant> left, kept;
    of(less).grow(1, -32, -32, 32, 32, {}, left);
    order(left);
    std::ranges::copy_if(all, std::back_inserter(kept), [](auto& p) { return std::hypot(p.x + 10, p.z + 10) > 6; });
    std::erase_if(left, [](auto& p) { return std::hypot(p.x + 10, p.z + 10) <= 6; });
    CHECK(kept == left && of(less).at(1, -10, -10).second == CoverSays::Erased)
    auto shaded = t;
    shaded.plants.push_back({-20, 20, 0, 1, 0});
    CHECK(of(shaded).shadesChanged(rules, -24, 16, -16, 24) && !of(shaded).shadesChanged(rules, 0, -20, 20, 0))
    // Nothing in a rock that is turned.
    const CoverBlock rock{0, 0, 3, .5f, .6f};
    left.clear(), rules.grow(1, -4, -4, 4, 4, std::span(&rock, 1), left);
    CHECK(!left.empty() && std::ranges::none_of(left, [](auto& p) { return std::abs(p.x * std::cos(.6f) - p.z * std::sin(.6f)) < 1.5f && std::abs(p.x * std::sin(.6f) + p.z * std::cos(.6f)) < .3f; }))
    // Files keep the rules and the strokes. A level without them has neither word.
    Level l;
    l.objects = {thing("Ground"), thing("Tree"), thing("Grass")};
    l.objects[0].model = "@terrain", l.objects[0].terrain = std::make_shared<Terrain>(less), l.look.lively = true;
    const auto file = std::filesystem::temp_directory_path() / "aqua-cover.level";
    l.save(file);
    const auto back = Level::load(file);
    CHECK(back.look.lively && back.objects[0].terrain->kinds == less.kinds && back.objects[0].terrain->cover == less.cover)
    CHECK(std::filesystem::file_size(file) < 200000)
    l.look.lively = false, l.objects[0].terrain = std::make_shared<Terrain>(32, 32.f), l.save(file);
    std::ifstream in(file);
    const std::string text{std::istreambuf_iterator<char>(in), {}};
    CHECK(text.find("COVER") == text.npos && text.find("LIVELY") == text.npos)
    in.close(), std::filesystem::remove(file);
    auto wrong = [&](auto change) {
        auto bad = t;
        change(bad);
        try {
            bad.validate();
        } catch (const std::exception&) {
            return true;
        }
        return false;
    };
    CHECK(wrong([](auto& b) { b.kinds[1].density = 41; }) && wrong([](auto& b) { b.kinds[1].lowest = 5, b.kinds[1].highest = 4; }) && wrong([](auto& b) { b.cover.assign(5, 1); }) && wrong([](auto& b) { b.plants.push_back({0, 0, 0, 1, 1}); }))
}
// Colors of corners, loose leaves with fewer in each level, holes that stay as large in smaller pictures, and grass that lies after a walk.
static void leavesAndColors(const std::string& assets) {
    const auto file = assets + "/painted.glb#mesh0.";
    const auto one = readModel(file + "0"), two = readModel(file + "1"), plain = readModel(file + "2");
    auto count = [](const std::vector<LitVertex>& v, std::array<uint8_t, 4> c) { return std::ranges::count(v, c, &LitVertex::color); };
    CHECK(one.size() == 6 && count(one, {255, 0, 0, 255}) == 2 && count(one, {0, 255, 0, 255}) == 1 && count(one, {0, 0, 255, 255}) == 2 && count(one, {186, 186, 186, 255}) == 1)
    CHECK(count(two, {255, 186, 0, 0}) == 1 && count(two, {255, 186, 0, 128}) == 2 && count(plain, {255, 255, 255, 255}) == 6)
    const auto parts = importGltf(assets + "/painted.glb");
    CHECK(std::ranges::any_of(parts, [](auto& o) { return o.material.cutout > 0; }))
    std::vector<LitVertex> crown;
    for (int i = 0; i < 1000; i++) {
        const Vec3 at{std::sin(float(i)) * 3, float(i % 40) * .1f, std::cos(float(i) * 1.7f) * 3};
        for (auto [x, y] : {std::pair{0.f, 0.f}, {.2f, 0.f}, {.2f, .3f}, {0.f, 0.f}, {.2f, .3f}, {0.f, .3f}})
            crown.push_back({at + Vec3{x, y, 0}, {0, 0, 1}, x * 5, y, {1, 0, 0, 1}, {uint8_t(i % 200), 90, 20, 255}});
    }
    const auto less = withFewerLeaves(crown);
    CHECK(less.levels.size() >= 4 && less.from.size() == less.vertices.size() - crown.size())
    for (size_t l = 1; l < less.levels.size(); l++) {
        auto &a = less.levels[l], &b = less.levels[l - 1];
        CHECK(b.count - a.count * 2 <= 6 && a.count % 6 == 0 && a.error > b.error)
        for (uint32_t i = 0; i < a.count; i++) // Whole leaves, with their colors. Those of a level are among those of the one before.
            CHECK(less.vertices[a.first + i].color == crown[less.from[a.first + i - crown.size()]].color && (l == 1 || less.from[a.first + i - crown.size()] == less.from[b.first + i - crown.size()]))
    }
    Image leaves{256, 256, std::vector<uint8_t>(256 * 256 * 4)};
    for (size_t i = 0; i < 256 * 256; i++)
        leaves.pixels[i * 4 + 3] = std::sin(float(i % 256) * .23f + 2 * std::sin(float(i / 256) * .05f)) * std::sin(float(i / 256) * .31f) > .35f ? 255 : 0; // Some 100 leaves of 9 pixels.
    auto solid = [](const Image& m, int level) {
        size_t from = 0, side = 256;
        for (int i = 0; i < level; i++)
            from += side * side, side /= 2;
        double n = 0;
        for (size_t i = from; i < from + side * side; i++)
            n += m.pixels[i * 4 + 3] > 127;
        return n / double(side * side);
    };
    const auto kept = mipmaps(leaves, Role::Leaf), lost = mipmaps(leaves, Role::Cut);
    std::cout << "solid part of a leaf picture " << solid(kept, 0) << ", an eighth of its size " << solid(kept, 3) << ", without care " << solid(lost, 3) << "\n";
    CHECK(std::abs(solid(kept, 2) - solid(kept, 0)) < .03 && std::abs(solid(kept, 3) - solid(kept, 0)) < .05 && solid(lost, 3) < .8 * solid(kept, 0))
    for (int level = 1; level < 7; level++)
        CHECK(solid(kept, level) < 2 * solid(kept, 0))
    BendField f;
    auto walk = [&](float from, float to) {
        for (float x = from; x <= to; x += .1f)
            f.step({{x, 0, 0, .4f}}, {x, 1, 0}, 1 / 60.f);
    };
    walk(-3, 0);
    CHECK(f.at(-.5f, .3f).much > .5f && f.at(-.5f, .3f).z > .3f && f.at(-.5f, .3f).x > .5f && f.at(-.5f, 1).much == 0)
    const auto still = f.bytes();
    f.step({{0, 0, 0, .4f}}, {.3f, 1, 0}, 0); // The camera moves, and nothing in the field does.
    CHECK(f.at(-1.5f, .1f).much > .4f)
    f.step({{5, 0, 0, .4f}}, {5, 1, 0}, 1 / 60.f); // A jump leaves no line.
    CHECK(f.at(2.5f, 0).much == 0 && f.at(5, .1f).much > 0)
    for (int i = 0; i < 60 * 12; i++)
        f.step({}, {5, 1, 0}, 1 / 60.f);
    CHECK(!f.any && f.at(5, .1f).much == 0)
    walk(5, 60); // Far away, then back: the old cells are gone.
    f.step({}, {0, 1, 0}, 1 / 60.f);
    CHECK(f.at(-1.5f, .1f).much == 0)
}
int main(int argc, char** argv) { // The assets, then the names of the tests to run. None: all of them.
    const std::string assets = argc > 1 ? argv[1] : "Runtime/assets";
    return runTests(argc, argv, 2, {
        {"voices", [&] { voices(assets); }}, {"mixer", mixer}, {"recorder", [&] { recorder(assets); }}, {"rooms", rooms}, {"leafShade", leafShade}, {"groundCover", groundCover}, {"leavesAndColors", [&] { leavesAndColors(assets); }}, {"paths", paths},
        {"shapes", shapes}, {"elements", elements}, {"weather", weather}, {"makers", [&] { makers(assets); }}, {"limbs", [&] { limbs(assets); }},
        {"waterClothAndWheels", waterClothAndWheels}, {"viewsAndLooks", viewsAndLooks}, {"physicsMaterials", physicsMaterials},
        {"detailGroups", detailGroups}, {"particles", particles}, {"configurableJoints", configurableJoints}, {"ragdoll", [&] { ragdoll(assets); }},
        {"screens", screens}, {"speech", speech}, {"navigation", navigation}, {"leaps", leaps}, {"timeTrial", timeTrial}, {"brains", brains}, {"together", together}, {"scatters", scatters},
        {"quakeMaps", quakeMaps}, {"oldMaterials", oldMaterials}, {"copyNames", copyNames}, {"colors", colors}, {"stlFiles", stlFiles}, {"sums", sums}, {"searching", searching}, {"cameras", cameras}, {"movies", movies}, {"fields", fields}, {"matches", matches}, {"matchFar", matchFar}, {"stories", stories}, {"words", words}, {"pictureFonts", pictureFonts}, {"mixedColors", mixedColors}, {"growth", growth},
        {"bones", bones}, {"movingParts", movingParts}, {"flatLevels", flatLevels}, {"drawnBodies", drawnBodies}, {"swings", swings}, {"tiledMaps", tiledMaps}, {"flatGames", [&] { flatGames(assets); }},
        {"inspection", inspection}, {"variables", variables}, {"solidParts", solidParts}, {"handShapes", handShapes}, {"voxels", voxels}, {"followers", [&] { followers(assets); }},
        {"blackShapes", blackShapes}, {"flowingKeys", flowingKeys}, {"linesToWrite", linesToWrite}, {"springyKeys", springyKeys},
        {"expandedScreens", expandedScreens}, {"expandedShapes", expandedShapes}, {"expandedLooks", expandedLooks}, {"expandedMotion", expandedMotion}});
}
