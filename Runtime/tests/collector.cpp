// Runs each script of ScriptCollector in a small level, with a player who walks and presses all keys, and in the same level
// without it. A script that stops, or that changes nothing, is a fault. Give a name to see what it changes.
// rules() has a small level for each rule that this does not see, such as what a script must remember in a saved game.
#include <iostream>
static int faults = 0;
#define CHECK(x)                                                    \
    if (!(x))                                                       \
        faults++, std::cerr << "Failed line " << __LINE__ << " " << #x << "\n"
#include "check.hpp"
#include <engine/flat.hpp>
#include <engine/interface.hpp>
#include <engine/log.hpp>
#include <engine/world.hpp>
#include <numeric>
namespace {
#include "collector.inl"
constexpr float dt = 1 / 60.f;
struct Driver : Behaviour { // Everything that a script can wait for.
    float time = 0;
    bool one = false, two = false;
    int step = 0;
    explicit Driver(const Component&) {}
    void start() override { world->keep("health", 100), world->keep("coins", 5), world->keep("wood", 30), world->keep("deaths", 0); }
    void hurt(size_t who, float amount, Vec3) override {
        if (who == player)
            world->keep("harm", world->kept("harm") + amount), world->keep("health", std::clamp(world->kept("health") - amount, 1.f, 100.f));
    }
    void update(float seconds) override {
        time += seconds, step++;
        if (const bool on = std::fmod(time, 4.f) > 1 && std::fmod(time, 4.f) < 3; on != one)
            world->send(1, one = on);
        if (const bool on = std::fmod(time, 3.f) > 2; on != two)
            world->send(2, two = on);
        const auto each = [&](float every, float at) { return step % int(every / dt) == int(at / dt); };
        if (each(1, .5f))
            world->keep("coins", world->kept("coins") + 1);
        if (each(2, 1.2f))
            world->hurt(player, 12, {0, 1, 2});
        if (each(1.5f, .7f))
            world->hurt(1, 12, world->middle()), world->hurt(world->find("Foe")[0], 10, world->middle());
        if (each(6, 5.5f))
            world->keep("health", 0), world->keep("deaths", world->kept("deaths") + 1);
        if (each(6, 5.6f))
            world->keep("health", 100);
        if (each(3, 2.f))
            world->noise({3, 1, 3}, 50);
        if (time > 5)
            world->air().rain = .6f;
    }
};
struct Seen { // All that somebody can see, by its kind.
    std::map<std::string, uint64_t> of;
    bool stopped = false;
    void add(const char* kind, std::same_as<float> auto... values) {
        auto& h = of.try_emplace(kind, 14695981039346656037ull).first->second;
        for (float value : {values...})
            h = (h ^ uint64_t(int64_t(std::round(double(value) * 1000)))) * 1099511628211ull;
    }
    void add(const char* kind, Vec3 v) { add(kind, v.x, v.y, v.z); }
    void add(const char* kind, Color c) { add(kind, c.r, c.g, c.b); }
    void add(const char* kind, const std::string& s) {
        for (char c : s)
            add(kind, float(c));
    }
};
Seen play(const ComponentType& type, bool with) {
    const auto found = marked.find(type.name);
    const auto marks = found == marked.end() ? std::vector<std::string>{} : splitNames(found->second, ';');
    const auto has = [&](const char* mark) { return std::find(marks.begin(), marks.end(), mark) != marks.end(); };
    const bool flat = has("flat");
    Level level = flat ? flatLevel(Plane::Side) : Level{};
    Component own{type.name};
    int next = 20;
    for (auto& f : type.fields) // What it turns on has numbers of its own.
        if (f.whole && f.high == 64 && f.help.starts_with("On "))
            own.values[f.name] = float(next++);
    Vec3 at = flat ? Vec3{4, 1, 0} : Vec3{0, 1, 4};
    auto o = thing("Thing", at, {1, 1, 1}, has("dynamic") ? Body::Dynamic : has("solid") || has("trigger") ? Body::Fixed : Body::None);
    o.trigger = has("trigger");
    if (has("sound") || has("loop"))
        o.sound.file = "hit.wav", o.sound.start = SoundSource::Start::Script, o.sound.loop = has("loop");
    if (has("lamp"))
        o.components.push_back({"Lamp", {{"kind", 0}}});
    if (has("health"))
        o.components.push_back({"HealthComponent", {{"who", 1}}});
    for (auto& m : marks) {
        const auto cut = m.find('=');
        const auto name = m.substr(0, cut), value = cut == m.npos ? "" : m.substr(cut + 1);
        const auto place = [&] {
            const auto v = splitNames(value, '/');
            return Vec3{std::stof(v.at(0)), std::stof(v.at(1)), std::stof(v.at(2))};
        };
        if (name == "text")
            own.text = value;
        else if (name == "with")
            o.components.push_back(value == "Move" ? Component{"Move", {{"x", 3}, {"z", 2}, {"seconds", 2}}} : value == "Orbit" ? Component{"SpiralPathComponent"} : value == "Tip" ? Component{"KeepSpinningComponent", {{"x", 60}, {"y", 0}}} : Component{value + "Component"});
        else if (name == "at")
            o.transform.position = place();
        else if (name == "turn")
            o.transform.rotation = place();
        else if (name == "scale")
            o.transform.scale = place();
        else if (cut != m.npos)
            own.values[name] = std::stof(value);
    }
    if (with)
        o.components.push_back(own);
    const auto side = [&](Vec3 v) { return flat ? Vec3{v.x + v.z, v.y, 0} : v; };
    level.objects = {thing("Floor", {0, -.5f, 0}, flat ? Vec3{200, 1, 4} : Vec3{200, 1, 200}, Body::Fixed),
                     o,
                     thing("Target", side({5, 1, 6})),
                     thing("Mover", side({-5, 1, 6}), {1, 1, 1}, Body::Fixed, {{"Move", {{"x", 4}, {"seconds", 2}}}, {"Spin", {{"y", 90}}}}),
                     thing("Crate", side({-1, 4, 5}), {.6f, .6f, .6f}, Body::Dynamic),
                     thing("Foe", side({2, 1, 3}), {.8f, 1.8f, .8f}, Body::Fixed, {{"HealthComponent", {{"who", 1}, {"most", 40}}}}),
                     thing("Button", side({1.5f, .5f, 2}), {.4f, .4f, .4f}),
                     thing("Hidden", side({-3, 1, 9}), {.5f, .5f, .5f}, Body::Dynamic),
                     thing("Wall", side({0, 2, 12}), {10, 4, 1}, Body::Fixed),
                     thing("Driver", {}, {1, 1, 1}, Body::None, {{"TestDriver"}})};
    if (has("day"))
        level.objects.push_back(thing("Day", {}, {1, 1, 1}, Body::None, {{"Day", {{"hour", 5}, {"minutes", .2f}}}}));
    size_t expected = 0;
    for (auto& all : level.objects)
        expected += all.components.size();
    static Jobs jobs;
    Physics sim(level);
    Components parts(sim);
    Sounds sounds(level, false);
    Regions world(level, sim, parts, sounds, jobs);
    std::optional<Character> who;
    std::optional<FlatPlayer> small;
    Vec3 velocity{}, home{};
    if (flat)
        small.emplace(level), small->enter(who, sim, {});
    else
        who.emplace(sim, Vec3{});
    float yaw = 0, pitch = 0;
    Seen sum;
    for (int i = 0; i < 720; i++) {
        const float t = float(i) * dt, beat = std::fmod(t, 2.f);
        const auto down = [&](float from, float to) { return beat > from && beat < to; };
        const bool jump = down(.8f, .95f);
        const bool keys[]{down(.2f, .3f) || down(.6f, .7f), down(.4f, .5f), jump, down(1.1f, 1.2f), down(1.85f, 1.95f), t > 7 && t < 8.5f, down(.55f, .85f) || down(1.2f, 1.6f)};
        for (size_t k = 0; k < std::size(keys); k++)
            parts.press(Act(k), keys[k], "key");
        // Stands, goes to the thing, stands on it or in it, goes away along the side, and comes back.
        if (i == int(4 / dt))
            who->place(at + Vec3{0, .8f, 0}), velocity = {};
        if (i == int(9.5f / dt))
            who->place({}), velocity = {};
        const float ahead = t > 1.5f && t < 2.8f ? 1.f : t > 6 && t < 7 ? -1.f : t > 10.5f ? 1.f : 0.f, across = t > 5 && t < 6 ? 1.f : 0.f;
        if (t > 8.5f && t < 9.2f)
            yaw += dt * 2, pitch = -.3f;
        else if (t < .1f)
            yaw = pitch = 0;
        const auto look = heading(yaw) * std::cos(pitch) + Vec3{0, std::sin(pitch), 0};
        const auto wish = (heading(yaw) * ahead + Vec3{heading(yaw).z, 0, -heading(yaw).x} * across) * parts.stride().speed;
        const bool jumps = beat > .8f && beat - dt <= .8f;
        velocity = small ? small->walk(*who, velocity, ahead, across, false, jumps, jump, dt) : walk(*who, velocity, wish, jumps, dt, parts.stride());
        parts.steer(small ? Vec3{ahead, across, 0} : wish, look);
        parts.step(dt, &*who);
        parts.settle(*who, velocity, home, small ? &*small : nullptr);
        world.update(who->feet());
        const auto [left, up] = parts.turned();
        yaw += left, pitch = std::clamp(pitch + up, -1.4f, 1.4f);
        sum.add("view", left, up);
        for (size_t n = 0; n < level.objects.size() && n < parts.size(); n++) {
            const auto m = parts.pose(n);
            for (float v : m.m)
                sum.add(n == 1 ? "own pose" : "others", std::isfinite(v) ? v : 1e6f);
            sum.add(n == 1 ? "own shown" : "others shown", float(parts.hidden().contains(n)));
        }
        for (auto& [name, value] : parts.kept())
            sum.add("numbers", name), sum.add("numbers", value);
        for (int c = 1; c <= 64; c++)
            sum.add("channels", float(parts.on(c)));
        for (auto& [n, tint] : parts.tints())
            sum.add("tint", tint.color), sum.add("tint", float(n), tint.part, tint.glow);
        const auto camera = parts.view(&*who, yaw, pitch, 70);
        if (camera)
            sum.add("view", camera->fov + camera->ortho), sum.add("view", small ? camera->eye : camera->eye - who->feet());
        for (auto& [n, c] : parts.controls()) {
            sum.add("screen", fillText(c->settings.text, parts.kept()));
            for (auto& [name, value] : c->settings.values)
                sum.add("screen", value);
        }
        for (auto& p : parts.particles()) {
            sum.add("particles", float(p.all.size()));
            for (auto& one : p.all)
                CHECK(std::isfinite(length(one.position)) && std::isfinite(one.size) && std::isfinite(one.opacity));
        }
        for (auto& s : parts.sounds())
            sum.add("sound", float(s.object), s.volume);
        sum.add("player", who->feet()), sum.add("player", home);
        const auto stride = parts.stride();
        sum.add("player", stride.speed + stride.run * 2 + stride.jump * 3 + stride.gravity * 4, who->height());
        sum.add("time", parts.slowed());
        const auto picture = parts.mood({});
        sum.add("picture", picture.exposure, picture.fog, picture.saturation, picture.contrast), sum.add("picture", picture.warmth, picture.vignette);
        const auto& air = parts.air();
        sum.add("weather", air.hour, air.rain, air.snow, air.clouds);
        for (auto& l : parts.lamps(sim.matrices()))
            sum.add("lamp", l.intensity), sum.add("lamp", l.color);
        sum.add("exit", float(bool(parts.leaving())));
        sum.add("concealed", parts.concealed());
        sum.add("vibration", parts.rumble().strong + parts.rumble().weak);
    }
    sum.stopped = parts.memory({1}).saved.size() != level.objects[1].components.size() || parts.running() != expected;
    return sum;
}
struct Ear : Behaviour { // Counts the damage of each object, and of the player as "harm".
    explicit Ear(const Component&) {}
    void hurt(size_t who, float amount, Vec3) override {
        const auto name = who == player ? std::string("harm") : world->object(who).name;
        world->keep(name, world->kept(name) + amount);
    }
};
struct Switch : Behaviour { // Turns channel 1 on, and it stays on in a saved game.
    bool sent = false;
    explicit Switch(const Component&) {}
    void update(float) override {
        if (!sent)
            world->send(1, sent = true);
    }
    std::vector<float> save() const override { return {float(sent)}; }
    void load(const std::vector<float>& v) override {
        if ((sent = v.at(0) > 0))
            world->send(1, true);
    }
};
Component with(const char* type, const std::vector<std::pair<const char*, double>>& values = {}, std::string text = {}) {
    Component c{type};
    for (auto& [name, value] : values)
        c.values[name] = float(value);
    c.text = std::move(text);
    return c;
}
bool same(float a, float b) { return std::abs(a - b) < .01f; }
struct Stage { // A level that runs, is saved, and goes on in another Stage.
    Level level;
    Physics sim;
    Components parts;
    Character who;
    explicit Stage(const Level& l, const Stage* before = nullptr)
        : level(l), sim(level), parts(sim, before ? before->parts.kept() : std::map<std::string, float>{}, before ? &*before->saved : nullptr), who(sim, before ? before->who.feet() : Vec3{}) {}
    std::optional<Components::Memory> saved;
    void run(float seconds, bool use = false) {
        for (int i = 0; i < int(std::round(seconds / dt)); i++)
            parts.press(Act::Use, use, "E"), parts.steer({}, {0, 0, 1}), parts.step(dt, &who);
    }
    void press() { run(.1f), run(.1f, true), run(.1f); }
    bool keeps(std::initializer_list<std::pair<const char*, float>> numbers) const {
        return std::ranges::all_of(numbers, [&](auto& n) { return same(parts.kept(n.first), n.second); });
    }
    Stage& save() {
        std::vector<size_t> all(level.objects.size());
        std::iota(all.begin(), all.end(), size_t(0));
        saved = parts.memory(all);
        return *this;
    }
};
Level small(std::vector<Object> objects, Plane plane = Plane::None) {
    Level level = plane == Plane::None ? Level{} : flatLevel(plane);
    level.objects.push_back(thing("Floor", {0, -.5f, 0}, {50, 1, 50}, plane == Plane::Above ? Body::None : Body::Fixed));
    level.objects.push_back(thing("Ear and switch", {}, {1, 1, 1}, Body::None, {{"TestEar"}, {"TestSwitch"}}));
    for (auto& o : objects)
        level.objects.push_back(std::move(o));
    return level;
}
size_t indexOf(const Stage& s, const char* name) {
    for (size_t i = 0; i < s.level.objects.size(); i++)
        if (s.level.objects[i].name == name)
            return i;
    throw std::runtime_error(std::string("no object ") + name);
}
void rules() {
    const auto at = [](const char* name, Vec3 place, std::vector<Component> parts = {}, Body body = Body::None) { return thing(name, place, {1, 1, 1}, body, std::move(parts)); };
    { // Damage that a script adds.
        const auto twin = [&](const char* name, const char* others) { return at(name, {5, 1, 0}, {with("LinkedHealthComponent", {}, others)}); };
        Stage pair(small({twin("A", "B"), twin("B", "A")}));
        const size_t a = indexOf(pair, "A");
        pair.run(.1f), pair.parts.hurt(a, 10, {}), pair.run(1);
        CHECK(pair.keeps({{"A", 10}, {"B", 10}}));
        pair.parts.hurt(a, 10, {}), pair.parts.hurt(a + 1, 10, {}), pair.run(1); // Both at once.
        CHECK(pair.keeps({{"A", 30}, {"B", 30}}));
        for (bool both : {false, true}) { // A flame, in each step, on one and then on both.
            for (int i = 0; i < 10; i++) {
                pair.parts.hurt(a, 1, {});
                if (both)
                    pair.parts.hurt(a + 1, 1, {});
                pair.run(dt);
            }
            pair.run(1);
            CHECK(pair.keeps({{"A", both ? 60.f : 40.f}, {"B", both ? 60.f : 40.f}}));
        }
        Stage chain(small({twin("A", "B"), twin("B", "C"), at("C", {})}));
        chain.run(.1f), chain.parts.hurt(a, 10, {}), chain.run(1);
        CHECK(chain.keeps({{"A", 10}, {"B", 10}, {"C", 10}}));

        Stage critical(small({at("A", {3, 1, 0}, {with("HealthComponent", {{"who", 1}, {"most", 15}})}), at("B", {5, 1, 0}), at("C", {7, 1, 0}), at("Rule", {}, {with("CriticalHitComponent", {{"chance", 100}, {"times", 2}})})}));
        critical.run(.1f);
        const auto from = critical.who.feet() + Vec3{0, critical.who.height() / 2, 0};
        critical.parts.hurt(a + 1, 10, from), critical.parts.hurt(a + 2, 10, from), critical.run(1);
        CHECK(critical.keeps({{"B", 20}, {"C", 20}}));
        critical.parts.hurt(a, 20, from), critical.run(1); // The extra hit comes too late: A is gone.
        critical.parts.hurt(a + 1, 10, from), critical.run(1);
        CHECK(critical.keeps({{"B", 40}}));

        Stage back(small({at("A", {0, 1, 5}, {with("BackstabBonusComponent", {{"times", 3}})})}));
        for (float side : {-9.f, 9.f}) // One of them is behind it.
            back.run(.1f), back.parts.hurt(a, 10, {0, 1, 5 + side}), back.parts.hurt(a, 7, {0, 1, 5 + side}), back.run(1);
        CHECK(back.keeps({{"A", 17 + 51}}));

        Stage bleeds(small({at("A", {0, 1, 5}, {with("BleedWhenHitComponent", {{"part", 1}, {"seconds", 2}})})}));
        bleeds.run(.1f), bleeds.parts.hurt(a, 10, {}), bleeds.run(5);
        const float once = bleeds.parts.kept("A");
        bleeds.parts.hurt(a, 10, {}), bleeds.run(5);
        CHECK(once > 15 && once < 21 && bleeds.keeps({{"A", once * 2}}));
    }
    { // Puzzles in a saved game.
        auto tile = at("Tile", {0, -.45f, 0}, {}, Body::Fixed), other = at("Tile", {9, -.45f, 0}, {}, Body::Fixed);
        const auto paint = at("Rule", {20, 1, 0}, {with("PaintTilesComponent", {{"channel", 5}, {"wipes", 1}}, "Tile")});
        Stage solved(small({tile, paint}));
        solved.run(.1f);
        CHECK(solved.parts.on(5));
        Stage later(solved.level, &solved.save());
        later.who.place({15, .1f, 0}), later.run(.1f);
        CHECK(later.parts.on(5));
        Stage half(small({tile, other, paint}));
        half.run(.1f);
        Stage rest(half.level, &half.save());
        rest.run(.1f), rest.who.place({9, .1f, 0}), rest.run(.2f);
        CHECK(!half.parts.on(5) && rest.parts.on(5));
        Stage gone(half.level, &half.save());
        gone.who.place({9, .1f, 0}), gone.run(.1f);
        CHECK(gone.parts.on(5));

        Stage hunt(small({at("Gem", {0, 1, 1}), at("Gem", {0, 1, 1.2f}), at("Rule", {20, 1, 0}, {with("HiddenObjectHuntComponent", {{"channel", 5}}, "Gem")})}));
        hunt.press();
        Stage found(hunt.level, &hunt.save());
        CHECK(found.parts.hidden().size() == 1);
        found.press();
        CHECK(found.parts.on(5) && found.parts.hidden().size() == 2);

        Stage lamps(small({at("L", {0, 1, 1}), at("L", {0, 1, 9}), at("Rule", {20, 1, 0}, {with("LightsOutComponent", {{"channel", 5}, {"next", 2}}, "L")})}));
        lamps.press();
        Stage lit(lamps.level, &lamps.save());
        lit.run(.1f);
        CHECK(lamps.parts.tints().size() == 1 && lit.parts.tints().size() == 1);
    }
    { // A channel that is on in a saved game does not go on again.
        Stage first(small({at("Wave", {3, 1, 0}, {with("ShockwavePulseComponent", {{"every", 0}, {"channel", 1}})}), at("Target", {4, 1, 0}), at("Dice", {}, {with("DiceRollComponent", {{"sides", 1000000}}, "dice")}),
                           at("Pick", {}, {with("RandomPickerComponent", {{"from", 10}, {"count", 50}})}), at("Pulse", {}, {with("PulseGateComponent", {{"channel", 5}})}), at("Go", {}, {with("ReadySetGoComponent", {{"go", 6}})}),
                           at("Color", {}, {with("RandomColorComponent")}), at("Roll", {}, {with("RollOnSignalComponent", {{"seconds", 1}})}), at("Paper", {}, {with("ConfettiBurstComponent")}),
                           at("Toast", {}, {with("ToastMessageComponent", {{"seconds", 1}}, "Hello")}), at("Names", {}, {with("CreditsRollComponent", {{"speed", 2000}}, "One | Two")}), at("Type", {}, {with("TypewriterTextComponent", {{"wait", 0}}, "Hello")})}));
        const auto channels = [](const Stage& s) {
            std::vector<int> all;
            for (int c = 10; c <= 60; c++)
                if (s.parts.on(c))
                    all.push_back(c);
            return all;
        };
        first.run(2.5f);
        CHECK(first.parts.kept("Target") > 0 && first.parts.kept("dice") > 0 && channels(first).size() == 1 && !first.parts.on(5) && !first.parts.on(6));
        Stage later(first.level, &first.save());
        float moved = 0;
        const size_t roll = indexOf(later, "Roll"), color = indexOf(later, "Color");
        bool shows = false, pulse = false;
        for (int i = 0; i < 180; i++) {
            later.run(dt), pulse |= later.parts.on(5), moved += std::abs(later.parts.pose(roll).m[5] - 1);
            for (auto& p : later.parts.particles())
                shows |= !p.all.empty() && p.all.size() != 64; // 64: the ring of the wave.
            for (auto& [n, c] : later.parts.controls()) {
                auto& v = c->settings.values;
                const auto& text = c->settings.text;
                shows |= (text == "One" && v["opacity"] > 0) || (same(v["anchor_y"], .15f) && v["x"] < 799) || (same(v["anchor_y"], .9f) && !text.empty());
            }
        }
        CHECK(same(later.parts.kept("Target"), first.parts.kept("Target")) && same(later.parts.kept("harm"), first.parts.kept("harm")));
        CHECK(same(later.parts.kept("dice"), first.parts.kept("dice")));
        CHECK(channels(later) == channels(first));
        CHECK(!pulse && moved < .001f && !shows);
        CHECK(later.parts.on(6)); // The race begins, also when the game was saved while it counted.
        const auto a = first.parts.tints().at(color).color, b = later.parts.tints().at(color).color;
        CHECK(same(a.r, b.r) && same(a.g, b.g) && same(a.b, b.b));
    }
    { // 2D.
        Stage scroll(small({at("View", {0, 3, 0}, {with("AutoScrollComponent")})}, Plane::Side));
        scroll.run(5);
        Stage later(scroll.level, &scroll.save());
        later.run(dt);
        CHECK(scroll.parts.look().at.x > 9 && std::abs(later.parts.look().at.x - scroll.parts.look().at.x) < .1f);

        std::vector<Object> pipes;
        for (float x : {10.f, 15.f, 20.f, 25.f})
            pipes.push_back(at("Pipe", {x, 1, 0}, {with("ScrollingPipeComponent", {{"wide", 20}})}));
        Stage endless(small(pipes, Plane::Side));
        for (int i = 0; i < 1200; i++) {
            const size_t one = indexOf(endless, "Pipe");
            float before[4];
            for (size_t n = 0; n < 4; n++)
                before[n] = endless.parts.position(one + n).x;
            endless.run(dt);
            for (size_t n = 0; n < 4; n++)
                CHECK(endless.parts.position(one + n).x < before[n] || before[n] < -9.9f);
        }

        Stage above(small({at("Ball", {0, 0, 0}, {with("ConstantSpeedBallComponent", {{"x", 1}, {"z", 0}})}, Body::Dynamic)}, Plane::Above));
        above.run(1);
        const auto ball = above.parts.position(indexOf(above, "Ball"));
        CHECK(ball.x > 3 && std::abs(ball.y) < .1f);
        Stage heavy(small({at("Stone", {0, 0, 0}, {with("GravityScaleComponent")}, Body::Dynamic)}, Plane::Above));
        heavy.run(1);
        CHECK(std::abs(heavy.parts.position(indexOf(heavy, "Stone")).y) < .1f);
    }
    for (auto* type : {"NumberBarScreenComponent", "TypewriterTextComponent", "LuckyBoxComponent", "FishingSpotComponent"})
        for (auto* text : {" ", " | "}) { // Stops with a message, and does not end the program.
            Stage empty(small({at("Thing", {0, 1, 1}, {with(type, {}, text)})}));
            empty.run(1), empty.press();
            CHECK(empty.parts.running() == 2);
        }
}
} // namespace
int main(int count, char** names) {
    try {
        registerComponent({"TestDriver", "", {}, ComponentType::Needs::Nothing, makeBehaviour<Driver>});
        registerComponent({"TestEar", "", {}, ComponentType::Needs::Nothing, makeBehaviour<Ear>});
        registerComponent({"TestSwitch", "", {}, ComponentType::Needs::Nothing, makeBehaviour<Switch>});
        if (count == 2)
            rules();
        for (auto& p : scriptProblems())
            faults++, std::cerr << p << "\n";
        size_t scripts = 0;
        for (auto& e : fs::recursive_directory_iterator(names[1])) {
            const auto name = e.path().stem().string();
            if (e.path().extension() != ".cpp" || !(marked.contains(name) || plain.contains(name)))
                continue;
            if (count > 2 && std::none_of(names + 2, names + count, [&](const char* n) { return name == std::string(n) + "Component" || e.path().parent_path().filename() == n; }))
                continue;
            scripts++;
            auto* type = findComponent(name);
            if (!type) {
                faults++, std::cerr << name << ".cpp has no type with this name\n";
                continue;
            }
            for (auto& f : type->fields)
                if (f.help.empty() || f.value < f.low || f.value > f.high)
                    faults++, std::cerr << name << ": the field " << f.name << " has no help or a wrong default\n";
            const auto with = play(*type, true), without = play(*type, false);
            std::string changes;
            for (auto& [kind, hash] : with.of)
                if (auto it = without.of.find(kind); it == without.of.end() || it->second != hash)
                    changes += (changes.empty() ? "" : ", ") + kind;
            if (with.stopped) {
                const auto last = logHistory();
                faults++, std::cerr << name << " stopped: " << (last.empty() ? "" : last.back().text) << "\n";
            }
            if (changes.empty())
                faults++, std::cerr << name << " changes nothing\n";
            if (count > 2)
                std::cout << e.path().parent_path().filename().string() << " | " << name << " | " << changes << "\n";
        }
        std::cout << scripts << " scripts\n";
        CHECK(scripts > 0);
    } catch (const std::exception& e) {
        std::cerr << "Unexpected exception: " << e.what() << "\n";
        return 1;
    }
    return faults != 0;
}
