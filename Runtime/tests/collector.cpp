// Runs each script of ScriptCollector in a small level, with a player who walks and presses all keys, and in the same level
// without it. A script that stops, or that changes nothing, is a fault. Give a name to see what it changes.
#include <engine/component.hpp>
#include <engine/flat.hpp>
#include <engine/interface.hpp>
#include <engine/log.hpp>
#include <engine/math.hpp>
#include <engine/world.hpp>
#include <cstring>
#include <filesystem>
#include <iostream>
#include <numeric>
using namespace engine;
static int faults = 0;
#define CHECK(x)                                                    \
    if (!(x))                                                       \
    faults++, std::cerr << "Failed line " << __LINE__ << " " << #x << "\n"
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
Object thing(const char* name, Vec3 at, Vec3 scale, Body body, std::vector<Component> parts = {}) {
    Object o;
    o.name = name, o.transform.position = at, o.transform.scale = scale, o.body = body, o.components = std::move(parts);
    return o;
}
std::vector<std::string> marksOf(const std::string& type) {
    for (auto& r : rows)
        if (type == r.type)
            return splitNames(r.marks, ';');
    return {};
}
struct Sum { // Of all that somebody can see, by its kind.
    std::map<std::string, uint64_t> of;
    void add(const char* kind, float value) {
        auto& h = of.try_emplace(kind, 14695981039346656037ull).first->second;
        h = (h ^ uint64_t(int64_t(std::round(double(value) * 1000)))) * 1099511628211ull;
    }
    void add(const char* kind, Vec3 v) { add(kind, v.x), add(kind, v.y), add(kind, v.z); }
    void add(const char* kind, const std::string& s) {
        for (char c : s)
            add(kind, float(c));
    }
};
struct Result {
    Sum seen;
    bool stopped = false;
};
Result play(const ComponentType& type, bool with, int steps) {
    Level level;
    auto marks = marksOf(type.name);
    const auto has = [&](const char* mark) { return std::find(marks.begin(), marks.end(), mark) != marks.end(); };
    const bool flat = has("flat") || has("above");
    if (flat)
        level = flatLevel(has("above") ? Plane::Above : Plane::Side);
    Component own{type.name};
    int next = 20;
    for (auto& f : type.fields) // What it turns on has numbers of its own.
        if (f.whole && f.high == 64 && f.help.starts_with("On "))
            own.values[f.name] = float(next++);
    Vec3 at = flat ? Vec3{4, 1, 0} : Vec3{0, 1, 4};
    level.objects.push_back(thing("Floor", {0, -.5f, 0}, flat ? Vec3{200, 1, 4} : Vec3{200, 1, 200}, has("above") ? Body::None : Body::Fixed));
    auto o = thing("Thing", at, {1, 1, 1}, has("dynamic") ? Body::Dynamic : has("solid") || has("trigger") ? Body::Fixed : Body::None);
    o.trigger = has("trigger");
    if (has("sound") || has("loop"))
        o.sound.file = "hit.wav", o.sound.start = SoundSource::Start::Script, o.sound.loop = has("loop");
    if (has("lamp"))
        o.components.push_back({"Lamp", {{"kind", 0}}});
    if (has("sprite"))
        o.components.push_back({"Sprite"});
    if (has("health"))
        o.components.push_back({"HealthComponent", {{"who", 1}}});
    for (auto& m : marks) {
        const auto cut = m.find('=');
        const auto name = m.substr(0, cut), value = cut == m.npos ? "" : m.substr(cut + 1);
        if (name == "text")
            own.text = value;
        else if (name == "with")
            o.components.push_back(value == "Move" ? Component{"Move", {{"x", 3}, {"z", 2}, {"seconds", 2}}} : value == "Orbit" ? Component{"SpiralPathComponent"} : value == "Tip" ? Component{"KeepSpinningComponent", {{"x", 60}, {"y", 0}}} : Component{value + "Component"});
        else if (name == "at") {
            const auto v = splitNames(value, '/');
            o.transform.position = {std::stof(v.at(0)), std::stof(v.at(1)), std::stof(v.at(2))};
        } else if (name == "turn") {
            const auto v = splitNames(value, '/');
            o.transform.rotation = {std::stof(v.at(0)), std::stof(v.at(1)), std::stof(v.at(2))};
        } else if (name == "scale") {
            const auto v = splitNames(value, '/');
            o.transform.scale = {std::stof(v.at(0)), std::stof(v.at(1)), std::stof(v.at(2))};
        } else if (cut != m.npos)
            own.values[name] = std::stof(value);
    }
    if (with)
        o.components.push_back(own);
    level.objects.push_back(o);
    const auto side = [&](Vec3 v) { return flat ? Vec3{v.x + v.z, v.y, 0} : v; };
    level.objects.push_back(thing("Target", side({5, 1, 6}), {1, 1, 1}, Body::None));
    level.objects.push_back(thing("Mover", side({-5, 1, 6}), {1, 1, 1}, Body::Fixed, {{"Move", {{"x", 4}, {"seconds", 2}}}, {"Spin", {{"y", 90}}}}));
    level.objects.push_back(thing("Crate", side({-1, 4, 5}), {.6f, .6f, .6f}, Body::Dynamic));
    level.objects.push_back(thing("Foe", side({2, 1, 3}), {.8f, 1.8f, .8f}, Body::Fixed, {{"HealthComponent", {{"who", 1}, {"most", 40}}}}));
    level.objects.push_back(thing("Button", side({1.5f, .5f, 2}), {.4f, .4f, .4f}, Body::None));
    level.objects.push_back(thing("Hidden", side({-3, 1, 9}), {.5f, .5f, .5f}, Body::Dynamic));
    level.objects.push_back(thing("Wall", side({0, 2, 12}), {10, 4, 1}, Body::Fixed));
    if (has("day"))
        level.objects.push_back(thing("Day", {}, {1, 1, 1}, Body::None, {{"Day", {{"hour", 5}, {"minutes", .2f}}}}));
    level.objects.push_back(thing("Driver", {}, {1, 1, 1}, Body::None, {{"TestDriver"}}));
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
    Result out;
    auto& sum = out.seen;
    for (int i = 0; i < steps; i++) {
        const float t = std::fmod(float(i) * dt, 12.f), beat = std::fmod(t, 2.f);
        const auto down = [&](float from, float to) { return beat > from && beat < to; };
        const bool jump = down(.8f, .95f);
        const bool keys[]{down(.2f, .3f) || down(.6f, .7f), down(.4f, .5f), jump, down(1.1f, 1.2f), down(1.85f, 1.95f), t > 7 && t < 8.5f, down(.55f, .85f) || down(1.2f, 1.6f)};
        for (size_t k = 0; k < std::size(keys); k++)
            parts.press(Act(k), keys[k], "key");
        // Stands, goes to the thing, stands on it or in it, goes away along the side, and comes back.
        if (i % 720 == int(4 / dt))
            who->place(at + Vec3{0, .8f, 0}), velocity = {};
        if (i % 720 == int(9.5f / dt))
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
        sum.add("view", left), sum.add("view", up);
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
            sum.add("tint", float(n)), sum.add("tint", Vec3{tint.color.r, tint.color.g, tint.color.b}), sum.add("tint", tint.part), sum.add("tint", tint.glow);
        const auto camera = parts.view(&*who, yaw, pitch, 70);
        sum.add("view", camera ? camera->fov + camera->ortho : 0);
        if (camera && !small)
            sum.add("view", camera->eye - who->feet());
        else if (camera)
            sum.add("view", camera->eye);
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
            sum.add("sound", float(s.object)), sum.add("sound", s.volume);
        sum.add("player", who->feet()), sum.add("player", home);
        const auto stride = parts.stride();
        sum.add("player", stride.speed + stride.run * 2 + stride.jump * 3 + stride.gravity * 4), sum.add("player", who->height());
        sum.add("time", parts.slowed());
        sum.add("picture", parts.mood(PostSettings{}).exposure), sum.add("picture", parts.mood(PostSettings{}).fog);
        const auto& air = parts.air();
        sum.add("weather", air.hour), sum.add("weather", air.rain), sum.add("weather", air.snow), sum.add("weather", air.clouds);
        for (auto& l : parts.lamps(sim.matrices()))
            sum.add("lamp", l.intensity), sum.add("lamp", Vec3{l.color.r, l.color.g, l.color.b});
        sum.add("exit", float(bool(parts.leaving())));
        sum.add("concealed", parts.concealed());
        sum.add("vibration", parts.rumble().strong + parts.rumble().weak);
    }
    if (parts.memory({1}).saved.size() != level.objects[1].components.size())
        out.stopped = true;
    out.stopped |= parts.running() != expected;
    return out;
}
} // namespace
int main(int count, char** names) {
    try {
        registerComponent({"TestDriver", "", {}, ComponentType::Needs::Nothing, makeBehaviour<Driver>});
        for (auto& p : scriptProblems())
            faults++, std::cerr << p << "\n";
        const std::filesystem::path folder = names[1];
        size_t scripts = 0;
        for (auto& e : std::filesystem::recursive_directory_iterator(folder)) {
            const auto name = e.path().stem().string();
            if (e.path().extension() != ".cpp" || std::none_of(std::begin(rows), std::end(rows), [&](auto& r) { return name == r.type; }))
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
            const auto marks = marksOf(name);
            const int steps = std::find(marks.begin(), marks.end(), "long") != marks.end() ? 2400 : 720;
            const auto with = play(*type, true, steps), without = play(*type, false, steps);
            std::string changes;
            for (auto& [kind, hash] : with.seen.of)
                if (auto it = without.seen.of.find(kind); it == without.seen.of.end() || it->second != hash)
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
