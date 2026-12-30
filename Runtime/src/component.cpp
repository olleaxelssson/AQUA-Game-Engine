#include "engine/climate.hpp"
#include <engine/animation.hpp>
#include <engine/course.hpp>
#include <engine/flat.hpp>
#include <engine/interface.hpp>
#include <engine/keyframes.hpp>
#include <engine/log.hpp>
#include <engine/math.hpp>
#include <engine/brain.hpp>
#include <engine/navigation.hpp>
#include <engine/states.hpp>
#include <engine/surface.hpp>
#include <engine/voxels.hpp>
#include <bx/math.h>
#include <charconv>
#include <chrono>
#include <format>
#include <unordered_map>
namespace engine {
std::unique_ptr<Behaviour> makeRagdoll(const Component& c); // ragdoll.cpp
std::unique_ptr<Behaviour> makeBoneFollow(const Component& c);
std::vector<ComponentType> screenTypes();                   // interface.cpp
std::vector<ComponentType> walkTypes();                     // navigation.cpp
std::vector<ComponentType> mindTypes();                     // brain.cpp
std::vector<ComponentType> flatTypes();                     // flat.cpp
std::vector<ComponentType> storyTypes();                    // story.cpp
std::vector<ComponentType> wordTypes();                     // words.cpp
std::vector<ComponentType> surfaceTypes();                  // surface.cpp
std::vector<ComponentType> elementTypes();                  // elements.cpp
std::vector<ComponentType> climateTypes();                  // climate.cpp
std::vector<ComponentType> bodyTypes();                     // ragdoll.cpp
std::vector<ComponentType> togetherTypes();                 // together.cpp
std::vector<ComponentType> scatterTypes();                  // scatter.cpp
namespace {
using Needs = ComponentType::Needs;
Vec3 vector(const Component& c) { return {c.values.at("x"), c.values.at("y"), c.values.at("z")}; }
int channelOf(const Component& c) { return int(c.values.at("channel")); }
struct Spin : Behaviour {
    Vec3 rate;
    int channel;
    float angle = 0;
    Matrix start0;
    explicit Spin(const Component& c) : rate(vector(c) * (pi / 180)), channel(channelOf(c)) {}
    void start() override {
        Transform t;
        t.rotation = world->object(self).transform.rotation;
        start0 = t.matrix();
    }
    void update(float dt) override {
        if (channel && !world->on(channel))
            dt = 0;
        angle = wrap(angle + length(rate) * dt);
        Matrix turned, own = pose({}, Quat::axis(unit(rate), angle));
        bx::mtxMul(turned.m, own.m, start0.m);
        world->move(self, world->object(self).transform.position, decompose(turned).rotation);
    }
    void inspect(Values& v) override { v("angle", angle); }
};
struct Move : Behaviour {
    Vec3 from, way;
    float seconds, wait, waiting = 0, part = 0, direction = 1;
    int channel;
    explicit Move(const Component& c)
        : way(vector(c)), seconds(c.values.at("seconds")), wait(c.values.at("wait")), channel(channelOf(c)) {}
    void start() override { from = world->object(self).transform.position; }
    void update(float dt) override {
        if (channel)
            direction = world->on(channel) ? 1.f : -1.f;
        else if (waiting > 0)
            waiting -= dt;
        if (waiting <= 0)
            part = std::clamp(part + direction * dt / seconds, 0.f, 1.f);
        if (!channel && waiting <= 0 && part == (direction > 0 ? 1.f : 0.f))
            direction = -direction, waiting = wait;
        world->move(self, from + way * ease(part), world->object(self).transform.rotation);
    }
    void inspect(Values& v) override { v("waiting", waiting), v("part", part), v("direction", direction); }
};
struct Switch : Behaviour {
    int channel, touching = 0;
    bool stay, sent = false;
    explicit Switch(const Component& c) : channel(channelOf(c)), stay(c.values.at("stay") > 0) {}
    void touch(size_t other, bool begin) override {
        if (other != player && world->object(other).body != Body::Dynamic)
            return;
        touching += begin ? 1 : -1;
        if (bool on = touching > 0 || (stay && sent); on != sent)
            world->send(channel, sent = on);
    }
    std::vector<float> save() const override { return {stay && sent ? 1.f : 0.f}; }
    void load(const std::vector<float>& v) override {
        if (v.at(0) > 0)
            world->send(channel, sent = true);
    }
};
struct Press : Behaviour {
    Act act;
    int channel;
    float near;
    std::string words;
    bool stay, sent = false, was = true; // was: a key that is down when the level begins does nothing.
    explicit Press(const Component& c) : act(Act(int(c.values.at("key")))), channel(channelOf(c)), near(c.values.at("near")), words(c.text), stay(c.values.at("stay") > 0) {}
    void update(float) override {
        auto* walker = world->walker();
        const bool down = walker && world->held(act), fresh = !std::exchange(was, down) && down;
        const float far = !walker || world->hidden().contains(self) ? INFINITY : near <= 0 ? 0 : away();
        const bool close = far <= std::max(near, 0.f), shares = close && near > 0 && !words.empty();
        const bool can = shares ? world->use(act, words, far) : fresh && close;
        if (close && !shares && !words.empty())
            world->hint(act, words, FLT_MAX); // One at an object goes before one for everywhere.
        bool holds = down;
        for (size_t i = 0; i < Partners{}.size(); i++)
            holds |= world->partner(i).acts[size_t(act)];
        if (bool on = stay ? sent != can : can || (sent && holds); on != sent)
            world->send(channel, sent = on);
    }
    std::vector<float> save() const override { return {stay && sent ? 1.f : 0.f}; }
    void load(const std::vector<float>& v) override {
        if (v.at(0) > 0)
            world->send(channel, sent = true);
    }
};
struct RumbleOn : Behaviour {
    int channel;
    Rumble most;
    float seconds, near, left = 0;
    bool was = false;
    explicit RumbleOn(const Component& c) : channel(channelOf(c)), most{c.values.at("strong"), c.values.at("weak")}, seconds(c.values.at("seconds")), near(c.values.at("near")) {}
    void update(float dt) override {
        const bool on = world->on(channel);
        if (on && !std::exchange(was, on))
            left = seconds;
        was = on;
        float part = seconds > 0 ? std::max(left, 0.f) / seconds : float(on);
        left -= dt;
        if (part <= 0 || !world->walker())
            return;
        if (near > 0)
            part *= std::max(0.f, 1 - length(world->position(self) - world->walker()->feet()) / near);
        world->rumble(most.strong * part, most.weak * part);
    }
    void inspect(Values& v) override { v("was", was); } // A door that is open already does not vibrate again.
};
struct Push : Behaviour {
    Vec3 speed;
    explicit Push(const Component& c) : speed(vector(c)) {}
    void touch(size_t other, bool begin) override {
        if (!begin || other == player || world->object(other).body != Body::Dynamic)
            return;
        auto along = unit(speed);
        world->physics().impulse(other, (speed - along * dot(world->physics().velocity(other), along)) * world->object(other).mass);
    }
};
struct Vanish : Behaviour {
    float delay, back, left = 0;
    enum { Here, Going, Gone } state = Here;
    explicit Vanish(const Component& c) : delay(c.values.at("delay")), back(c.values.at("back")) {}
    void touch(size_t other, bool begin) override {
        if (begin && state == Here && (other == player || world->object(other).body == Body::Dynamic))
            state = Going, left = delay;
    }
    void update(float dt) override {
        if (state == Here || (left -= dt) > 0)
            return;
        if (state == Going) {
            world->show(self, false);
            state = Gone, left = back > 0 ? back : INFINITY;
        } else {
            world->show(self, true);
            state = Here;
        }
    }
    std::vector<float> save() const override { return {float(state), left}; }
    void inspect(Values& v) override { v("left", left); }
    void load(const std::vector<float>& v) override { state = v.at(0) == 1 ? Going : v.at(0) == 2 ? Gone : Here, left = v.at(1); }
};
struct Animate : Behaviour {
    size_t clip, other;
    int channel;
    float fade, speed;
    std::vector<std::string> names;
    explicit Animate(const Component& c)
        : clip(size_t(c.values.at("clip"))), other(size_t(c.values.at("other"))), channel(channelOf(c)), fade(c.values.at("fade")), speed(c.values.at("speed")) {}
    void start() override {
        names = world->clips(self);
        if (std::max(clip, channel ? other : 0) >= names.size())
            throw std::runtime_error(names.empty() ? "no clips in the object or below it" : "it has only " + std::to_string(names.size()) + " clips, and the first is 0");
        update(0);
    }
    void update(float) override { world->animate(self, names[channel && world->on(channel) ? other : clip], fade, speed); }
};
// Turns an object towards the way it goes, in some steps.
void turnTo(Components& world, size_t object, Vec3 way, float dt) {
    if (world.looks(object))
        way = flat(world.aim());
    auto& t = world.object(object).transform;
    const float yaw = t.rotation.y;
    world.move(object, t.position, {0, yaw + wrap(-std::atan2(way.x, way.z) - yaw) * std::min(1.f, dt * 10), 0}); // bx turns the other way.
}
struct Pace { // How fast an object goes along the ground.
    float speed = 0;
    Vec3 flow{}; // The same with its direction.
    std::optional<Vec3> last;
    Vec3 step(Components& world, size_t object, float dt) { // The way that it goes, each second.
        auto& o = world.object(object);
        auto at = o.body == Body::Dynamic ? world.physics().position(object) : o.transform.position;
        auto way = (at - last.value_or(at)) * (1 / dt);
        last = at, way.y = 0;
        if (length(way) > 100) // It was put somewhere else.
            way = {};
        speed = mix(speed, length(way), std::min(1.f, dt * 10)); // Over 0.1 s: a body shakes a little.
        flow = flow + (way - flow) * std::min(1.f, dt * 10);
        return way;
    }
};
struct Feet { // Of the player.
    float high = 0, past = 0, up = 0; // high: seconds in the air, past: the same in the last step.
    std::optional<float> before;
    void step(const Character& walker, float dt) {
        const float y = walker.feet().y;
        up = y - before.value_or(y), past = std::exchange(high, walker.grounded() ? 0 : high + dt);
        before = y;
    }
    bool air() const { return high > .1f; } // Not for a step down.
};
struct Walk : Behaviour {
    size_t stand, walk;
    int run, jump;
    float pace, sprint, fade, high = 0; // high: seconds in the air.
    Pace gait;
    bool face;
    enum { Stands, Walks, Runs } state = Stands;
    std::vector<std::string> names;
    explicit Walk(const Component& c)
        : stand(size_t(c.values.at("stand"))), walk(size_t(c.values.at("walk"))), run(int(c.values.at("run"))), jump(int(c.values.at("jump"))), pace(c.values.at("pace")),
          sprint(c.values.at("sprint")), fade(c.values.at("fade")), face(c.values.at("face") > 0) {}
    void start() override {
        names = world->clips(self);
        if (std::max({int(stand), int(walk), run, jump}) >= int(names.size()))
            throw std::runtime_error(names.empty() ? "no clips in the object or below it" : "it has only " + std::to_string(names.size()) + " clips, and the first is 0");
        if (run >= 0 && sprint <= pace)
            throw std::runtime_error("sprint must be faster than pace");
        world->animate(self, names[stand], fade);
    }
    void update(float dt) override {
        if (world->acts(self)) { // The cutscene plays its clips.
            gait.last.reset();
            return;
        }
        const auto way = gait.step(*world, self, dt);
        const float speed = gait.speed;
        // A state ends below the speed where it begins, so that it does not flicker.
        const float middle = (pace + sprint) / 2;
        state = run >= 0 && speed > middle * (state == Runs ? .9f : 1.1f) ? Runs : speed > pace * (state == Stands ? .15f : .08f) ? Walks : Stands;
        auto* walker = world->walkerOf(self);
        high = walker && !walker->grounded() ? high + dt : 0;
        if (jump >= 0 && high > .1f) // Not for a step down.
            world->animate(self, names[size_t(jump)], fade, 1, false);
        else // The feet follow the ground.
            world->animate(self, names[state == Runs ? size_t(run) : state == Walks ? walk : stand], fade,
                           state == Stands ? 1 : std::clamp(speed / (state == Runs ? sprint : pace), .3f, 3.f));
        if (face && state != Stands && world->object(self).body != Body::Dynamic && length(way) > pace * .08f)
            turnTo(*world, self, way, dt);
    }
};
struct Clip : Behaviour {
    enum When { Channel, Rises, Falls, Lands };
    size_t clip;
    int when, channel;
    float fade, speed, length = 0, time = 0;
    Feet feet;
    bool loop, was = false, plays = false;
    std::string name, bone;
    explicit Clip(const Component& c)
        : clip(size_t(c.values.at("clip"))), when(int(c.values.at("when"))), channel(channelOf(c)), fade(c.values.at("fade")), speed(c.values.at("speed")), loop(c.values.at("loop") > 0), bone(c.text) {}
    void start() override {
        auto names = world->clips(self);
        if (clip >= names.size())
            throw std::runtime_error(names.empty() ? "no clips in the object or below it" : "it has only " + std::to_string(names.size()) + " clips, and the first is 0");
        if (when == Channel && !channel)
            throw std::runtime_error("choose a channel");
        if (when != Channel && !findComponent(world->object(self), "Avatar"))
            throw std::runtime_error("Rises, Falls and Lands need an Avatar on the same object");
        if (auto bones = world->bones(self); !bone.empty() && std::find(bones.begin(), bones.end(), bone) == bones.end())
            throw std::runtime_error("no bone " + bone);
        name = names[clip], length = world->clipLength(self, name) / speed;
    }
    void update(float dt) override {
        bool on = when == Channel && world->on(channel);
        if (auto* walker = world->walkerOf(self)) {
            feet.step(*walker, dt);
            if (when == Lands)
                on = walker->grounded() && feet.past > .3f; // Not after a step down.
            else if (when != Channel)
                on = feet.air() && (when == Rises) == (feet.up > 0);
        } else
            feet = {};
        if (on && !was)
            plays = true, time = 0;
        was = on;
        if (when == Rises || when == Falls || (loop && when == Channel))
            plays = on;
        else
            plays &= time < length;
        time += dt;
        if (plays && !world->acts(self)) // The cutscene plays its clips.
            world->cover(self, name, fade, speed, loop && when != Lands, bone);
    }
    void inspect(Values& v) override { v("time", time), v("was", was), v("plays", plays); }
    void load(const std::vector<float>& v) override { time = v.at(0), was = v.at(1) > 0, plays = v.at(2) > 0; }
};
struct Lamp : Behaviour { // lamps() reads the values, so a script can change them.
    int channel;
    float fade, lit = -1;
    bool hides;
    explicit Lamp(const Component& c) : channel(channelOf(c)), fade(c.values.at("fade")), hides(c.values.at("hides") > 0) {}
    void start() override { update(0); }
    void update(float dt) override {
        if (channel && hides && world->on(channel) == world->hidden().contains(self))
            world->show(self, world->on(channel));
        if (!channel || fade <= 0)
            return;
        const float goal = world->on(channel) ? 1.f : 0.f;
        lit = lit < 0 ? goal : lit + std::clamp(goal - lit, -dt / fade, dt / fade);
        world->set(self, "Lamp", "lit", lit, slot);
    }
};
struct Eye : Behaviour { // Components::view reads the other values.
    std::string name;
    int way;
    float soft;
    std::optional<size_t> thing;
    Vec3 off{}, seen{};
    explicit Eye(const Component& c) : name(c.text), way(int(c.values.at("follow"))), soft(c.values.at("soft")) {}
    std::optional<Vec3> at() const { // The middle of the thing.
        if (thing)
            return world->position(*thing);
        if (name == "player" && world->walker())
            return world->walker()->feet() + Vec3{0, 1.2f, 0};
        return {};
    }
    void start() override {
        if (name.empty())
            return;
        if (name != "player") {
            const auto all = world->find(name);
            if (all.empty())
                throw std::runtime_error("There is no object with the name " + name);
            thing = all.front();
        }
        if (world->object(self).parent >= 0 || world->object(self).body != Body::None)
            throw std::runtime_error("A camera that follows has no parent and no body");
        begun = false;
    }
    bool begun = false;
    void update(float dt) override {
        const auto to = name.empty() ? std::nullopt : at();
        if (!to)
            return;
        auto t = world->object(self).transform;
        if (!std::exchange(begun, true))
            off = t.position - *to, seen = *to;
        const float part = soft > 0 ? 1 - std::exp(-dt / soft * 3) : 1; // 95 % of the way in this time.
        seen = seen + (*to - seen) * part;
        if (way != 0)
            t.position = seen + off;
        if (way != 1)
            if (const auto look = unit(seen - t.position); length(seen - t.position) > .01f && std::abs(look.y) < .9999f) { // With a level horizon.
                const Vec3 side = unit(cross({0, 1, 0}, look)), over = cross(look, side);
                Matrix m;
                for (auto [row, way_] : {std::pair{0, side}, {4, over}, {8, look}})
                    m.m[row] = way_.x, m.m[row + 1] = way_.y, m.m[row + 2] = way_.z;
                t.rotation = decompose(m).rotation;
            }
        world->move(self, t.position, t.rotation);
    }
};
struct Shape : Behaviour {
    std::string name;
    int channel;
    float value, fade, weight = -1;
    explicit Shape(const Component& c) : name(c.text), channel(channelOf(c)), value(c.values.at("value")), fade(c.values.at("fade")) {}
    void start() override {
        if (name.empty())
            throw std::runtime_error("choose a shape");
        world->shape(self, name, value, 0); // Throws for an unknown one.
    }
    void update(float dt) override {
        const float goal = !channel || world->on(channel) ? 1.f : 0.f;
        weight = weight < 0 || fade <= 0 ? goal : weight + std::clamp(goal - weight, -dt / fade, dt / fade);
        if (weight > 0)
            world->shape(self, name, value, ease(weight));
    }
    void inspect(Values& v) override { v("weight", weight); }
};
struct Stater : Behaviour { // Runs a StateGraph.
    StateGraph graph;
    struct Point {
        float pace;
        std::string clip;
        float length, side;
    };
    std::map<int, std::vector<Point>> points; // The clips of each state, slow ones first.
    std::map<int, Around> around;             // Of the states with clips for directions.
    std::map<int, float> lengths;             // Of the first clip.
    int now;
    float time = 0; // In the clip.
    bool face;
    Pace gait;
    Feet feet;
    explicit Stater(const Component& c) : face(c.values.at("face") > 0) {
        if (c.file.empty())
            throw std::runtime_error("Choose the .states file, or make one in Tools > State graph.");
        graph = StateGraph::load(c.file).flat(c.file), now = graph.states[0].id;
    }
    void start() override {
        for (auto* other : {"Walk", "Animate"})
            if (findComponent(world->object(self), other))
                throw std::runtime_error(std::string("remove ") + other + ", because both would choose the clip");
        for (auto& s : graph.states) {
            auto& list = points[s.id];
            auto add = [&](float pace, const std::string& clip, float side = 0) {
                const float length = world->clipLength(self, clip); // Throws for an unknown clip.
                list.push_back({pace, clip, length > 0 ? length : 1, side});
            };
            add(s.pace, s.clip);
            for (auto& m : s.mixes)
                add(m.pace, m.clip, m.side);
            std::ranges::stable_sort(list, {}, &Point::pace);
            if (s.sideways()) {
                std::vector<std::array<float, 2>> places;
                for (auto& p : list)
                    places.push_back({p.side, p.pace});
                around.emplace(s.id, Around(std::move(places)));
            }
            lengths[s.id] = s.mixes.empty() ? world->clipLength(self, s.clip) : list[0].length;
        }
        play(0);
    }
    float rate(std::vector<Motion::Also>* also = nullptr) const { // Of the first clip.
        auto& p = points.at(now);
        if (auto it = around.find(now); it != around.end()) {
            const float yaw = world->object(self).transform.rotation.y;
            const Vec3 ahead{-std::sin(yaw), 0, std::cos(yaw)}, right{std::cos(yaw), 0, std::sin(yaw)};
            const auto parts = it->second.at(dot(gait.flow, right), dot(gait.flow, ahead));
            float round = 0, way = 0, sum = parts[0];
            bool stands = false;
            for (size_t i = 0; i < p.size(); i++) {
                const float pace = std::hypot(p[i].pace, p[i].side);
                round += parts[i] * p[i].length, way += parts[i] * pace * p[i].length, stands |= pace == 0 && parts[i] > 0;
                if (i && also)
                    sum += parts[i], also->push_back({p[i].clip, parts[i] > 0 ? parts[i] / sum : 0}); // Each covers those before it.
            }
            return graph.find(now)->speed * p[0].length / round * (stands || way <= 0 ? 1 : std::clamp(gait.speed * round / way, .3f, 3.f));
        }
        const float speed = gait.speed;
        float round = p[0].length, way = p[0].pace * round; // The seconds and meters of one round of the mix.
        for (size_t i = 1; i < p.size(); i++) {
            const float slow = p[i - 1].pace, fast = p[i].pace, part = fast > slow ? std::clamp((speed - slow) / (fast - slow), 0.f, 1.f) : float(speed >= fast);
            round = mix(round, p[i].length, part), way = mix(way, fast * p[i].length, part);
            if (also)
                also->push_back({p[i].clip, part});
        }
        const bool stands = way <= 0 || (p[0].pace <= 0 && speed < p[1].pace); // Else the feet follow the ground.
        return graph.find(now)->speed * p[0].length / round * (stands ? 1 : std::clamp(speed * round / way, .3f, 3.f));
    }
    void play(float fade) {
        std::vector<Motion::Also> also;
        const float speed = rate(&also);
        world->animate(self, points.at(now)[0].clip, fade, speed, graph.find(now)->loop, also);
    }
    bool holds(const StateGraph::Condition& c) const {
        using When = StateGraph::When;
        switch (c.when) {
        case When::Faster: return gait.speed > c.value;
        case When::Slower: return gait.speed < c.value;
        case When::Air: return feet.air();
        case When::Ground: return feet.high == 0;
        case When::Rises: return feet.air() && feet.up > 0;
        case When::Falls: return feet.air() && feet.up <= 0;
        case When::On: return world->on(int(c.value));
        case When::Off: return !world->on(int(c.value));
        case When::Least: return world->kept(c.name) >= c.value;
        default: return world->kept(c.name) < c.value;
        }
    }
    void update(float dt) override {
        if (world->acts(self)) { // The cutscene plays its clips.
            gait.last.reset();
            return;
        }
        const auto way = gait.step(*world, self, dt);
        if (auto* walker = world->walkerOf(self))
            feet.step(*walker, dt);
        else
            feet = {};
        const float before = std::exchange(time, time + dt * rate());
        float fade = 0;
        for (std::set<int> been{now}; fade == 0;) {
            const float all = lengths.at(now);
            float left = std::max(all - time, 0.f);
            if (graph.find(now)->loop && all > 0) // In the step that begins the next round, it is at the end.
                left = time > 0 && std::floor(time / all) > std::floor(before / all) ? 0 : all - std::fmod(time, all);
            auto* next = graph.next(now, left / rate(), [&](auto& c) { return holds(c); });
            if (!next || !been.insert(next->to).second)
                break;
            now = next->to, time = 0, fade = next->fade;
        }
        play(fade);
        if (face && !around.contains(now) && world->object(self).body != Body::Dynamic && length(way) > .1f)
            turnTo(*world, self, way, dt);
    }
    void inspect(Values& v) override { v("now", now), v("time", time); }
    void load(const std::vector<float>& v) override {
        if (graph.find(int(v.at(0)))) // The file can be another one now.
            now = int(v[0]), time = v.at(1), play(0);
    }
};
struct Avatar : Behaviour {
    float distance, height;
    bool look;
    explicit Avatar(const Component& c) : distance(c.values.at("distance")), height(c.values.at("height")), look(c.values.at("look") > 0) {}
    void start() override {
        if (auto& o = world->object(self); o.body != Body::None || o.parent >= 0)
            throw std::runtime_error("it must have no body and no parent. The player has a body of its own.");
        world->follow(self, distance, height, look);
    }
    void update(float dt) override {
        auto* walker = world->walkerOf(self);
        if (!walker || world->acts(self))
            return;
        auto& t = world->object(self).transform;
        auto way = flat(walker->feet() - t.position);
        world->move(self, walker->feet(), t.rotation);
        if (look || (length(way) > .2f * dt && length(way) < 100 * dt))
            turnTo(*world, self, way, dt);
    }
};
struct Cutscene : Behaviour {
    Sequence film;
    std::string name;
    int channel;
    bool once, done = false;
    float time = -1; // Negative: it has not begun.
    std::map<size_t, std::vector<std::string>> cast; // The clips of each actor.
    explicit Cutscene(const Component& c) : name(std::filesystem::path(c.file).filename().string()), channel(channelOf(c)), once(c.values.at("once") > 0) {
        if (c.file.empty())
            throw std::runtime_error("Choose the .sequence file of the Cutscene.");
        film = Sequence::load(c.file);
        if (!film.play.empty())
            throw std::runtime_error(name + " is a film of recorded play. AQUA makes a movie of it, and a game cannot show it.");
    }
    void start() override {
        name = "cutscene " + world->object(self).name + " " + name;
        for (auto& [actor, marks] : film.marks)
            for (auto i : world->find(actor)) {
                if (world->object(i).body == Body::Dynamic)
                    throw std::runtime_error("the actor " + actor + " has a dynamic body");
                if (world->object(i).parent < 0)
                    cast[i] = world->clips(i);
            }
        for (auto& view : film.views)
            if (view.hold && view.on != "Player" && world->find(view.on).empty())
                throw std::runtime_error("a camera holds on to " + view.on + ", and the scene has none");
        if (once && world->kept(name) > 0)
            time = film.end, go(-1);
        else if (!channel)
            time = 0, go(-1);
    }
    void go(float from) { // From that time to this one.
        for (auto& event : film.events(from, time)) {
            int number = 0;
            auto end = event.data() + event.size();
            if (std::from_chars(event.data(), end, number).ptr == end && number >= 1 && number <= 64)
                world->send(number, true);
        }
        auto frame = film.sample(time, [&](const std::string& on) { return world->placeOf(on); });
        std::set<size_t> actors;
        for (auto& [i, clips] : cast) {
            auto& a = frame.actors.at(world->object(i).name);
            world->move(i, a.position, {0, -a.yaw, 0}); // bx turns the other way.
            if (std::find(clips.begin(), clips.end(), a.clip) != clips.end())
                world->animate(i, a.clip);
            actors.insert(i);
        }
        if ((done = time >= film.end)) {
            world->film({});
            if (once)
                world->keep(name, 1);
        } else
            world->film(std::move(frame), std::move(actors));
    }
    void update(float dt) override {
        if (done || (time < 0 && channel && !world->on(channel)))
            return;
        const float from = time;
        time = from < 0 ? 0 : world->skipped() ? film.end : std::min(film.end, time + dt);
        go(from);
    }
    void inspect(Values& v) override { v("time", time); }
    void load(const std::vector<float>& v) override {
        if (!done && v.at(0) >= 0)
            time = std::min(v[0], film.end), go(-1);
    }
};
struct Exit : Behaviour {
    std::string level;
    int number;
    bool stay;
    float age = 0;
    explicit Exit(const Component& c) : level(c.file), number(int(c.values.at("start"))), stay(c.values.at("stay") > 0) {
        if (level.empty())
            throw std::runtime_error("Choose the level that Exit leads to.");
    }
    void update(float dt) override { age += dt; }
    void touch(size_t other, bool begin) override {
        if (begin && other == player && age > .1f) // Not for a player who arrives in it.
            world->leave(level, number, stay);
    }
};
struct Day : Behaviour {
    float hour, minutes, haze, lean, moon;
    int channel;
    bool night = false;
    explicit Day(const Component& c) : hour(c.values.at("hour")), minutes(c.values.at("minutes")), haze(c.values.at("haze")), lean(c.values.at("lean")), moon(c.values.at("moon")), channel(channelOf(c)) {}
    void start() override { update(0); }
    void update(float dt) override {
        if (dt > 0) // Another component can set the time, such as a bed.
            hour = std::fmod(std::max(world->air().hour, 0.f), 24.f);
        if (minutes > 0)
            hour = std::fmod(hour + dt * 24 / (minutes * 60), 24.f);
        world->air().hour = hour, world->air().haze = haze, world->air().lean = lean, world->air().moon = moon;
        if (bool dark = sunHeight(hour) < 0; channel && dark != night)
            world->send(channel, night = dark);
    }
    void inspect(Values& v) override { v("hour", hour); }
    void load(const std::vector<float>& v) override { hour = v.at(0), update(0); }
};
SoundSource soundOf(const Component& c) {
    return {c.file, SoundSource::Start(int(valueOf(c, "start", 0))), valueOf(c, "loop", 0) > 0, int(valueOf(c, "channel", 1)), valueOf(c, "volume", 1), valueOf(c, "reach", 20), valueOf(c, "vary", 0), int(valueOf(c, "bus", 0)), valueOf(c, "box", 0) > 0};
}
struct ExtraSound : Behaviour { // Sounds plays it.
    SoundSource sound;
    bool was = false; // Its channel, or that the start is over.
    explicit ExtraSound(const Component& c) : sound(soundOf(c)) {}
    void start() override {
        if (sound.file.empty())
            throw std::runtime_error("Choose a sound file");
    }
    void update(float) override {
        if (sound.start == SoundSource::Start::Touch)
            return;
        const bool now = sound.start == SoundSource::Start::Play || world->on(sound.channel);
        if (now != std::exchange(was, now) && (now || sound.loop))
            world->playMore(self, slot + 1, now ? 1.f : 0.f);
    }
    void touch(size_t, bool begin) override {
        if (begin && sound.start == SoundSource::Start::Touch)
            world->playMore(self, slot + 1, 1);
    }
    std::vector<float> save() const override { return {was && !sound.loop ? 1.f : 0.f}; }
    void load(const std::vector<float>& v) override { was = v.at(0) > 0; }
};
struct Muffle : Behaviour {
    float through;
    explicit Muffle(const Component& c) : through(c.values.at("through")) {}
    void start() override { update(0); }
    void update(float) override { world->air().walls = through; }
};
struct Weather : Behaviour {
    float rain, snow, clouds, wind, fade, part = 0;
    int channel;
    explicit Weather(const Component& c) : rain(c.values.at("rain")), snow(c.values.at("snow")), clouds(c.values.at("clouds")), wind(c.values.at("wind")), fade(c.values.at("fade")), channel(channelOf(c)) {}
    void start() override { part = !channel, update(0); }
    void update(float dt) override {
        const bool on = !channel || world->on(channel);
        part = fade > 0 ? std::clamp(part + (on ? dt : -dt) / fade, 0.f, 1.f) : float(on);
        auto& air = world->air();
        air.rain = std::max(air.rain, rain * part), air.snow = std::max(air.snow, snow * part), air.clouds = std::max(air.clouds, clouds * part);
        air.wind = std::lerp(air.wind, wind, part);
    }
    void inspect(Values& v) override { v("part", part); }
};
struct Motor : Behaviour {
    float turn, slide, force;
    int channel;
    bool back, was = false;
    explicit Motor(const Component& c)
        : turn(c.values.at("turn") * pi / 180), slide(c.values.at("slide")), force(c.values.at("force")), channel(channelOf(c)), back(c.values.at("back") > 0) {}
    void run(bool on) {
        const float way = on ? 1.f : back ? -1.f : 0.f;
        world->physics().motor(self, turn * way, slide * way, force);
    }
    void start() override { run(was = !channel || world->on(channel)); }
    void update(float) override {
        if (bool on = !channel || world->on(channel); on != was)
            run(was = on);
    }
};
struct JointDrive : Behaviour {
    int axis, channel;
    JointAxis::Drive how;
    float target, other, force;
    bool was = false;
    explicit JointDrive(const Component& c)
        : axis(int(c.values.at("axis"))), channel(channelOf(c)), how(c.values.at("how") > 0 ? JointAxis::Drive::Speed : JointAxis::Drive::Position), target(c.values.at("target")),
          other(c.values.at("other")), force(c.values.at("force")) {}
    void run(bool on) {
        if (!world->physics().jointDrive(self, axis, how, (on ? target : other) * (axis < 3 ? 1 : pi / 180), force))
            throw std::runtime_error("It needs a Configurable joint that can move this way");
    }
    void start() override { run(was = !channel || world->on(channel)); }
    void update(float) override {
        if (bool on = !channel || world->on(channel); on != was)
            run(was = on);
    }
};
struct Cord : Behaviour {
    Component settings;
    Particles now;
    std::map<size_t, SoftBody> ropes; // By joint, when they bend.
    static constexpr uint32_t pieces = 24;
    struct Corner {
        int object; // The rope moves with it. -1: local is a place in the world.
        Vec3 local;
    };
    struct Around {
        std::vector<Corner> corners; // From the end on this object.
        std::vector<Vec3> before;    // Where its ends and corners were in the last step.
    };
    std::map<size_t, Around> around; // By joint.
    explicit Cord(const Component& c) : settings(c) {}
    // What a weight cannot push away, between two places: from a, where the line goes in.
    std::optional<Physics::Hit> wall(Vec3 a, Vec3 b, int to) const {
        const float far = length(b - a);
        if (far < .02f)
            return {};
        auto hit = world->physics().raycast(a, (b - a) * (1 / far), far - .01f, 0xffff, self);
        return hit && int(hit->object) != to && world->object(hit->object).body == Body::Fixed ? hit : std::nullopt;
    }
    // None: its object is gone. ahead: seconds from now, as fast as it moves.
    std::optional<Vec3> place(const Corner& c, float ahead = 0) const {
        if (c.object < 0)
            return c.local;
        const auto p = world->physics().pose(size_t(c.object));
        const Quat q{p.rotation[0], p.rotation[1], p.rotation[2], p.rotation[3]};
        if (!(q.x || q.y || q.z || q.w))
            return {};
        const Vec3 arm = q.rotate(c.local);
        return p.position + arm + (p.velocity + cross(p.spin, arm)) * ahead;
    }
    void corners(float dt) {
        for (auto& end : world->physics().joints()) {
            if (end.object != self || world->object(self).joints[end.joint].type != BodyJoint::Type::Rope)
                continue;
            const int to = world->object(self).joints[end.joint].to;
            auto& [corners, was] = around[end.joint];
            std::vector<Vec3> now{end.on};
            for (size_t k = 0; k < corners.size();)
                if (const auto at = place(corners[k]))
                    now.push_back(*at), k++;
                else {
                    corners.erase(corners.begin() + ptrdiff_t(k));
                    if (k + 1 < was.size())
                        was.erase(was.begin() + ptrdiff_t(k) + 1);
                }
            now.push_back(end.other);
            if (was.size() != now.size())
                was = now;
            for (size_t k = 0; k + 1 < now.size() && corners.size() < 16; k++) {
                const auto there = wall(now[k], now[k + 1], to);
                if (!there)
                    continue;
                // The piece before this step, as seen from the thing in its way, which can move too.
                const auto body = world->physics().pose(there->object);
                for (float steps : {1.f, 2.f, 3.f}) { // Its speed is only nearly that of the last step.
                    auto earlier = [&](Vec3 p) { return p + (body.velocity + cross(body.spin, p - body.position)) * (dt * steps); };
                    const Vec3 c = earlier(was[k]), e = earlier(was[k + 1]);
                    if (wall(c, e, to))
                        continue;
                    float open = 0, shut = 1; // The moment that it comes to the corner.
                    for (int i = 0; i < 12; i++) {
                        const float t = (open + shut) / 2;
                        (wall(mix(c, now[k], t), mix(e, now[k + 1], t), to) ? shut : open) = t;
                    }
                    const Vec3 p = mix(c, now[k], shut), q = mix(e, now[k + 1], shut), u = mix(c, now[k], open), v = mix(e, now[k + 1], open);
                    const auto hit = wall(p, q, to);
                    const auto held = world->physics().pose(hit->object);
                    const Vec3 way = unit(v - u), beside = u + way * dot(hit->point - u, way), at = beside + unit(beside - hit->point, hit->normal) * .02f;
                    corners.insert(corners.begin() + ptrdiff_t(k), {int(hit->object), Quat{held.rotation[0], held.rotation[1], held.rotation[2], held.rotation[3]}.inverse().rotate(at - held.position)});
                    now.insert(now.begin() + ptrdiff_t(k) + 1, at), was.insert(was.begin() + ptrdiff_t(k) + 1, at);
                    k++; // The second piece waits for the next step.
                    break;
                }
            }
            for (size_t k = 1; k + 1 < now.size();) // Straight again when nothing is between the two places beside a corner, and inside the bend.
                if (!wall(now[k - 1], now[k + 1], to) && std::ranges::none_of(std::array{.25f, .5f, .75f}, [&](float t) { return wall(now[k], mix(now[k - 1], now[k + 1], t), to).has_value(); }))
                    corners.erase(corners.begin() + ptrdiff_t(k) - 1), now.erase(now.begin() + ptrdiff_t(k));
                else
                    k++;
            was = std::move(now);
            std::vector<Vec3> bends; // Where they are at the end of this step.
            for (auto& c : corners)
                bends.push_back(*place(c, dt));
            if (bends.size() != end.bends.size() || !std::ranges::equal(bends, end.bends, [](Vec3 a, Vec3 b) { return length(a - b) < 1e-5f; }))
                world->physics().bend(self, end.joint, bends);
        }
    }
    std::vector<float> save() const override {
        std::vector<float> out;
        for (auto& [joint, a] : around)
            for (auto& c : a.corners) {
                if (out.empty())
                    out.push_back(-1); // Else from before corners could move: a joint and a place, without this mark.
                out.insert(out.end(), {float(joint), float(c.object), c.local.x, c.local.y, c.local.z});
            }
        return out;
    }
    void load(const std::vector<float>& v) override {
        around.clear();
        const bool moves = !v.empty() && v[0] == -1;
        const size_t each = moves ? 5 : 4;
        for (size_t i = moves; i + each <= v.size(); i += each) {
            const size_t joint = size_t(v[i]);
            const int object = moves ? int(v[i + 1]) : -1;
            if (joint < world->object(self).joints.size() && world->object(self).joints[joint].type == BodyJoint::Type::Rope && object < int(world->level().objects.size()))
                around[joint].corners.push_back({object, {v[i + each - 3], v[i + each - 2], v[i + each - 1]}});
        }
    }
    void update(float dt) override {
        const float bend = settings.values.at("bend");
        if (bend <= 0 || world->plane() != Plane::None)
            return;
        if (bend > 1)
            return corners(dt);
        std::set<size_t> there;
        for (auto& end : world->physics().joints()) {
            if (end.object != self)
                continue;
            auto& j = world->object(self).joints[end.joint];
            if (j.type != BodyJoint::Type::Rope)
                continue;
            there.insert(end.joint);
            auto it = ropes.find(end.joint);
            if (it == ropes.end()) {
                SoftBody::Shape shape{.held = {0, pieces}, .through = {self}, .mass = .5f, .radius = std::max(.01f, settings.values.at("width") / 2), .damping = .6f};
                if (j.to >= 0)
                    shape.through.push_back(size_t(j.to));
                const float piece = length(j.rope) / pieces;
                for (uint32_t k = 0; k <= pieces; k++) {
                    shape.points.push_back(mix(end.on, end.other, float(k) / pieces));
                    if (k)
                        shape.edges.push_back({k - 1, k, 0});
                    if (k && k < pieces)
                        shape.tethers.push_back({0, k, piece * float(k)}), shape.tethers.push_back({pieces, k, piece * float(pieces - k)});
                }
                it = ropes.try_emplace(end.joint, world->physics(), self, shape).first;
            }
            const auto points = it->second.points();
            for (auto [k, to] : {std::pair{size_t(0), end.on}, {size_t(pieces), end.other}})
                it->second.velocity(k, (to - points[k].at) * (1 / dt));
        }
        std::erase_if(ropes, [&](auto& r) { return !there.contains(r.first); });
    }
    void start() override {
        auto& joints = world->object(self).joints;
        if (std::none_of(joints.begin(), joints.end(), [](auto& j) { return j.type == BodyJoint::Type::Rope; }))
            throw std::runtime_error("It needs a Rope joint on the same object");
    }
    const Particles* particles() override {
        now.all.clear();
        for (auto& end : world->physics().joints()) // Not those that Break has removed.
            if (auto& j = world->object(end.object).joints[end.joint]; end.object == self && j.type == BodyJoint::Type::Rope) {
                auto one = end.bends.empty() ? cord(settings, end.on, end.other, world->plane() == Plane::Above ? 0 : length(j.rope)) : cord(settings, end.on, end.bends[0], 0);
                for (size_t k = 0; k < end.bends.size(); k++) {
                    const auto more = cord(settings, end.bends[k], k + 1 < end.bends.size() ? end.bends[k + 1] : end.other, 0);
                    one.all.insert(one.all.end(), more.all.begin(), more.all.end());
                }
                if (auto it = ropes.find(end.joint); it != ropes.end()) {
                    const auto points = it->second.points();
                    for (size_t k = 0; k < pieces && k < one.all.size(); k++)
                        one.all[k].position = (points[k].at + points[k + 1].at) * .5f, one.all[k].velocity = points[k + 1].at - points[k].at;
                }
                one.all.insert(one.all.end(), now.all.begin(), now.all.end()), now = std::move(one);
            }
        return &now;
    }
};
struct BoneLimit : Behaviour { // Ragdoll reads it from the object.
    std::string bone;
    explicit BoneLimit(const Component& c) : bone(c.text) {}
    void start() override {
        if (!findComponent(world->object(self), "Ragdoll"))
            throw std::runtime_error("It needs a Ragdoll on the same object");
        if (auto bones = world->bones(self); std::find(bones.begin(), bones.end(), bone) == bones.end())
            throw std::runtime_error(bone.empty() ? "Choose the bone" : "no bone " + bone);
    }
};
struct Spring : Behaviour {
    float bounces, damping;
    explicit Spring(const Component& c) : bounces(c.values.at("bounces")), damping(c.values.at("damping")) {}
    void start() override { world->physics().spring(self, bounces, damping); }
};
struct Break : Behaviour {
    float force;
    bool broken = false;
    explicit Break(const Component& c) : force(c.values.at("force")) {}
    void update(float) override { // The force of the step before.
        if (!broken && world->physics().strain(self) > force)
            world->physics().unjoin(self), broken = true;
    }
    void inspect(Values& v) override { v("broken", broken); }
    void load(const std::vector<float>& v) override {
        if ((broken = v.at(0) > 0))
            world->physics().unjoin(self);
    }
};
// The object with this path of names below another one. Of children with the same name, the first.
template <class F> std::optional<size_t> objectBelow(size_t count, F&& object, size_t from, const std::string& path) {
    for (size_t at = 0; at <= path.size();) {
        const size_t end = std::min(path.find('/', at), path.size());
        const auto name = path.substr(at, end - at);
        size_t next = 0;
        while (next < count && (object(next).parent != int(from) || object(next).name != name))
            next++;
        if (next == count)
            return {};
        from = next, at = end + 1;
    }
    return from;
}
struct Animator : Behaviour {
    Keyframes keys;
    struct Part {
        size_t object;
        Transform home;
        const Keyframes* keys;
    };
    std::vector<Part> list; // This object, and those below it that have keys.
    float speed, time = 0;
    bool loop;
    int channel;
    explicit Animator(const Component& c) : speed(c.values.at("speed")), loop(c.values.at("loop") > 0), channel(channelOf(c)) {
        if (c.file.empty())
            throw std::runtime_error("Choose the .anim file of the Animator.");
        keys = Keyframes::load(c.file);
    }
    void start() override {
        if (!keys.keys.empty() || keys.parts.empty())
            list.push_back({self, world->object(self).transform, &keys});
        for (auto& p : keys.parts) {
            const auto found = objectBelow(world->size(), [&](size_t i) -> const Object& { return world->object(i); }, self, p.path);
            if (found)
                list.push_back({*found, world->object(*found).transform, &p.keys});
            else
                warn("components", "{}: its animation has keys for {}, which is not below it", world->object(self).name, p.path);
        }
        update(0);
    }
    void update(float dt) override {
        const bool on = !channel || world->on(channel);
        time += dt * speed * (on ? 1 : loop ? 0 : -1);
        time = loop ? std::fmod(time, keys.length) : std::clamp(time, 0.f, keys.length);
        for (auto& [object, home, own] : list) {
            auto t = own->pose(home, time);
            world->move(object, t.position, t.rotation), world->resize(object, t.scale);
        }
    }
    void inspect(Values& v) override { v("time", time); }
    void load(const std::vector<float>& v) override { time = v.at(0), update(0); }
};
struct Region : Behaviour { // Regions does the work.
    explicit Region(const Component& c) {
        if (c.file.empty())
            throw std::runtime_error("Choose the level that Region loads.");
    }
};
struct Hurt : Behaviour {
    explicit Hurt(const Component&) {}
    void touch(size_t other, bool begin) override {
        if (other == player && begin)
            world->sendBack();
    }
};
struct Checkpoint : Behaviour {
    explicit Checkpoint(const Component&) {}
    bool in = false;
    void touch(size_t other, bool begin) override {
        if (other == player)
            in = begin;
    }
    void update(float) override { // Where the player stands, not in the air above it.
        if (auto* walker = world->walker(); in && walker && (walker->grounded() || world->plane() == Plane::Above))
            world->checkpoint(walker->feet()), in = false;
    }
};
struct Remember : Behaviour {
    int channel;
    std::string name;
    explicit Remember(const Component& c) : channel(channelOf(c)), name("channel " + std::to_string(channel)) {}
    void start() override {
        if (world->kept(name) > 0)
            world->send(channel, true);
    }
    void update(float) override {
        if (world->on(channel))
            world->keep(name, 1);
    }
};
std::vector<std::string>& problems() {
    static std::vector<std::string> list; // In a function: scripts register before main.
    return list;
}
Emitter::Wall wallOf(Components& world, size_t self) {
    return [&world, self](Vec3 from, Vec3 way, float far) -> std::optional<std::pair<Vec3, Vec3>> {
        if (auto hit = world.physics().raycast(from, way, far, 0xffff, self))
            return std::pair{hit->point, hit->normal};
        return {};
    };
}
struct ParticleSource : Behaviour {
    Emitter emitter;
    Component settings;
    int channel;
    explicit ParticleSource(const Component& c) : emitter(c), settings(c), channel(channelOf(c)) {}
    void start() override { emitter = Emitter(settings, unsigned(self)); } // Two of the same differ.
    void update(float dt) override {
        emitter.step(dt, world->pose(self), !channel || world->on(channel), settings.values.at("solid") > 0 ? wallOf(*world, self) : nullptr);
    }
    const Particles* particles() override { return &emitter.particles(); }
    std::vector<float> save() const override { return {emitter.time}; }
    void load(const std::vector<float>& v) override {
        if (v.at(0) > 0)
            emitter.resume(v[0]);
    }
};
struct EffectSource : Behaviour {
    std::shared_ptr<const Effect> file;
    std::optional<EffectPlayer> player;
    int channel;
    float size, again, wait = 0;
    bool begins, on = false;
    explicit EffectSource(const Component& c) : channel(channelOf(c)), size(c.values.at("size")), again(c.values.at("again")), begins(c.values.at("start") > 0) {
        if (c.file.empty())
            throw std::runtime_error("Choose the .effect file of the Effect.");
        file = std::make_shared<const Effect>(Effect::of(c.file));
    }
    void start() override { player.emplace(file, unsigned(self), size, world->object(self).model); }
    void update(float dt) override {
        on = begins && (!channel || world->on(channel)) && !world->hidden().contains(self);
        const bool stop = on && again > 0 && !file->loop && player->done() && (wait += dt) >= again; // One step off: then it starts anew.
        player->step(dt, world->pose(self), on && !stop, wallOf(*world, self));
        if (stop)
            wait = 0;
        for (auto& n : player->noises)
            world->blast(n);
    }
    EffectPlayer* effect() override { return player ? &*player : nullptr; }
    std::vector<float> save() const override { return {on ? player->seconds() : -1, wait}; }
    void load(const std::vector<float>& v) override {
        wait = v.at(1);
        if (v[0] >= 0)
            player->resume(v[0]);
    }
};
} // namespace
Particles cord(const Component& c, Vec3 from, Vec3 to, float length) {
    const float width = valueOf(c, "width", .04f), far = engine::length(to - from);
    // Its middle hangs this deep: exact for a rope that hangs double, and nearly for one that is almost straight.
    const float deep = length > far ? .45f * std::sqrt(length * length - far * far) : 0;
    const Color color{valueOf(c, "red", .35f), valueOf(c, "green", .24f), valueOf(c, "blue", .13f)};
    Particles out{.stretch = 1, .cord = true};
    constexpr int pieces = 24;
    auto at = [&](int k) {
        const float t = float(k) / pieces;
        return from + (to - from) * t - Vec3{0, 4 * deep * t * (1 - t), 0};
    };
    for (int k = 0; k < pieces; k++)
        out.all.push_back({(at(k) + at(k + 1)) * .5f, at(k + 1) - at(k), color, 1, width, 0});
    return out;
}
namespace {
std::vector<ComponentType>& types() {
    static const std::string way = "In the parent's directions. For a body: world directions.";
    static ComponentType::Field needs{"channel", 0, 0, 64, true, "0: always. Else only while a Switch has this channel on."};
    static std::vector<ComponentType> list{
        {"Spin",
         "Turns around its own directions",
         {{"x", 0, -3600, 3600, false, "Degrees per second"}, {"y", 90, -3600, 3600, false, "Degrees per second"}, {"z", 0, -3600, 3600, false, "Degrees per second"}, needs},
         Needs::Still,
         makeBehaviour<Spin>},
        {"Move",
         "Goes to a point and back: platforms, lifts and sliding doors",
         {{"x", 0, -1000, 1000, false, way}, {"y", 2, -1000, 1000, false, way}, {"z", 0, -1000, 1000, false, way},
          {"seconds", 2, .1f, 600, false, "The time for one way"},
          {"wait", 1, 0, 600, false, "The time at each end. Only without a channel."},
          {"channel", 0, 0, 64, true, "0: always back and forth. Else it goes while a Switch has this channel on, and comes back after."}},
         Needs::Still,
         makeBehaviour<Move>},
        {"Switch",
         "Turns a channel on while a dynamic object or the player touches it",
         {{"channel", 1, 1, 64, true, "Components with the same number react"}, {"stay", 0, 0, 1, true, "Stay on after the first touch"}},
         Needs::Solid,
         makeBehaviour<Switch>},
        {"Press",
         "Turns a channel on when the player presses a key near this object. In AQUA: E and the left mouse button.",
         {{"key", 0, 0, 1, true, "The player can choose other keys in the menu of the game", "Use\0Attack\0"},
          {"channel", 1, 1, 64, true, "Components with the same number react"},
          {"near", 2, 0, 1000, false, "Meters from the middle of the player to the middle of this object. 0: everywhere"},
          {"stay", 0, 0, 1, true, "On until the next press. Off: only while the key is down"}},
         Needs::Nothing,
         makeBehaviour<Press>,
         "",
         true},
        {"Rumble",
         "The controller of the player vibrates when a channel goes on",
         {{"strong", .5f, 0, 1, false, "The heavy motor: hits, explosions, engines"},
          {"weak", .3f, 0, 1, false, "The light motor: clicks, rain, small things"},
          {"seconds", .3f, 0, 60, false, "It fades away in this time. 0: with full force until the channel goes off"},
          {"near", 0, 0, 1000, false, "Meters. It gets weaker from this object to this distance. 0: the same everywhere"},
          {"channel", 1, 1, 64, true, "From a Switch, a Press or a script"}},
         Needs::Nothing,
         makeBehaviour<RumbleOn>},
        {"Push",
         "Throws dynamic objects that touch it. The player is not thrown.",
         {{"x", 0, -100, 100, false, "Speed in meters per second"}, {"y", 8, -100, 100, false, "Speed in meters per second"}, {"z", 0, -100, 100, false, "Speed in meters per second"}},
         Needs::Solid,
         makeBehaviour<Push>},
        {"Vanish",
         "Goes away after a dynamic object or the player touches it",
         {{"delay", 0, 0, 600, false, "Seconds from the touch"}, {"back", 0, 0, 600, false, "Seconds until it comes back. 0: never."}},
         Needs::Solid,
         makeBehaviour<Vanish>},
        {"Animate",
         "Plays a clip of an imported character",
         {{"clip", 0, 0, 255, true, "The number of the clip in the file, from 0"},
          {"other", 0, 0, 255, true, "The clip while the channel is on"},
          {"channel", 0, 0, 64, true, "0: always the first clip. Else the other one plays while a Switch has this channel on."},
          {"fade", .25f, 0, 10, false, "Seconds to blend from one clip to the other"},
          {"speed", 1, 0, 10, false, "1: as it was made"}},
         Needs::Nothing,
         makeBehaviour<Animate>},
        {"Walk",
         "Stands, walks and runs as fast as the object moves. Put it on the object that moves.",
         {{"stand", 0, 0, 255, true, "The number of the clip in the file, from 0"},
          {"walk", 1, 0, 255, true, "The number of the clip"},
          {"run", -1, -1, 255, true, "The number of the clip. -1: it has none"},
          {"jump", -1, -1, 255, true, "The clip in the air, for an Avatar. -1: it has none"},
          {"pace", 1.5f, .1f, 50, false, "Meters per second that fit the walk clip"},
          {"sprint", 4, .1f, 100, false, "Meters per second that fit the run clip"},
          {"fade", .25f, 0, 10, false, "Seconds to blend from one clip to the other"},
          {"face", 1, 0, 1, true, "Turn to where it goes. Not for a dynamic body"}},
         Needs::Nothing,
         makeBehaviour<Walk>},
        {"Clip",
         "Plays a clip over those of Walk or Animate, such as a wave, a fall or a landing. Use one for each. The lowest in the list wins. With a bone, only that part of the body.",
         {{"clip", 0, 0, 255, true, "The number of the clip in the file, from 0"},
          {"when", 0, 0, 3, true, "When it plays. Rises, Falls and Lands: for the player, with an Avatar", "While a channel is on\0Rises\0Falls\0Lands\0"},
          {"channel", 0, 0, 64, true, "For: While a channel is on"},
          {"loop", 1, 0, 1, true, "Again and again. Off: one time. A channel then only starts it, and it plays to its end"},
          {"fade", .25f, 0, 10, false, "Seconds to blend to this clip"},
          {"speed", 1, .1f, 10, false, "1: as it was made"}},
         Needs::Nothing,
         makeBehaviour<Clip>,
         "",
         true},
        {"Shape",
         "Changes a shape of an imported character over its clips, such as a smile. Use one for each shape. The lowest in the list wins.",
         {{"value", 1, -2, 2, false, "How much of the shape. 0: nothing, 1: all"},
          {"channel", 0, 0, 64, true, "0: always. Else while a Switch or a Press has this channel on"},
          {"fade", .2f, 0, 60, false, "Seconds to change, there and back"}},
         Needs::Nothing,
         makeBehaviour<Shape>,
         "",
         true},
        {"StateGraph",
         "Chooses the clip with a graph of states, such as stand, run, jump and land. Edit it in Tools > State graph. Use it in place of Walk.",
         {{"face", 1, 0, 1, true, "Turn to where it goes. Not for a dynamic body, and not in a state with clips for directions"}},
         Needs::Nothing,
         makeBehaviour<Stater>,
         ".states"},
        {"Avatar",
         "The player is this object, seen from behind. Add Walk or StateGraph for its clips.",
         {{"distance", 3.5f, .5f, 50, false, "Meters from the camera to the player. Less near a wall."},
          {"height", 1.5f, 0, 20, false, "Meters above the feet where the camera looks"},
          {"look", 0, 0, 1, true, "What it turns to. A StateGraph with clips for directions needs the second", "Where it goes\0Where the player looks\0"}},
         Needs::Nothing,
         makeBehaviour<Avatar>},
        {"Cutscene",
         "Plays a cutscene. Objects with the names of its actors play along.",
         {{"channel", 0, 0, 64, true, "0: when play starts. Else when this channel is on."},
          {"once", 1, 0, 1, true, "Not again when the player comes back to this level"}},
         Needs::Nothing,
         makeBehaviour<Cutscene>,
         ".sequence"},
        {"Exit",
         "Takes the player who touches it to another level",
         {{"start", 0, 0, 99, true, "Where the player arrives. 0: the object named Player start. 2: Player start 2."},
          {"stay", 0, 0, 1, true, "1: this level is as the player left it when the player comes back. 0: it starts anew"}},
         Needs::Solid,
         makeBehaviour<Exit>,
         ".level"},
        {"Hurt", "Sends the player who touches it back to the start, or to the last Checkpoint", {}, Needs::Solid, makeBehaviour<Hurt>},
        {"Checkpoint", "The player who touched it comes back here", {}, Needs::Solid, makeBehaviour<Checkpoint>},
        {"Remember",
         "Keeps a channel on in every level that has this, after it was on once",
         {{"channel", 1, 1, 64, true, "Turned on by a Switch"}},
         Needs::Nothing,
         makeBehaviour<Remember>},
        {"Region",
         "Loads the objects of another level around this place while the player is near",
         {{"distance", 100, 1, 100000, false, "Meters to the player, level. More than half the size of the region and what the player can see."},
          {"far", 0, 0, 100000, false, "Meters where a simple picture of the region shows until it loads. 0: nothing does"}},
         Needs::Nothing,
         makeBehaviour<Region>,
         ".level"},
        {"Day",
         "Moves the sun and the moon and changes the sky colors",
         {{"hour", 9, 0, 24, false, "The time when play starts"},
          {"minutes", 20, 0, 1440, false, "Length of 24 hours. 0: the time stands still"},
          {"channel", 0, 0, 64, true, "On from 18 to 6 o'clock, for lights and sounds of the night. 0: none"},
          {"haze", 0, 0, 10, false, "The colors of a real sky for each time: 2 is clear mountain air, 10 thick haze. 0: the colors of the level, which get orange in the evening"},
          {"lean", .35f, -2, 2, false, "How far to +Z the sun and the moon pass at noon and midnight. Below 0: to -Z. 0: straight above. North of the tropics the sun passes in the south"},
          {"moon", 1, 0, 10, false, "Times the light of the night, of the moon and the sky"}},
         Needs::Nothing,
         makeBehaviour<Day>},
        {"Weather",
         "Clouds, and rain or snow with a grey sky and fog",
         {{"rain", 1, 0, 1, false, "How much"},
          {"snow", 0, 0, 1, false, "How much"},
          {"channel", 0, 0, 64, true, "Only while this channel is on. 0: always"},
          {"fade", 8, 0, 600, false, "Seconds to come and to go"},
          {"clouds", 0, 0, 1, false, "The part of the sky that they cover. For clouds without rain, set rain to 0"},
          {"wind", .6f, 0, 30, false, "Meters that the clouds move in a second. 5: one sees them move"}},
         Needs::Nothing,
         makeBehaviour<Weather>},
        {.name = "ExtraSound",
         .help = "One more sound of this object. It can have many",
         .fields = {{"start", 0, 0, 2, true, "When it plays", "From the start\0When something hits it\0With a channel\0"},
                    {"loop", 0, 0, 1, true, "It repeats, until its channel goes off"},
                    {"channel", 1, 1, 64, true, "With a channel: this one"},
                    {"volume", 1, 0, 1, false, ""},
                    {"reach", 20, 0, 10000, false, "Meters to silence. 0: equally loud everywhere, for music"},
                    {"vary", 0, 0, .5f, false, "Each start is up to this part higher or lower"},
                    {"bus", 0, 0, 4, true, "Its channel of the mixer", "By itself\0Effects\0Music\0Voices\0Surroundings\0"},
                    {"box", 0, 0, 1, true, "It fills the box of the object, such as rain on a yard, a forest or a river: loud everywhere inside, and reach counts from its nearest side"}},
         .make = makeBehaviour<ExtraSound>,
         .file = ".wav.ogg.mp3.m4a.flac"},
        {"Muffle",
         "Walls between the player and a sound make it quieter and dull, and it comes through the open door. One object does it for all sounds of the level that have a reach",
         {{"through", .3f, 0, 1, false, "The volume behind a wall. Static bodies and doors on a hinge are walls"}},
         Needs::Nothing,
         makeBehaviour<Muffle>},
        {"Lamp",
         "A light that moves with the object. A Spot, a Sun and an Area shine along its blue axis",
         {{"kind", 0, 0, 3, true, "Point: to all sides. Spot: a cone. Sun: from far away, the same everywhere. Area: a rectangle, such as a window or a screen, with soft light", "Point\0Spot\0Sun\0Area\0"},
          {"red", 1, 0, 1, false, "Color of the light"}, {"green", .7f, 0, 1, false, "Color of the light"}, {"blue", .4f, 0, 1, false, "Color of the light"},
          {"intensity", 20, 0, 100000, false, "How bright. A Sun needs less, about 3"},
          {"range", 0, 0, 100000, false, "Meters that it reaches. 0: no limit"},
          {"angle", 50, 1, 178, false, "Spot: degrees from edge to edge"},
          {"soft", .3f, 0, 1, false, "Spot: the part of the cone where it fades"},
          {"shadows", 0, 0, 1, true, "Not for a Sun: objects block the light. In a 2D level bodies do, while it plays"},
          {"channel", 0, 0, 64, true, "Only while this channel is on. 0: always"},
          {"fade", 0, 0, 60, false, "Seconds to go on or off with the channel. One Lamp of an object can do this"},
          {"hides", 0, 0, 1, true, "The object itself shows only while the channel is on. For the flame or the glass that shines"},
          {"wide", 1, .01f, 100, false, "Area: meters along its red axis"}, {"high", 1, .01f, 100, false, "Area: meters along its green axis"}},
         Needs::Nothing,
         makeBehaviour<Lamp>,
         ".ies"},
        {"Camera",
         "The view of the game, from here along its blue axis. With a channel, it takes the view from the others. To follow something, write the name of an object below, or player",
         {{"angle", 58, 5, 150, false, "Degrees that it sees, from top to bottom"},
          {"on", 1, 0, 1, true, "Off: it never takes the view. A script can turn it on"},
          {"channel", 0, 0, 64, true, "Only while this channel is on. 0: always"},
          {"blend", 0, 0, 30, false, "Seconds in which the view goes over from the one before, and back to the player. 0: at once"},
          {"follow", 0, 0, 2, true, "What it does with the object of the name below", "Looks at it\0Goes along with it\0Goes along and looks at it\0"},
          {"soft", .4f, 0, 10, false, "Seconds that it is behind when it follows. 0: exactly"},
          {"flat", 0, 0, 1000, false, "A view without perspective, as in an isometric game: the meters from its lower to its upper edge. 0: with perspective"},
          {"far", 1800, 10, 30000, false, "Meters that it sees. More than 1800 is for large islands and mountains"}},
         Needs::Nothing,
         makeBehaviour<Eye>,
         "",
         true, false, false, true},
        {"Motor",
         "Turns the hinges and moves the sliders of this object",
         {{"turn", 45, -3600, 3600, false, "Hinge: degrees per second around its axis"},
          {"slide", 1, -100, 100, false, "Slider: meters per second along its axis"},
          {"force", 1000, 0, 1e7f, false, "The most it can do: newton for a slider, newton meters for a hinge. Heavy things need more."},
          {"channel", 0, 0, 64, true, "0: always. Else only while a Switch has this channel on."},
          {"back", 0, 0, 1, true, "Run back while the channel is off. Else it holds still."}},
         Needs::Joined,
         makeBehaviour<Motor>},
        {"JointDrive",
         "Moves a Configurable joint of this object to a place, or keeps it at a speed. A channel changes it",
         {{"axis", 0, 0, 5, true, "Of this object. Its joint must be free or limited this way", "Along x\0Along y\0Along z\0Around x\0Around y\0Around z\0"},
          {"how", 0, 0, 1, true, "", "To a place\0At a speed\0"},
          {"target", 1, -10000, 10000, false, "Meters or degrees from the start. For a speed: each second"},
          {"other", 0, -10000, 10000, false, "The same, while the channel is off"},
          {"force", 1000, 0, 1e7f, false, "The most it can do: newton, or newton meters around an axis. Heavy things need more."},
          {"channel", 0, 0, 64, true, "0: always the target. Else only while this channel is on."}},
         Needs::Joined,
         makeBehaviour<JointDrive>},
        {"Spring",
         "Pulls hinges and sliders back to where they were, and makes ropes stretch",
         {{"bounces", 2, .05f, 30, false, "How often each second. More is stiffer."}, {"damping", .3f, 0, 10, false, "0 swings long. 1 stops without swinging."}},
         Needs::Joined,
         makeBehaviour<Spring>},
        {"Cord",
         "Draws the ropes of this object. A rope that is longer than the way hangs down",
         {{"width", .04f, .005f, 2, false, "Meters across"},
          {"red", .35f, 0, 1, false, "Its color"}, {"green", .24f, 0, 1, false, "Its color"}, {"blue", .13f, 0, 1, false, "Its color"},
          {"bend", 0, 0, 2, true, "Swings: it lies over what is in its way, but pulls straight. Around corners: it pulls around Static objects, also when they move", "Straight\0Swings\0Around corners\0"}},
         Needs::Joined,
         makeBehaviour<Cord>},
        {"Break",
         "Lets go of this object's joints when the pull is too strong",
         {{"force", 500, 0, 1e7f, false, "Newton. A thing that hangs still pulls with 10 for each kilogram, and a jerk with much more."}},
         Needs::Joined,
         makeBehaviour<Break>},
        {"Animator",
         "Plays an animation made in Tools > Animator, of this object and those below it",
         {{"loop", 1, 0, 1, true, "Again and again. Off: once"},
          {"speed", 1, 0, 100, false, "1: as it was made"},
          {"channel", 0, 0, 64, true, "0: always. Else it plays while this channel is on. Without loop it goes back when the channel is off."}},
         Needs::Still,
         makeBehaviour<Animator>,
         ".anim"},
        {"Particles",
         "Smoke, sparks, dust and fire. They leave along the object's up direction.",
         {{"rate", 20, 0, 100000, false, "New ones each second"},
          {"burst", 0, 0, 100000, true, "New ones at once when it starts, and at each loop"},
          {"loop", 1, 0, 1, true, "Goes on and on. Off: stops after the seconds below"},
          {"seconds", 2, .05f, 600, false, "Length of a loop, or of the whole when loop is off"},
          {"life", 2, .05f, 60, false, "Seconds until a particle is gone"},
          {"speed", 1.5f, 0, 100, false, "Meters per second at the start"},
          {"cone", 15, 0, 180, false, "Degrees from the up direction. 180: to all sides"},
          {"radius", 0, 0, 100, false, "Meters around the object where they begin"},
          {"gravity", 0, -50, 50, false, "Meters per second squared, down. 9.81 for sparks and drops. Below 0: rises"},
          {"drag", 0, 0, 20, false, "How fast the air stops them"},
          {"size", .3f, .005f, 50, false, "Meters across"},
          {"grow", 1, 0, 50, false, "The size at the end, times the size at the start"},
          {"stretch", 0, 0, 1, false, "Draws a streak of this many seconds along its way"},
          {"trail", 0, 0, 10, false, "Seconds of a tail that stays where the particle was, and fades"},
          {"turn", 0, -720, 720, false, "Degrees per second"},
          {"vary", .3f, 0, 1, false, "How much life, speed, size and turn differ"},
          {"red", 1, 0, 1, false, "Color at the start"}, {"green", 1, 0, 1, false, "Color at the start"}, {"blue", 1, 0, 1, false, "Color at the start"},
          {"opacity", .6f, 0, 1, false, "At the start"},
          {"end_red", 1, 0, 1, false, "Color at the end"}, {"end_green", 1, 0, 1, false, "Color at the end"}, {"end_blue", 1, 0, 1, false, "Color at the end"},
          {"end_opacity", 0, 0, 1, false, "At the end"},
          {"glow", 0, 0, 50, false, "0: lit by the scene. More: it shines, and adds to what is behind"},
          {"solid", 0, 0, 1, true, "While it plays: they hit the ground and other bodies. Off: they go through. With Card: they hit what the picture shows"},
          {"bounce", .3f, 0, 1, false, "For solid: the part of the speed that is left after a hit"},
          {"most", 500, 1, 100000, true, "No new ones while there are this many. Over 5,000 only with Card"},
          {"card", 0, 0, 1, true, "The graphics card moves them: up to 100,000. When there are too many, new ones take the place of the oldest. Without tails, and not sorted by distance: best for small ones and for what glows"},
          {"wind", 0, 0, 50, false, "Meters per second of the air that takes them along. Needs drag"},
          {"wind_turn", 0, 0, 360, false, "Degrees: where the wind goes. 0: along the blue axis of the world, 90: along the red one"},
          {"swirl", 0, -1440, 1440, false, "Degrees per second that they go around the object's up direction"},
          {"curl", 0, 0, 50, false, "Meters per second of whirls in the air that carry them about. Not with Card"},
          {"curl_size", 1, .05f, 100, false, "Meters across of a whirl"},
          {"pull", 0, -200, 200, false, "Meters per second squared to the object, as a black hole. Below 0: away from it. Not with Card"},
          {"pull_reach", 5, .05f, 500, false, "Meters. Those that are further away feel no pull"},
          {"pull_fade", 0, 0, 8, false, "0: the pull is the same up to its reach. 1: it gets weaker with the distance, and more does so faster"},
          {"pull_line", 0, 0, 1, true, "The pull goes to the green axis of the object at every height, and not to its middle. With swirl: a tornado, a whirlpool, a beam"},
          needs},
         Needs::Nothing,
         makeBehaviour<ParticleSource>,
         ".png"},
        {"Effect",
         "Plays an effect of many parts: fire with smoke and light, an explosion with sparks and a sound. Make one in the Effect window.",
         {{"start", 1, 0, 1, true, "Plays when the level starts, or when the channel goes on. Off: only scripts play it, with world->effect"},
          {"again", 0, 0, 600, false, "For one that ends: seconds until it plays again. 0: once"},
          {"size", 1, .01f, 100, false, "Times all lengths of the effect"},
          needs},
         Needs::Nothing,
         makeBehaviour<EffectSource>,
         ".effect"},
        {"Ragdoll",
         "An imported character falls as a body with loose limbs. Put it on the object with its Walk or Animate.",
         {{"channel", 0, 0, 64, true, "0: when play starts. Else while a Switch has this channel on; after that its clips go on."},
          {"touch", 0, 0, 1, true, "Also when a dynamic object or the player touches this object. It needs a body."},
          {"mass", 70, .1f, 10000, false, "Kilogram, for all of it"},
          {"bend", 50, 0, 180, false, "Degrees that each bone can bend from its rest pose"},
          {"twist", 20, 0, 180, false, "Degrees that each bone can turn around itself"},
          {"stiffness", 0, 0, 10000, false, "Newton meters that hold the joints. With a few, a character that stands straight stays up."},
          {"rise", .5f, 0, 10, false, "Seconds to go from how it lies to its clips, when the channel goes off. 0: at once"}},
         Needs::Nothing,
         makeRagdoll},
        {"BoneLimit",
         "Another limit for one bone of a Ragdoll, such as a stiff neck. Use one for each bone.",
         {{"bend", 20, 0, 180, false, "Degrees that it can bend from its rest pose"}, {"twist", 10, 0, 180, false, "Degrees that it can turn around itself"}},
         Needs::Nothing,
         makeBehaviour<BoneLimit>,
         "",
         true},
        {"BoneFollow",
         "Follows a bone of the character that it is below, such as a sword in a hand or a Lamp on a helmet. Put it in its place while the character stands in its rest pose.",
         {},
         Needs::Nothing,
         makeBoneFollow},
    };
    static const bool more = (std::ranges::move(walkTypes(), std::back_inserter(list)), std::ranges::move(mindTypes(), std::back_inserter(list)), std::ranges::move(screenTypes(), std::back_inserter(list)), std::ranges::move(flatTypes(), std::back_inserter(list)), std::ranges::move(storyTypes(), std::back_inserter(list)), std::ranges::move(wordTypes(), std::back_inserter(list)), std::ranges::move(surfaceTypes(), std::back_inserter(list)), std::ranges::move(bodyTypes(), std::back_inserter(list)), std::ranges::move(elementTypes(), std::back_inserter(list)), std::ranges::move(climateTypes(), std::back_inserter(list)), std::ranges::move(togetherTypes(), std::back_inserter(list)), std::ranges::move(scatterTypes(), std::back_inserter(list)), true);
    (void)more;
    return list;
}
} // namespace
const std::vector<ComponentType>& componentTypes() { return types(); }
const ComponentType* findComponent(const std::string& name) {
    for (auto& t : types())
        if (t.name == name)
            return &t;
    return nullptr;
}
void registerComponent(ComponentType type) {
    if (!type.make || !validComponentName(type.name) || findComponent(type.name))
        throw std::invalid_argument("A component type needs its own name and code: " + type.name);
    std::set<std::string> names;
    for (auto& f : type.fields)
        if (!validComponentName(f.name) || !names.insert(f.name).second || !(f.low <= f.value && f.value <= f.high))
            throw std::invalid_argument("Invalid field " + f.name + " of component " + type.name);
    types().push_back(std::move(type));
}
void keepComponents(size_t count) {
    types().erase(types().begin() + ptrdiff_t(std::min(count, types().size())), types().end());
    problems().clear();
}
Script::Script(ComponentType type) noexcept {
    auto name = type.name;
    try {
        registerComponent(std::move(type));
    } catch (const std::exception& e) {
        problems().push_back("Script " + name + " is left out. " + e.what());
    }
}
const std::vector<std::string>& scriptProblems() { return problems(); }
std::vector<ComponentType::Field> settingsOf(Behaviour& code) {
    Values v;
    code.inspect(v);
    std::vector<ComponentType::Field> out;
    using Kind = ComponentType::Field::Kind;
    for (auto& s : v.all)
        if (s.setting)
            out.push_back({s.name, s.kind == Value::Kind::Color ? rgbOf(s.now) : s.now.x, s.low, s.high, s.kind != Value::Kind::Number && s.kind < Value::Kind::Words ? true : s.kind == Value::Kind::Color, s.help, s.choices,
                           s.kind == Value::Kind::Color ? Kind::Color : s.kind == Value::Kind::Object ? Kind::Object : s.kind == Value::Kind::Words ? Kind::Words : Kind::Number, s.words});
    return out;
}
std::string Value::text() const {
    if (kind == Kind::Words || kind == Kind::Object)
        return words;
    return kind == Kind::Place || kind == Kind::Color ? std::format("{:g} {:g} {:g}", now.x, now.y, now.z) : std::format("{:g}", now.x);
}
bool Values::stored(const char* name, Value::Kind kind, float* v, size_t count) {
    if (write) {
        write->insert(write->end(), v, v + count);
        for (const char* c = name; *c; c++)
            sign = (sign ^ uint8_t(*c)) * 16777619;
        sign = (sign ^ uint32_t(kind) ^ 0x100) * 16777619;
    } else if (read)
        std::copy_n(std::exchange(read, read + count), count, v);
    return write || read;
}
void Values::operator()(const char* name, Vec3& v) {
    if (stored(name, Value::Kind::Place, &v.x, 3))
        return;
    if (change && change->name == name)
        v = change->now;
    if (!from)
        all.push_back({Value::Kind::Place, name, v});
}
void Values::operator()(const char* name, const std::string& v) {
    if (!write && !read && !from)
        all.push_back({Value::Kind::Words, name, {}, v});
}
void Values::operator()(const char* name, Color& v, const char* help) {
    if (write || read)
        return;
    if (from)
        return void(v = colorOf(*from, name));
    if (change && change->name == name)
        v = {std::clamp(change->now.x, 0.f, 1.f), std::clamp(change->now.y, 0.f, 1.f), std::clamp(change->now.z, 0.f, 1.f)};
    all.push_back({Value::Kind::Color, name, {v.r, v.g, v.b}, {}, true, 0, 0xffffff, help});
}
void Values::words(const char* name, Value::Kind kind, std::string& v, const char* help) {
    if (write || read)
        return;
    if (from)
        return void(v = from->words.at(name));
    if (change && change->name == name)
        v = change->words;
    all.push_back({kind, name, {}, v, true, 0, 0, help});
}
std::vector<float> Behaviour::save() const {
    std::vector<float> out;
    Values v;
    v.write = &out;
    const_cast<Behaviour*>(this)->inspect(v); // It only reads when it writes.
    if (!out.empty())
        out.push_back(-16777216.f - float((v.sign & 0x7fffff) * 2)); // So that a script with other variables does not take them. No variable is so low.
    return out;
}
void Behaviour::load(const std::vector<float>& saved) {
    const auto now = Behaviour::save();
    if (now.empty())
        return;
    const bool old = saved.size() + 1 == now.size() && saved.back() > -16777216.f; // From before 2026-12-27, without the sign.
    if (!old && (saved.size() != now.size() || saved.back() != now.back()))
        throw std::runtime_error("the script had other variables");
    Values v;
    v.read = saved.data();
    inspect(v);
}
std::string scriptTemplate(const std::string& name) {
    if (!validComponentName(name))
        throw std::invalid_argument("Use letters, digits and underscores for a script name");
    std::string text = R"(#include <engine/component.hpp>
#include <engine/math.hpp>
using namespace engine;
namespace {
struct Code : Behaviour {
    float height = .5f, seconds = 2, time = 0;
    Vec3 home;
    void inspect(Values& v) override {
        v("height", height, -100, 100, "Meters up and down from the start");
        v("seconds", seconds, .1f, 600, "The time for one round");
        v("time", time);
        v("home", home);
    }
    void start() override {
        home = world->object(self).transform.position;
    }
    void update(float dt) override {
        time += dt;
        float up = height * std::sin(time / seconds * 2 * pi);
        world->move(self, home + Vec3{0, up, 0}, world->object(self).transform.rotation);
    }
    void touch(size_t other, bool began) override {}
};
Script script(scriptOf<Code>("NAME", "Goes up and down", ComponentType::Needs::Still));
}
)";
    return text.replace(text.find("NAME"), 4, name);
}
std::string componentProblem(const Object& o, const Component& c) {
    auto* type = findComponent(c.type);
    if (!type)
        return "This program has no component named " + c.type + ".";
    if (type->needs == Needs::Still && o.body == Body::Dynamic)
        return c.type + " does not work on a dynamic body.";
    if (type->needs == Needs::Solid && o.body == Body::None)
        return c.type + " needs a body or a trigger.";
    if (type->needs == Needs::Joined && o.joints.empty())
        return c.type + " needs a joint. Set the body to Dynamic and add one under Joints.";
    if (type->player && (o.body != Body::None || o.parent >= 0))
        return c.type + " needs an object with no body and no parent. The player has a body of its own.";
    return {};
}
bool isPlayer(const Object& o) {
    return std::any_of(o.components.begin(), o.components.end(), [](auto& c) {
        auto* type = findComponent(c.type);
        return type && type->player;
    });
}
Air startAir(const Level& level) {
    Air out;
    for (auto& o : level.objects)
        for (auto& c : o.components) {
            if (c.type == "Climate" && !c.file.empty())
                try { // The middle of its first weather.
                    const auto first = WeatherPlan::load(c.file).states[0].values;
                    auto middle = [&](size_t q) { return (first[q].low + first[q].high) / 2; };
                    out.rain = std::max(out.rain, middle(WeatherPlan::Rain)), out.clouds = std::max(out.clouds, middle(WeatherPlan::Clouds));
                    out.gloom = middle(WeatherPlan::Gloom), out.breeze = middle(WeatherPlan::Wind);
                } catch (const std::exception&) { // Play says what is wrong with the file.
                }
            if (c.type != "Day" && c.type != "Weather")
                continue;
            std::map<std::string, float> v = c.values;
            for (auto& f : findComponent(c.type)->fields)
                v.try_emplace(f.name, f.value);
            if (c.type == "Day")
                out.hour = v["hour"], out.haze = v["haze"], out.lean = v["lean"], out.moon = v["moon"];
            else if (v["channel"] == 0)
                out.rain = std::max(out.rain, v["rain"]), out.snow = std::max(out.snow, v["snow"]), out.clouds = std::max(out.clouds, v["clouds"]), out.wind = v["wind"];
        }
    out.wet = out.rain, out.white = out.snow;
    return out;
}
std::vector<std::string> splitNames(const std::string& text, char by) {
    std::vector<std::string> out;
    std::istringstream all(text);
    for (std::string one; std::getline(all, one, by);)
        if (const auto from = one.find_first_not_of(' '); from != one.npos)
            out.push_back(one.substr(from, one.find_last_not_of(' ') + 1 - from));
    return out;
}
Deal::List Deal::list(const std::string& text) {
    List out;
    for (auto& one : splitNames(text)) {
        float number = 1;
        if (const auto gap = one.rfind(' '); gap != one.npos) {
            char* end = nullptr;
            const float n = std::strtof(one.c_str() + gap + 1, &end);
            if (!*end)
                number = n, one.resize(one.find_last_not_of(' ', gap) + 1);
        }
        if (!(number > 0) || !std::isfinite(number))
            throw std::runtime_error("use a number above 0 for " + one);
        out.emplace_back(one, number);
    }
    return out;
}
Deal Deal::read(const std::string& text) {
    const auto middle = text.find('=');
    if (middle == text.npos)
        throw std::runtime_error("write what it takes and gives, for example: coins 5, wood 2 = sword 1");
    return {list(text.substr(0, middle)), list(text.substr(middle + 1))};
}
std::string Deal::say(const List& list) {
    std::string out;
    for (auto& [name, n] : list)
        out += (out.empty() ? "" : ", ") + std::format("{} {}", n, name);
    return out;
}
Deal::List Deal::missing(const Components& world) const {
    List out;
    for (auto& [name, n] : costs)
        if (world.kept(name) < n)
            out.emplace_back(name, n - world.kept(name));
    return out;
}
void Deal::make(Components& world) const {
    for (auto& [name, n] : costs)
        world.keep(name, world.kept(name) - n);
    for (auto& [name, n] : gives)
        world.keep(name, world.kept(name) + n);
}
void addLine(Particles& to, Vec3 from, Vec3 end, Color color, float size, float opacity) {
    const int steps = std::clamp(int(length(end - from) / std::max(size * .6f, .01f)), 1, 400);
    for (int i = 0; i <= steps; i++)
        to.all.push_back({mix(from, end, float(i) / float(steps)), {}, color, opacity, size, 0});
}
void Legs::start(const Components& world, size_t self) {
    if (world.object(self).parent >= 0)
        throw std::runtime_error("it must have no parent");
    goal = world.object(self).transform.position;
    can = leapOf(world.object(self));
    if (world.plane() == Plane::None)
        if (auto floor = const_cast<Components&>(world).physics().raycast(goal, {0, -1, 0}, 5, 0xffff, self))
            lift = floor->distance;
    const_cast<Components&>(world).steer(self, {}, goal, {}); // Others go around it from now on.
}
void Legs::rest(Components& world, size_t self) { world.move(self, world.object(self).transform.position, world.object(self).transform.rotation); }
bool Legs::go(Components& world, size_t self, Vec3 to, float speed, float dt) {
    auto t = world.object(self).transform;
    Vec3 aim = to;
    auto& nav = world.navigation();
    const bool maps = nav && !nav->maps().empty();
    if (nav && nav->flights.contains(self)) // Components::step moves it.
        return plan = 0, true;
    if (maps) {
        if ((plan -= dt) <= 0 || length(goal - to) > 1) {
            route = nav->route(t.position - Vec3{0, lift, 0}, to - Vec3{0, lift, 0}, can);
            next = 1, plan = .4f;
        }
        const auto& points = route.points;
        while (next < points.size() && points[next].way == Route::Way::Floor && length(flat(points[next].at - t.position)) < .15f)
            next++;
        if (next >= points.size())
            return goal = to, false;
        if (points[next].way != Route::Way::Floor) {
            nav->flights[self] = Flight(t.position, points[next].at + Vec3{0, lift, 0}, points[next].way, speed);
            return goal = to, true;
        }
        aim = points[next].at;
    }
    goal = to;
    const auto way = world.ground(aim - t.position);
    const float far = length(way);
    if (far < .1f)
        return false;
    const auto ahead = way * (1 / far);
    const Vec3 feet = t.position - Vec3{0, lift, 0};
    const auto open = [&](Vec3 v) { return maps ? nav->straight(feet, feet + v * .25f) : length(v) < .01f || !world.physics().raycast(t.position, unit(v), .7f, 0xffff, self); };
    const auto goes = world.steer(self, ahead * std::min(speed, far / dt), to, open);
    if (!goes)
        return false;
    const bool blocked = !maps && !open(*goes);
    if (!blocked)
        t.position = t.position + *goes * dt;
    if (world.plane() == Plane::None) {
        const auto to = length(*goes) > .1f ? *goes : way;
        t.rotation.y += wrap(-std::atan2(to.x, to.z) - t.rotation.y) * std::min(1.f, dt * 8);
        if (auto floor = world.physics().raycast(t.position, {0, -1, 0}, lift + 1, 0xffff, self))
            t.position.y += std::clamp(floor->point.y + lift - t.position.y, -4 * dt, 4 * dt);
    }
    world.move(self, t.position, t.rotation);
    return !blocked;
}
struct Components::Data {
    Level& level;
    Physics& physics;
    float sight = sightOf(level); // Of a walking player.
    struct Part {
        std::string type;
        size_t object;
        std::unique_ptr<Behaviour> code; // Null after an error.
        size_t born;                     // Rising in the list.
    };
    std::vector<Part> parts;
    struct Spent { // By one type.
        double now = 0, all = 0, worst = 0;
    };
    bool measured = false;
    size_t measuredSteps = 0;
    std::unordered_map<std::string, Spent> spent;
    struct Watched {
        Stop stop;
        bool met = false; // It stops when this begins.
        std::map<size_t, Vec3> at{}; // Of the step before, for the speed.
    };
    std::vector<Watched> watched;
    bool faults = false;
    std::string halt;
    size_t births = 0;
    std::map<size_t, size_t> born; // Objects that came later than the level.
    std::vector<std::vector<size_t>> of; // Parts of each object.
    std::shared_ptr<Navigation> walks = std::make_shared<Navigation>();
    std::shared_ptr<Minds> minds = std::make_shared<Minds>();
    struct Walker {
        Vec3 at, velocity, goal;
        float radius;
        bool rests;
        size_t step; // Of the last call. Later it stands still.
    };
    std::map<size_t, Walker> walkers;
    struct { // The walkers by place, as they stood when the first one asked in this step.
        static constexpr float cell = 4; // Meters.
        std::unordered_map<uint64_t, std::vector<size_t>> cells;
        size_t step = SIZE_MAX;
        float radius = 0, speed = 0; // The most of all.
        static int along(float v) { return int(std::floor(std::clamp(v, -1e6f, 1e6f) / cell)); }
        static uint64_t key(int x, int y) { return uint64_t(uint32_t(x)) << 32 | uint32_t(y); }
        void put(size_t walker, float x, float y, float r, float v) {
            cells[key(along(x), along(y))].push_back(walker), radius = std::max(radius, r), speed = std::max(speed, v);
        }
    } crowd;
    size_t steps = 0;
    std::set<size_t> moving, hidden, off;
    std::map<int, int> channels;
    std::map<size_t, std::map<int, int>> sent; // Channels by the object that turned them on.
    std::optional<size_t> sender;              // The object whose code runs.
    size_t runs = 0;                           // Its component, while sender has a value.
    std::vector<Wish> wishes;
    struct Loose { // From Components::effect.
        EffectPlayer player;
        Matrix pose;
        float left; // Seconds until it makes no more: one that repeats has one round.
    };
    std::vector<Loose> effects;
    std::map<std::string, std::shared_ptr<const Effect>> effectFiles; // By name.
    unsigned effectSeed = 0;
    std::set<size_t> discarded;
    std::shared_ptr<const Words> words;
    Sequence::Line said; // The line of the cutscene, in the language of the player.
    struct Owed { // Channels of a region that came back. Its own objects need some steps to turn them on again.
        int steps;
        std::map<int, int> sent;
    };
    std::vector<Owed> owed;
    Air air;
    bool aired = false; // Something uses air().
    std::shared_ptr<Tracks> tracks;
    std::map<size_t, Vec3> trackAt; // Where each body made its last mark.
    std::optional<Vec3> stepAt;     // The same, for the feet of the player.
    std::optional<Vec3> feet;       // Of the player, after the last step.
    bool leftFoot = false;
    int trackWait = 0;
    size_t searched = 0; // The objects that softGround knows. Regions add more.
    bool softGround = false;
    void leaveTracks(float dt, const Character* who) {
        if (std::exchange(searched, level.objects.size()) != level.objects.size())
            softGround = std::ranges::any_of(level.objects, [](auto& o) { return o.terrain && std::ranges::any_of(o.terrain->layers, &Terrain::Layer::soft); });
        if ((air.white < .05f && !softGround) || level.plane != Plane::None) {
            tracks.reset(), air.tracks.reset(), trackAt.clear(), stepAt.reset();
            return;
        }
        if (!tracks)
            air.tracks = tracks = std::make_shared<Tracks>();
        tracks->fill(dt * (air.snow / 60 + (softGround ? air.rain / 300 : 0))); // Rain washes mud flat in five minutes.
        if (who) {
            const auto feet = who->feet();
            tracks->center(feet);
            if (!who->grounded())
                stepAt.reset();
            else if (!stepAt || length(feet - *stepAt) > .7f) {
                const Vec3 way = stepAt ? unit(Vec3{feet.x - stepAt->x, 0, feet.z - stepAt->z}) : Vec3{0, 0, 1}, side{way.z, 0, -way.x};
                for (float s : {-.11f, .11f})
                    if (!stepAt || (s < 0) == leftFoot) // Both after a jump.
                        tracks->press(feet + side * s - way * .08f, feet + side * s + way * .1f, .07f);
                leftFoot = !leftFoot, stepAt = feet;
            }
        }
        if (trackWait-- > 0)
            return;
        trackWait = 3;
        for (size_t i = 0; i < level.objects.size(); i++) {
            auto& o = level.objects[i];
            if (o.trigger || (o.body != Body::Dynamic && !moving.contains(i)) || o.body == Body::None || hidden.contains(i))
                continue;
            const auto at = physics.position(i);
            const auto last = trackAt.find(i);
            if (last != trackAt.end() && length(at - last->second) < Tracks::cell)
                continue;
            if (std::max(std::abs(at.x - tracks->middleX()), std::abs(at.z - tracks->middleZ())) > Tracks::width / 2) {
                trackAt.erase(i);
                continue;
            }
            const auto before = last == trackAt.end() ? at : last->second;
            trackAt[i] = at;
            auto box = physics.box(i);
            if (!box)
                continue;
            float wide[3], down = 0;
            for (int k = 0; k < 3; k++)
                wide[k] = std::hypot(box->axes[k].x, box->axes[k].z), down += std::abs(box->axes[k].y);
            std::sort(wide, wide + 3);
            auto floor = physics.raycast(box->center, {0, -1, 0}, down + .1f, 0xffff, i);
            if (!floor)
                continue;
            const auto to = floor->point;
            auto from = to + before - at;
            from.y = to.y;
            tracks->press(length(from - to) < 3 ? from : to, to, wide[1] * .85f); // Farther: it was put there.
        }
    }
    void findHidden() {
        hidden.clear();
        for (size_t i = 0; i < level.objects.size(); i++) // Parents come first.
            if (off.contains(i) || (level.objects[i].parent >= 0 && hidden.contains(size_t(level.objects[i].parent))))
                hidden.insert(i);
    }
    std::set<std::pair<size_t, size_t>> walked; // Object and sensor slot.
    std::vector<Physics::Contact> contacts;
    std::vector<Happening>* told = nullptr;
    void tell(Happening::Kind kind, size_t other, float value, const std::string& text = {}) {
        if (told)
            told->push_back({kind, sender.value_or(size_t(-1)), other, value, text});
    }
    std::vector<Heard> heard;
    std::map<size_t, float> voices;
    std::map<std::string, float> kept;
    struct { // By remember().
        std::map<size_t, std::vector<float>> parts;
        std::map<size_t, Transform> moved;
        std::set<size_t> hidden, made, gone, leaving; // made and gone: since the last call.
        std::map<std::string, float> kept;
        bool any = false;
    } known;
    std::optional<Exit> leaving;
    Ask game = Ask::None; // What a Button asked for.
    std::optional<Vec3> checkpoint, placed;
    std::optional<float> launched;
    Stride stride, boost{1, 1, 1, 1};
    Vec3 carry{}, way{}, aim{0, 0, 1};
    float shaking = 1, shake = 0, last = 1 / 120.f; // last: the length of the step.
    bool back = false;
    std::optional<Sequence::Frame> film; // Its line points into the Cutscene.
    std::set<size_t> actors;
    bool skip = false;
    struct Follow {
        size_t object;
        float distance, height;
        bool looks;
    };
    std::optional<Follow> follow;
    std::optional<FlatView> flat;
    const Character* walker = nullptr; // Only during a step.
    bool acts[size_t(Act::Count)]{};                    // By Act.
    Rumble rumble;
    float letters = 1;
    std::string keys[size_t(Act::Count)], hint, hinted; // hint: for this step. hinted: what the picture shows.
    float hintAt = INFINITY;
    struct Claim {
        float distance = INFINITY;
        size_t by = SIZE_MAX;
    };
    std::array<std::array<Claim, size_t(Act::Count)>, 4> claims, claimed; // Who wants a key, by player and Act. claimed: in the last step.
    std::vector<Second> others;
    std::vector<Vec3> players;
    bool apart = false;
    Partners partners, partnersBefore = [] { Partners all; for (auto& p : all) p.acts.fill(true); return all; }();
    std::array<Moved, 3> moved;
    size_t theirs = 0; // The second player or a later one, from 1, touches something: what it asks is for that one.
    std::array<bool, size_t(Act::Count)> before = [] { std::array<bool, size_t(Act::Count)> all; all.fill(true); return all; }(); // The keys of the last step. A key that is down when the level begins does nothing.
    std::vector<Control> hintParts;
    struct Hit {
        size_t who;
        float amount;
        Vec3 from;
    };
    std::vector<Hit> hits; // For this step.
    bool safe = false;
    struct Noise {
        Vec3 at;
        float reach;
    };
    std::vector<Noise> noises; // For this step.
    struct Ride {
        size_t object;
        Vec3 seat;
        float distance;
    };
    std::optional<Ride> ride, rode; // rode: of the last step.
    std::unique_ptr<Course> course;
    std::optional<float> crouch;
    float conceal = 1, concealed = 1, slow = 1, slowing = 1, exposure = 1, fog = 0, colorful = 1, contrast = 1, warmth = 0, corners = 0; // slow: of the last whole step.
    struct Pace {
        float times;
        const Part* by;
    };
    std::map<size_t, std::vector<Pace>> paces, pacing; // pacing: what counts in this step.
    const Part* now = nullptr;                         // Whose update runs.
    std::map<size_t, Tint> tints;
    struct Mark { // Over the picture, at a place in the scene. part below 0: words.
        Vec3 at;
        std::string words;
        Color color;
        float size, part;
    };
    std::vector<Mark> marks;
    std::vector<Control> markParts;
    std::array<float, 2> turned{};
    std::optional<Pointer> pointer;
    bool cursor = false;
    uint16_t taps = 0;
    Claim pick, picked;
    std::map<size_t, Tint> opened; // Of the last step, for seen().
    Vec3 going{};
    float zoom = 1, aspect = 16 / 9.f;
    std::optional<Camera> camera; // Of the last picture.
    std::optional<size_t> lens;   // The object whose Camera has the view.
    Camera from;                  // Where the view goes over from,
    float over = 0, since = 0;    // in how many seconds, and for how long it does.
    std::optional<Camera> view(const Character* walker, float yaw, float pitch, float fov, float aspect) const;
    std::optional<Camera> blend(std::optional<Camera> to) const;
    void showMarks() {
        markParts.clear();
        if (marks.empty() || !camera || film)
            return;
        auto& c = *camera;
        const Vec3 ahead = unit(c.target - c.eye), right = unit(cross(c.up, ahead)), up = cross(ahead, right);
        const float high = c.ortho > 0 ? c.ortho / 2 : std::tan(c.fov * pi / 360);
        // With more players, this one has only the left half, the upper half or a quarter.
        const bool divided = !others.empty() && others[0].split < 2 && !flat && level.plane == Plane::None;
        const float wide = divided && (others.size() > 2 || others[0].split == 0) ? .5f : 1.f, tall = divided && (others.size() > 2 || others[0].split == 1) ? .5f : 1.f;
        const float whole = aspect * tall / wide;
        const float allAcross = std::max(1280.f, 720 * whole), allDown = std::max(720.f, 1280 / whole); // The units of the picture, see Canvas.
        const float across = allAcross * wide, down = allDown * tall;
        const Vec3 off{(across - allAcross) / 2, (down - allDown) / 2, 0};
        markParts.push_back(part("Canvas", "", {{"order", -30}}));
        for (auto& m : marks) {
            const auto way = m.at - c.eye;
            const float deep = c.ortho > 0 ? 1 : dot(way, ahead);
            if (deep < .1f)
                continue;
            const float x = dot(way, right) / (deep * high * aspect) * across / 2 + off.x, y = -dot(way, up) / (deep * high) * down / 2 + off.y;
            if (std::abs(x - off.x) > across / 2 || std::abs(y - off.y) > down / 2)
                continue;
            auto add = [&](const char* type, const std::string& words, std::map<std::string, float> values, Color color) {
                values.insert({{"anchor_x", .5f}, {"anchor_y", .5f}, {"y", y}, {"red", color.r}, {"green", color.g}, {"blue", color.b}});
                markParts.push_back(part(type, words, values));
            };
            if (m.part < 0) {
                add("Text", m.words, {{"x", x}, {"width", 500}, {"height", m.size * 1.5f}, {"size", m.size}, {"align", 1}}, m.color);
                continue;
            }
            const float wide = 72, filled = (wide - 4) * std::min(m.part, 1.f);
            add("Image", "", {{"x", x}, {"width", wide}, {"height", 10}, {"opacity", .7f}, {"corner", 3}}, {.04f, .05f, .07f});
            if (filled > 1)
                add("Image", "", {{"x", x - (wide - 4 - filled) / 2}, {"width", filled}, {"height", 6}, {"corner", 2}}, m.color);
        }
    }
    void showHint() {
        if (film)
            hint.clear();
        if (hint != hinted) {
            hinted = hint, hintParts.clear();
            if (!hint.empty()) {
                hintParts.push_back(part("Canvas", "", {{"order", 30}}));
                hintParts.push_back(part("Image", "", {{"anchor_y", .72f}, {"width", std::min(1200.f, 60 + 13.f * float(hint.size()))}, {"height", 44}, {"red", .05f}, {"green", .07f}, {"blue", .1f}, {"opacity", .7f}, {"corner", 8}}));
                hintParts.push_back(part("Text", hint, {{"anchor_y", .72f}, {"width", 1200}, {"height", 44}, {"size", 24}, {"align", 1}}));
            }
        }
        hint.clear(), hintAt = INFINITY;
    }
    std::map<size_t, Motion> motions;
    float impact = 0;
    std::map<size_t, Motion::Layer> asked;                  // By cover(), in this step.
    std::map<std::pair<size_t, std::string>, Motion::Layer> askedParts; // The same, for one bone and those below it.
    std::map<size_t, std::optional<Motion::Layer>> covered; // What animate() wants below it.
    void play(size_t object, const Motion::Layer& l) {
        auto& layers = motions[object].layers;
        if (layers.empty() || layers.back().clip != l.clip || layers.back().loop != l.loop || !std::ranges::equal(layers.back().also, l.also, {}, &Motion::Also::clip, &Motion::Also::clip))
            layers.push_back({l.clip, l.speed, l.fade, l.loop, 0, layers.empty() ? 1.f : 0.f});
        layers.back().speed = l.speed, layers.back().also = l.also;
    }
    void cover() {
        for (auto& [i, layer] : asked) {
            if (!covered.contains(i)) {
                auto& layers = motions[i].layers;
                covered[i] = layers.empty() ? std::nullopt : std::optional(layers.back());
            }
            play(i, layer);
        }
        std::erase_if(covered, [&](auto& c) {
            if (asked.contains(c.first))
                return false;
            if (c.second)
                play(c.first, *c.second);
            else
                motions[c.first].layers.clear();
            return true;
        });
        asked.clear();
        for (auto& [i, motion] : motions)
            for (auto& p : motion.parts) {
                auto it = askedParts.find({i, p.bone});
                p.wanted = p.wanted && it != askedParts.end() && it->second.clip == p.layer.clip && it->second.loop == p.layer.loop;
                if (p.wanted)
                    p.layer.speed = it->second.speed, askedParts.erase(it);
            }
        for (auto& [at, layer] : askedParts)
            motions[at.first].parts.push_back({at.second, layer});
        askedParts.clear();
    }
    std::map<size_t, std::shared_ptr<const Rig>> rigs; // Of the animated objects.
    const Rig& rig(size_t object) {
        auto& found = rigs[object];
        for (size_t i = 0; i < level.objects.size() && !found; i++)
            if (isRigModel(level.objects[i].model))
                for (int k = int(i); k >= 0 && !found; k = level.objects[k].parent)
                    if (size_t(k) == object)
                        found = Rig::load(level.objects[i].model);
        if (!found)
            found = std::make_shared<Rig>();
        return *found;
    }
    std::map<size_t, bool> waiting; // Objects whose sound follows a channel, and if it was on.
    void hit(size_t object, float volume) {
        if (auto& s = level.objects[object].sound; !s.file.empty() && s.start == SoundSource::Start::Touch)
            tell(Happening::Sound, object, volume), heard.push_back({object, volume});
    }
    template <class F> void run(Part& p, F call) {
        if (!p.code)
            return;
        auto before = std::exchange(sender, p.object); // A behaviour's call can run no other code, but keep it right.
        runs = size_t(&p - parts.data());
        const Doing doing(p.type.c_str());
        try {
            call(*p.code);
        } catch (const std::exception& e) {
            error("components", "{} on {} stopped: {}", p.type, level.objects[p.object].name, e.what());
            if (faults)
                halt = p.type + " on " + level.objects[p.object].name + " stopped: " + e.what();
            film.reset(), actors.clear(); // Another cutscene shows itself again in the next step.
            p.code.reset();
        }
        sender = before;
    }
    template <class F> void runMeasured(Part& p, F call) {
        if (!p.code)
            return;
        const auto from = std::chrono::steady_clock::now();
        run(p, call);
        spent[p.type].now += std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - from).count();
    }
    std::optional<float> read(Watched& w, size_t i, float dt) {
        const auto dot_ = w.stop.value.size() > 2 && w.stop.value[w.stop.value.size() - 2] == '.' ? w.stop.value.back() : ' ';
        for (auto k : of[i])
            if (parts[k].code) {
                Values all;
                run(parts[k], [&](Behaviour& b) { b.inspect(all); });
                for (auto& v : all.all)
                    if (v.kind == Value::Kind::Place ? dot_ >= 'x' && dot_ <= 'z' && w.stop.value.compare(0, w.stop.value.size() - 2, v.name) == 0 : v.kind < Value::Kind::Place && v.name == w.stop.value)
                        return v.kind == Value::Kind::Place ? (&v.now.x)[dot_ - 'x'] : v.now.x;
            }
        const auto pose = physics.pose(i).position; // Of a root. Below another object, that is its place in it.
        if (w.stop.value.size() == 1 && w.stop.value[0] >= 'x' && w.stop.value[0] <= 'z')
            return (&pose.x)[w.stop.value[0] - 'x'];
        if (w.stop.value != "speed")
            return {};
        const auto [it, fresh] = w.at.try_emplace(i, pose);
        return fresh ? 0 : length(pose - std::exchange(it->second, pose)) / dt;
    }
    void look(float dt) { // After a step.
        for (auto& w : watched) {
            bool met = false;
            for (size_t i = 0; i < level.objects.size(); i++) {
                if (level.objects[i].name != w.stop.object)
                    continue;
                if (const auto v = read(w, i, dt); v && (w.stop.how == '>' ? *v > w.stop.limit : w.stop.how == '<' ? *v < w.stop.limit : std::abs(*v - w.stop.limit) < .0001f)) {
                    met = true;
                    if (!w.met && halt.empty())
                        halt = std::format("{}: it is {:g}", w.stop.text(), *v);
                }
            }
            w.met = met;
        }
    }
    void touch(size_t object, size_t other, bool begin, size_t slot = 0) {
        for (auto i : of[object])
            run(parts[i], [&](Behaviour& b) { slot ? b.sensor(slot, other, begin) : b.touch(other, begin); });
    }
};
Components::Components(const Level&, Physics& physics, std::map<std::string, float> kept, const Memory* memory)
    : Components(physics, std::move(kept), memory) {}
Components::Components(Physics& physics, std::map<std::string, float> kept, const Memory* memory)
    : data(new Data{physics.liveLevel(), physics}) {
    auto& level = data->level;
    data->kept = std::move(kept);
    std::vector<size_t> all(level.objects.size());
    for (size_t i = 0; i < all.size(); i++)
        all[i] = i;
    if (memory)
        hold(*memory);
    if (Course::in(level))
        try {
            data->course = std::make_unique<Course>(level);
        } catch (const std::exception& e) {
            warn("components", "No time trial: {}", e.what());
        }
    add(all, level, memory);
    data->air.wet = data->air.rain, data->air.white = data->air.snow; // It rained or snowed before.
}
void Components::hold(const Memory& memory) {
    for (auto& [channel, count] : memory.sent)
        data->channels[channel] += count;
}
void Components::add(const std::vector<size_t>& at, const Level& source, const Memory* memory) {
    auto& d = *data;
    const auto& level = d.level;
    if (source.objects.size() != level.objects.size())
        throw std::invalid_argument("Add region bodies before their components");
    d.of.resize(level.objects.size());
    const size_t first = d.parts.size();
    for (auto i : at) {
        d.born[i] = ++d.births;
        for (auto& c : level.objects.at(i).components) {
            auto problem = componentProblem(level.objects[i], c);
            Component full = c;
            std::unique_ptr<Behaviour> code;
            if (problem.empty())
                try {
                    auto& type = *findComponent(c.type);
                    full.values.clear(), full.words.clear();
                    for (auto& f : type.fields) {
                        if (f.kind >= ComponentType::Field::Kind::Object) {
                            auto it = c.words.find(f.name);
                            full.words[f.name] = it == c.words.end() ? f.words : it->second;
                            continue;
                        }
                        auto it = c.values.find(f.name);
                        float v = std::clamp(it == c.values.end() ? f.value : it->second, f.low, f.high);
                        full.values[f.name] = f.whole ? std::round(v) : v;
                    }
                    code = type.make(full);
                    if (!code)
                        problem = c.type + " made nothing.";
                } catch (const std::exception& e) {
                    problem = e.what();
                }
            if (!problem.empty())
                warn("components", "{}: {}", level.objects[i].name, problem);
            else
                code->world = this, code->self = i, code->slot = size_t(&c - level.objects[i].components.data());
            d.of[i].push_back(d.parts.size());
            d.parts.push_back({c.type, i, std::move(code), ++d.births});
        }
    }
    for (auto i : at)
        if (auto& s = level.objects[i].sound; !s.file.empty() && s.start == SoundSource::Start::Play) {
            if (s.loop || !memory)
                d.heard.push_back({i, 1});
        } else if (!s.file.empty() && s.start == SoundSource::Start::Channel)
            d.waiting[i] = memory && !s.loop && on(s.channel);
    for (size_t k = first; k < d.parts.size(); k++) {
        d.now = &d.parts[k];
        d.run(d.parts[k], [](Behaviour& b) { b.start(); });
    }
    d.now = nullptr;
    if (memory) {
        for (auto& [n, transform] : memory->moved) {
            auto& o = d.level.objects[at.at(n)];
            o.transform = transform, d.moving.insert(at[n]);
            if (o.body == Body::None) // Physics::pose has moved the bodies.
                d.physics.drive(at[n], transform.position, transform.rotation, 1 / 120.f);
        }
        for (size_t k = first; k < d.parts.size() && k - first < memory->saved.size(); k++)
            if (auto& values = memory->saved[k - first]; !values.empty())
                d.run(d.parts[k], [&](Behaviour& b) {
                    try {
                        b.load(values);
                    } catch (const std::exception& e) { // From another version of a script.
                        warn("components", "{} does not go on from what was saved: {}", d.level.objects[d.parts[k].object].name, e.what());
                    }
                });
        for (size_t n = 0; n < at.size(); n++) // start() can hide what the player saw, such as the objects of a spawner.
            if (const bool hide = memory->hidden.contains(n); hide != d.off.contains(at[n]) && !memory->fresh.contains(n))
                show(at[n], !hide);
        for (auto& [n, layer] : memory->clips)
            if (auto& rig = d.rig(at.at(n)); rig.find(layer.clip)) {
                d.covered.erase(at[n]);
                auto& now = d.motions[at[n]].layers = {layer};
                now[0].weight = 1;
            }
        d.owed.push_back({4, memory->sent});
    }
    d.findHidden();
    for (auto i : at) // So it came, and undo() leaves it.
        if (d.known.any && d.off.contains(i))
            d.known.hidden.insert(i);
    if (!d.rigs.empty())
        releaseImports();
}
Components::Change Components::remember() {
    auto& d = *data;
    auto& k = d.known;
    Change out;
    const bool first = !std::exchange(k.any, true);
    for (size_t i = 0; i < d.level.objects.size() && first; i++) // Where they are before they move.
        if (auto& o = d.level.objects[i]; o.body == Body::None || (o.body == Body::Fixed && d.physics.canMove(i)))
            k.moved.emplace(i, o.transform);
    out.born = d.births, out.gone.assign(k.gone.begin(), k.gone.end()), k.gone.clear();
    const auto runs = d.runs;
    for (auto& p : d.parts) {
        std::vector<float> now;
        d.run(p, [&](Behaviour& b) {
            if (!b.control()) // Menus are of the player, not of the time.
                now = b.save();
        });
        if (auto& was = k.parts[p.born]; now != was) {
            if (!first && !was.empty())
                out.parts.emplace_back(p.born, std::move(was));
            was = std::move(now);
        }
    }
    d.runs = runs;
    for (auto i : d.moving)
        if (const auto& t = d.level.objects[i].transform; d.level.objects[i].body != Body::Dynamic)
            if (auto [it, fresh] = k.moved.try_emplace(i, t); !fresh && std::memcmp(&it->second, &t, sizeof(t)))
                out.moved.emplace_back(i, std::exchange(it->second, t));
    for (auto i : std::exchange(k.made, {})) // Before it was there, nobody saw it.
        if (!d.off.contains(i))
            k.hidden.insert(i);
    if (k.hidden != d.off) {
        for (auto i : d.off)
            if (!first && !k.hidden.contains(i))
                out.hidden.emplace_back(i, false);
        for (auto i : k.hidden)
            if (!d.off.contains(i))
                out.hidden.emplace_back(i, true);
        k.hidden = d.off;
    }
    if (k.kept != d.kept) {
        for (auto& [name, value] : d.kept)
            if (auto it = k.kept.find(name); !first && !name.starts_with("setting.") && (it == k.kept.end() || it->second != value))
                out.kept.emplace_back(name, it == k.kept.end() ? std::nullopt : std::optional(it->second));
        k.kept = d.kept;
    }
    return out;
}
bool Components::sends(size_t object, int channel) const {
    const auto it = data->sent.find(object);
    const auto one = it == data->sent.end() ? decltype(it->second.end()){} : it->second.find(channel);
    return it != data->sent.end() && one != it->second.end() && one->second > 0;
}
void Components::undo(const Change& change, int channel) {
    auto& d = *data;
    auto& k = d.known;
    const auto runs = d.runs;
    for (auto& [i, values] : change.parts)
        if (auto p = std::ranges::lower_bound(d.parts, i, {}, &Data::Part::born); p != d.parts.end() && p->born == i && !(channel && sends(p->object, channel)))
            d.run(*p, [&](Behaviour& b) { b.load(values); }), k.parts[i] = values;
    d.runs = runs;
    for (auto i : change.gone)
        k.leaving.erase(i);
    for (auto& [i, t] : change.moved)
        if (lived(i, change)) {
            const auto now = d.level.objects[i].transform.scale;
            if (now.x != t.scale.x || now.y != t.scale.y || now.z != t.scale.z)
                resize(i, t.scale);
            move(i, t.position, t.rotation), k.moved[i] = d.level.objects[i].transform;
        }
    for (auto& [i, hide] : change.hidden)
        if (lived(i, change))
            show(i, !hide), hide ? void(k.hidden.insert(i)) : void(k.hidden.erase(i));
    for (auto& [name, value] : change.kept)
        if (value)
            d.kept[name] = k.kept[name] = *value;
        else
            d.kept.erase(name), k.kept.erase(name);
}
void Components::forget(const Change& change) {
    for (auto i : change.gone)
        if (data->known.leaving.erase(i))
            data->discarded.insert(i);
}
bool Components::lived(size_t object, const Change& change) const {
    const auto it = data->born.find(object);
    return object < data->level.objects.size() && (it == data->born.end() || it->second <= change.born);
}
bool Components::leaving(size_t object) const { return data->known.leaving.contains(object); }
Components::Memory Components::memory(const std::vector<size_t>& at) {
    auto& d = *data;
    Memory out;
    for (size_t n = 0; n < at.size(); n++) {
        auto i = at[n];
        if (d.moving.contains(i))
            out.moved[n] = d.level.objects[i].transform;
        if (d.off.contains(i))
            out.hidden.insert(n);
        for (auto k : d.of[i]) {
            auto& values = out.saved.emplace_back();
            d.run(d.parts[k], [&](Behaviour& b) { values = b.save(); });
        }
        if (auto it = d.covered.find(i); it != d.covered.end()) {
            if (it->second)
                out.clips[n] = *it->second;
        } else if (auto m = d.motions.find(i); m != d.motions.end() && !m->second.layers.empty())
            out.clips[n] = m->second.layers.back();
        if (auto sent = d.sent.find(i); sent != d.sent.end())
            for (auto& [channel, count] : sent->second)
                out.sent[channel] += count;
    }
    return out;
}
Components::Memory Components::remove(const std::vector<size_t>& at) {
    auto& d = *data;
    // Scripts need their transforms and fields through the final touch and save callbacks.
    d.physics.detachBodies(at);
    const std::set<size_t> gone(at.begin(), at.end());
    film({}); // Its Cutscene can be one of them. Else it shows itself again in the next step.
    if (d.follow && gone.contains(d.follow->object))
        d.follow.reset();
    for (auto& e : d.physics.contacts()) // The end of what they touched.
        for (auto [object, other] : {std::pair{e.a, e.b}, {e.b, e.a}})
            if (!gone.contains(object))
                d.touch(object, other, e.begin, object == e.sensorOwner ? e.sensorSlot : 0);
    auto out = memory(at);
    for (auto i : at) {
        d.moving.erase(i), d.walks->flights.erase(i), d.off.erase(i), d.walkers.erase(i);
        d.sent.erase(i), d.motions.erase(i), d.covered.erase(i), d.rigs.erase(i), d.waiting.erase(i);
        d.known.moved.erase(i), d.known.hidden.erase(i), d.known.made.erase(i), d.known.gone.erase(i), d.known.leaving.erase(i);
        d.born[i] = ++d.births;
        if (findComponent(d.level.objects[i], "Rewind")) // Nobody asks for the past any more.
            d.discarded.merge(d.known.leaving), d.known = {};
        d.level.objects[i] = {.name = "(empty)", .model = ""};
    }
    std::erase_if(d.walked, [&](auto& p) { return gone.contains(p.first); });
    std::erase_if(d.heard, [&](auto& h) { return gone.contains(h.object); });
    std::erase_if(d.contacts, [&](auto& c) { return gone.contains(c.a) || gone.contains(c.b); });
    std::erase_if(d.parts, [&](auto& p) { return gone.contains(p.object) && (d.known.parts.erase(p.born), true); });
    for (auto& list : d.of)
        list.clear();
    for (size_t k = 0; k < d.parts.size(); k++)
        d.of[d.parts[k].object].push_back(k);
    d.findHidden();
    return out;
}
void Motion::step(float dt) {
    for (auto& l : layers) {
        l.time += dt * l.speed;
        l.weight = l.fade > 0 ? std::min(1.f, l.weight + dt / l.fade) : 1;
    }
    auto top = std::find_if(layers.rbegin(), layers.rend(), [](auto& l) { return l.weight >= 1; });
    if (top != layers.rend())
        layers.erase(layers.begin(), top.base() - 1);
    for (auto& [bone, l, wanted] : parts) {
        l.time += dt * l.speed;
        l.weight = std::clamp(l.weight + (l.fade > 0 ? dt / l.fade : 1) * (wanted ? 1 : -1), 0.f, 1.f);
    }
    std::erase_if(parts, [](auto& p) { return !p.wanted && p.layer.weight <= 0; });
}
Components::~Components() = default;
Air& Components::air() {
    data->aired = true;
    return data->air;
}
std::optional<Air> Components::light(Level& level) const {
    auto& base = data->level; // The scene's own values.
    if (!data->aired && !data->tracks && std::none_of(base.lights.begin(), base.lights.end(), [](auto& l) { return l.channel; }))
        return {};
    setAir(level, base, data->air);
    level.lights = base.lights;
    for (auto& l : level.lights)
        if (l.channel && !on(l.channel))
            l.intensity = 0;
    return data->air;
}
void Components::step(float dt, const Character* walker) {
    ENGINE_PROFILE("Components");
    auto& d = *data;
    d.air.lastRain = std::exchange(d.air.rain, 0.f), d.air.lastSnow = std::exchange(d.air.snow, 0.f);
    d.air.blown += (d.air.wind - .6) * dt, d.air.wind = .6f;
    d.air.carried += d.air.breeze * dt, d.air.swayed += d.air.breeze * dt * .06;
    d.air.clouds = d.air.flash = d.air.gloom = d.air.breeze = 0, d.air.walls = 1, d.air.doppler = 0, d.air.seconds += dt, d.steps++, d.minds->now += dt;
    d.cursor = false, d.going = {}, d.taps = 0, d.picked = std::exchange(d.pick, {}), d.rumble = {}, d.boost = {1, 1, 1, 1}, d.carry = {}, d.shake = 0, d.last = dt, d.safe = false, d.zoom = 1;
    d.rode = std::exchange(d.ride, {}), d.crouch.reset();
    d.concealed = std::exchange(d.conceal, 1.f), d.slowing = d.exposure = d.colorful = d.contrast = 1, d.fog = d.warmth = d.corners = 0;
    d.claimed = std::exchange(d.claims, {});
    d.pacing = std::exchange(d.paces, {});
    d.opened.clear();
    for (auto& [i, t] : d.tints)
        if (t.open > 0 || t.hole.radius > 0)
            d.opened[i] = t;
    d.tints.clear(), d.marks.clear();
    d.walker = walker;
    for (auto& [i, motion] : d.motions)
        motion.shapes.clear(), motion.plants.clear(), motion.turns.clear(), motion.reaches.clear();
    for (auto& p : d.parts) {
        float times = d.known.leaving.contains(p.object) ? 0.f : 1.f;
        if (!d.pacing.empty())
            if (auto it = d.pacing.find(p.object); it != d.pacing.end())
                for (auto& one : it->second)
                    times *= one.by == &p ? 1 : one.times;
        d.now = &p;
        if (times > 0)
            if (const auto update = [&](Behaviour& b) { b.update(dt * times); }; d.measured) [[unlikely]]
                d.runMeasured(p, update);
            else
                d.run(p, update);
    }
    d.now = nullptr;
    std::erase_if(d.walks->flights, [&](auto& one) {
        auto& [object, f] = one;
        if (d.hidden.contains(object))
            return true;
        f.time += dt;
        auto turn = d.level.objects[object].transform.rotation;
        if (const auto way = flat(f.to - f.from); length(way) > .05f)
            turn.y += wrap(-std::atan2(way.x, way.z) - turn.y) * std::min(1.f, dt * 10);
        move(object, f.at(f.time), turn);
        return f.time >= f.seconds;
    });
    if (auto* course = d.course.get()) {
        const auto way = stick();
        if (d.hidden.contains(course->player) || d.level.objects[course->player].body != Body::Dynamic) { // A component took the ball away.
            if (!course->over())
                course->state = Course::State::Crashed;
        } else if (!course->over())
            course->drive(d.level, d.physics, way.x, way.z, dt);
        if (course->shieldLeft > 0 || course->boostLeft > 0)
            tint(course->player, course->shine());
        ride(course->player, {}, 0);
    }
    std::erase_if(d.effects, [&](auto& e) {
        e.player.step(dt, e.pose, e.left > 0, wallOf(*this, size_t(-1))), e.left -= dt;
        for (auto& n : e.player.noises)
            blast(n);
        return e.player.done();
    });
    for (auto& n : std::exchange(d.noises, {}))
        for (auto& p : d.parts)
            if (!d.hidden.contains(p.object) && length(position(p.object) - n.at) <= n.reach)
                d.run(p, [&](Behaviour& b) { b.hear(n.at, n.reach); });
    for (auto& h : std::exchange(d.hits, {})) // Those that these cause wait for the next step.
        if (h.who == player ? !d.safe || h.amount < 0 : !d.hidden.contains(h.who))
            for (auto& p : d.parts)
                d.run(p, [&](Behaviour& b) { b.hurt(h.who, h.amount, h.from); });
        else if (h.who == player)
            for (auto& p : d.parts)
                d.run(p, [&](Behaviour& b) { b.blocked(h.amount, h.from); });
    d.slow = d.slowing, std::copy(std::begin(d.acts), std::end(d.acts), d.before.begin()), d.partnersBefore = d.partners;
    d.walker = nullptr, d.skip = false;
    d.air.wet = std::clamp(d.air.wet + (d.air.rain > 0 ? dt * d.air.rain / 10 : -dt / 60), 0.f, std::max(d.air.wet, std::min(1.f, d.air.rain * d.air.soak))); // Wet in 10 seconds, dry in 60.
    d.air.white = std::clamp(d.air.white + (d.air.snow > 0 ? dt * d.air.snow / 60 : d.air.rain > 0 ? -dt / 30 : -dt / 120), 0.f, std::max(d.air.white, d.air.snow)); // White in 60 seconds, gone in 120.
    d.since += dt;
    if (const auto now = plane() == Plane::None ? lens() : std::nullopt; now != d.lens) {
        const auto* c = findComponent(d.level.objects[now ? *now : *d.lens], "Camera");
        d.over = c && d.camera && !d.film ? valueOf(*c, "blend", 0) : 0, d.since = 0;
        if (d.over > 0)
            d.from = *d.camera;
        d.lens = now;
    }
    d.cover();
    d.showHint();
    for (auto& [i, motion] : d.motions)
        motion.step(dt);
    if (!d.motions.empty())
        for (auto& p : d.parts)
            d.measured ? d.runMeasured(p, [](Behaviour& b) { b.posed(); }) : d.run(p, [](Behaviour& b) { b.posed(); });
    for (auto i : d.moving) // Also when it did not move: that stops the body.
        d.physics.drive(i, d.level.objects[i].transform.position, d.level.objects[i].transform.rotation, dt);
    {
        ENGINE_PROFILE("Physics");
        d.physics.step(dt);
    }
    d.leaveTracks(dt, walker);
    d.feet = walker ? std::optional(walker->feet()) : std::nullopt;
    for (auto& e : d.physics.contacts()) {
        d.contacts.push_back(e);
        if (d.told)
            d.told->push_back({Happening::Touch, e.a, e.b, float(e.begin), {}});
        if (e.begin && (e.trigger || e.speed > .3f)) // Slower: it only settles.
            for (auto i : {e.a, e.b})
                d.hit(i, e.trigger ? 1.f : std::min(1.f, e.speed / 5));
        if (d.course && !e.sensorSlot)
            d.course->contact(d.level, e);
        d.impact = e.speed;
        d.touch(e.a, e.b, e.begin, e.a == e.sensorOwner ? e.sensorSlot : 0);
        d.touch(e.b, e.a, e.begin, e.b == e.sensorOwner ? e.sensorSlot : 0);
    }
    d.impact = 0;
    if (auto* course = d.course.get()) {
        course->after(d.physics.pose(course->player).position);
        if (d.back && !course->over()) // A component sends the player back: that ends the run.
            course->state = Course::State::Crashed;
        for (auto i : course->taken)
            if (!d.off.contains(i))
                show(i, false);
    }
    decltype(d.walked) walked;
    if (walker)
        for (auto i : walker->contactSlots())
            walked.insert(i);
    std::erase_if(d.others, [](auto& o) { return !o.body; }); // Gone. Until here, those of the last step count for what runs before them.
    d.players.clear();
    if (walker)
        d.players.push_back(walker->feet() + Vec3{0, d.level.plane == Plane::Above ? 0 : walker->height() / 2, 0});
    std::map<decltype(walked)::value_type, size_t> whose;
    for (auto& o : d.others) { // For what they touch, all are the player. It begins with the first one and ends with the last.
        d.players.push_back(o.middle);
        for (auto i : o.body->contactSlots())
            if (walked.insert(i).second)
                whose[i] = o.number + 1;
        o.body = nullptr;
    }
    auto old = std::exchange(d.walked, walked);
    for (auto i : walked)
        if (!old.contains(i))
            d.theirs = whose.contains(i) ? whose[i] : 0, d.touch(i.first, player, true, i.second), d.hit(i.first, 1);
    d.theirs = 0;
    for (auto i : old)
        if (!walked.contains(i))
            d.touch(i.first, player, false, i.second);
    std::erase_if(d.owed, [&](auto& o) {
        if (--o.steps > 0)
            return false;
        for (auto& [channel, count] : o.sent)
            d.channels[channel] -= count;
        return true;
    });
    for (auto& [i, was] : d.waiting)
        if (auto& s = d.level.objects[i].sound; on(s.channel) != was) {
            was = !was;
            if (was || s.loop)
                d.heard.push_back({i, was ? 1.f : 0.f});
        }
    if (!d.watched.empty())
        d.look(dt);
    if (d.measured) {
        d.measuredSteps++;
        for (auto& [type, s] : d.spent)
            s.all += s.now, s.worst = std::max(s.worst, s.now), s.now = 0;
    }
}
std::string Stop::text() const { return std::format("{} of {} {} {:g}", value, object, how, limit); }
Stop Stop::parse(const std::string& text) {
    Stop out;
    const auto sign = text.find_last_of("<>="), of = text.rfind(" of ", sign);
    auto trim = [](std::string s) {
        s.erase(0, s.find_first_not_of(' ')), s.erase(s.find_last_not_of(' ') + 1);
        return s;
    };
    if (sign != std::string::npos && of != std::string::npos) {
        const auto number = trim(text.substr(sign + 1));
        const auto [end, wrong] = std::from_chars(number.data(), number.data() + number.size(), out.limit);
        out.value = trim(text.substr(0, of)), out.object = trim(text.substr(of + 4, sign - of - 4)), out.how = text[sign];
        if (wrong == std::errc{} && end == number.data() + number.size() && std::isfinite(out.limit) && !out.value.empty() && !out.object.empty())
            return out;
    }
    throw std::invalid_argument("Write a stop as: speed of Ball > 10");
}
std::vector<Value> Components::values(size_t object, size_t slot) {
    Values out;
    if (auto& of = data->of.at(object); slot < of.size())
        data->run(data->parts[of[slot]], [&](Behaviour& b) { b.inspect(out); });
    return std::move(out.all);
}
void Components::change(size_t object, size_t slot, const Value& value) {
    Values out;
    out.change = &value;
    data->run(data->parts[data->of.at(object).at(slot)], [&](Behaviour& b) { b.inspect(out); });
}
std::map<std::pair<size_t, size_t>, Components::Live> Components::live() {
    std::map<std::pair<size_t, size_t>, Live> out;
    for (size_t i = 0; i < data->of.size(); i++)
        for (size_t slot = 0; slot < data->of[i].size(); slot++) {
            auto all = values(i, slot);
            const auto& o = data->level.objects[i];
            const auto& c = o.components.at(slot);
            const auto* type = findComponent(c.type);
            std::erase_if(all, [&](auto& v) {
                if (!v.setting || !type)
                    return false;
                const auto f = std::ranges::find(type->fields, v.name, &ComponentType::Field::name);
                if (f == type->fields.end())
                    return false;
                if (v.kind >= Value::Kind::Words && v.kind != Value::Kind::Color) {
                    const auto it = c.words.find(v.name);
                    return v.words == (it == c.words.end() ? f->words : it->second);
                }
                const auto it = c.values.find(v.name);
                const float given = std::clamp(it == c.values.end() ? f->value : it->second, f->low, f->high);
                return (v.kind == Value::Kind::Color ? rgbOf(v.now) : v.now.x) == (f->whole ? std::round(given) : given);
            });
            if (!all.empty())
                out[{i, slot}] = {o.name, c.type, std::move(all)};
        }
    return out;
}
void Components::recall(const std::map<std::pair<size_t, size_t>, Live>& live) {
    for (auto& [at, was] : live)
        if (at.first < data->of.size() && at.second < data->of[at.first].size())
            if (auto& o = data->level.objects[at.first]; o.name == was.object && o.components.at(at.second).type == was.type) {
                const auto now = values(at.first, at.second);
                for (auto& v : was.values) // Of a variable with another kind, the old value means nothing.
                    if (std::ranges::any_of(now, [&](auto& n) { return n.name == v.name && n.kind == v.kind; }))
                        change(at.first, at.second, v);
            }
}
void Components::measure(bool on) {
    if (on != data->measured)
        data->measured = on, data->measuredSteps = 0, data->spent.clear();
}
std::vector<Components::Cost> Components::costs() {
    auto& d = *data;
    std::vector<Cost> out;
    for (auto& [type, s] : d.spent)
        out.push_back({type, size_t(std::ranges::count(d.parts, type, &Data::Part::type)), float(s.all / double(std::max<size_t>(d.measuredSteps, 1))), float(s.worst)});
    std::ranges::sort(out, std::greater{}, &Cost::mean);
    d.measuredSteps = 0, d.spent.clear();
    return out;
}
void Components::watch(std::vector<Stop> stops, bool faults) {
    auto& d = *data;
    d.watched.clear(), d.halt.clear(), d.faults = faults;
    for (auto& s : stops) {
        const auto all = find(s.object);
        if (all.empty())
            throw std::invalid_argument("No object is named " + s.object);
        Data::Watched w{s};
        if (std::ranges::none_of(all, [&](size_t i) { return d.read(w, i, 1).has_value(); }))
            throw std::invalid_argument(s.object + " shows no value named " + s.value);
        d.watched.push_back(std::move(w));
    }
}
std::string Components::stopped() { return std::exchange(data->halt, {}); }
std::vector<Components::Heard> Components::sounds() { return std::exchange(data->heard, {}); }
void Components::play(size_t object, float volume, float from, float pitch) {
    if (data->level.objects.at(object).sound.file.empty())
        throw std::invalid_argument("The object has no sound: " + data->level.objects[object].name);
    data->tell(Happening::Sound, object, volume);
    data->heard.push_back({object, std::clamp(volume, 0.f, 1.f), false, std::max(from, 0.f), std::clamp(pitch, .1f, 4.f)});
}
void Components::playMore(size_t object, size_t slot, float volume) {
    data->tell(Happening::Sound, object, volume);
    data->heard.push_back({.object = object, .volume = volume, .slot = slot});
}
float Components::voice(size_t object) const {
    auto it = data->voices.find(object);
    return it == data->voices.end() ? 0 : it->second;
}
void Components::voice(size_t object, float loud) { data->voices[object] = loud; }
void Components::loudness(size_t object, float volume, float pitch) {
    data->heard.push_back({object, std::clamp(volume, 0.f, 1.f), true, 0, pitch > 0 ? std::clamp(pitch, .1f, 4.f) : 0});
}
const std::optional<Components::Exit>& Components::leaving() const { return data->leaving; }
void Components::ask(Ask what) { data->game = what; }
Components::Ask Components::asked() const { return data->game; }
void Components::leave(const std::string& level, int start, bool stay, int game) {
    if (!data->leaving)
        data->leaving = {level, start, stay, game};
}
void Components::sendBack() { (data->theirs ? data->moved[data->theirs - 1].back : data->back) = true; }
void Components::checkpoint(Vec3 feet) { data->checkpoint = feet; }
void Components::place(Vec3 feet) { (data->theirs ? data->moved[data->theirs - 1].place : data->placed) = feet; }
void Components::launch(float height) { (data->theirs ? data->moved[data->theirs - 1].launch : data->launched) = std::max(height, 0.f); }
void Components::stride(const Stride& how) { data->stride = how; }
Stride Components::stride() const {
    auto &s = data->stride, &b = data->boost;
    return {s.speed * b.speed, s.run * b.run, s.jump * b.jump, s.gravity * b.gravity};
}
void Components::boost(const Stride& t) {
    auto& b = data->boost;
    b = {b.speed * t.speed, b.run * t.run, b.jump * t.jump, b.gravity * t.gravity};
}
void Components::carry(Vec3 velocity) { data->carry = data->carry + velocity; }
void Behaviour::sound() const {
    if (!world->object(self).sound.file.empty())
        world->play(self);
}
float Behaviour::away() const { return world->nearest(world->position(self)); }
static std::minstd_rand chance{std::random_device{}()};
void playByNumbers() { chance.seed(1); }
float Behaviour::any(float low, float high) {
    auto& random = chance;
    return low + (high - low) * float(random() % 10001) / 10000;
}
void Components::hurt(size_t object, float amount, Vec3 from) { data->hits.push_back({object, amount, from}); }
void Components::protect() { data->safe = true; }
void Components::ride(size_t object, Vec3 seat, float distance) {
    if (plane() != Plane::None)
        throw std::invalid_argument("The player can only ride in a 3D level");
    data->ride = {object, seat, distance};
}
Course* Components::course() { return data->course.get(); }
const Course* Components::course() const { return data->course.get(); }
std::optional<size_t> Components::riding() const { return data->rode ? std::optional(data->rode->object) : std::nullopt; }
Vec3 Components::stick() const {
    if (length(data->way) < .001f)
        return {};
    const auto way = unit(data->way), ahead = unit(flat(data->aim));
    return {dot(way, {ahead.z, 0, -ahead.x}), 0, dot(way, ahead)};
}
void Components::crouch(float height) { data->crouch = std::min(data->crouch.value_or(height), height); }
void Components::conceal(float part) { data->conceal *= std::clamp(part, 0.f, 1.f); }
float Components::concealed() const { return data->concealed; }
void Components::blast(const EffectPlayer::Noise& n) { data->heard.push_back({.object = size_t(-1), .volume = n.volume, .pitch = n.pitch, .file = n.file, .at = n.at, .reach = n.reach}); }
void Components::effect(const std::string& name, Vec3 at, Vec3 up, float size) {
    auto& d = *data;
    auto& file = d.effectFiles[name];
    if (!file) {
        std::string from;
        for (auto& o : d.level.objects)
            for (auto& c : o.components)
                if (c.type == "Effect" && std::filesystem::path(c.file).stem() == name)
                    from = c.file;
        if (from.empty() && !std::ranges::count(Effect::ready(), name))
            throw std::invalid_argument("There is no effect " + name + ". Give an object of the level an Effect with that file. Its start can be off.");
        file = std::make_shared<const Effect>(Effect::of(from.empty() ? "@" + name : from));
    }
    if (d.effects.size() >= 256)
        d.effects.erase(d.effects.begin()); // The oldest.
    up = unit(up, {0, 1, 0});
    const Vec3 side = unit(cross(up, std::abs(up.z) < .9f ? Vec3{0, 0, 1} : Vec3{0, 1, 0})), ahead = cross(side, up);
    d.effects.push_back({EffectPlayer(file, d.effectSeed++, size), Matrix{{side.x, side.y, side.z, 0, up.x, up.y, up.z, 0, ahead.x, ahead.y, ahead.z, 0, at.x, at.y, at.z, 1}}, file->length()});
}
void Components::noise(Vec3 at, float reach) { data->noises.push_back({at, reach}); }
void Components::pace(size_t object, float times) { data->paces[object].push_back({std::clamp(times, 0.f, 10.f), data->now}); }
void Components::slow(float times) { data->slowing *= std::clamp(times, .02f, 4.f); }
float Components::slowed() const { return data->slow; }
void Components::mood(float exposure, float fog) { data->exposure *= std::max(exposure, 0.f), data->fog += std::max(fog, 0.f); }
void Components::tone(float color, float contrast, float warmth, float corners) {
    data->colorful *= std::max(color, 0.f), data->contrast *= std::max(contrast, 0.f), data->warmth += warmth, data->corners += corners;
}
PostSettings Components::mood(PostSettings look) const {
    look.exposure = std::clamp(look.exposure * data->exposure, .01f, 100.f), look.fog = std::min(look.fog + data->fog, 1.f);
    look.saturation = std::min(look.saturation * data->colorful, 4.f), look.contrast = std::min(look.contrast * data->contrast, 4.f);
    look.warmth = std::clamp(look.warmth + data->warmth, -1.f, 1.f), look.vignette = std::clamp(look.vignette + data->corners, 0.f, 1.f);
    if (data->course && look.bloom > 0)
        look.bloom = .18f;
    if (auto& film = data->film; film && film->camera && film->blur > 0)
        look.focus = length(film->camera->target - film->camera->eye), look.blur = film->blur;
    return look;
}
std::vector<std::pair<size_t, float>> Components::around(Vec3 at, float reach) const {
    std::vector<std::pair<size_t, float>> out;
    for (size_t i = 0; i < size(); i++) {
        auto& o = object(i);
        if (o.trigger || o.model.empty() || data->hidden.contains(i))
            continue;
        auto way = at - position(i);
        if (auto box = o.body == Body::None ? std::nullopt : data->physics.box(i)) {
            way = at - box->center;
            for (auto& a : box->axes)
                if (const float half = length(a); half > 0) {
                    const auto along = a * (1 / half);
                    way = way - along * std::clamp(dot(way, along), -half, half);
                }
        }
        if (const float far0 = length(way); far0 <= reach)
            out.emplace_back(i, far0);
    }
    std::stable_sort(out.begin(), out.end(), [](auto& a, auto& b) { return a.second < b.second; });
    return out;
}
void Components::bring(size_t index, Vec3 at, Vec3 speed) {
    auto& o = object(index);
    if (o.parent >= 0)
        throw std::invalid_argument(o.name + " must have no parent");
    if (o.body == Body::Dynamic) {
        const auto turn = data->physics.pose(index).rotation;
        show(index, true);
        data->physics.pose(index, {at, turn, speed, {}});
    } else
        move(index, at, o.transform.rotation), show(index, true);
}
void Components::copy(size_t index) {
    auto& all = data->level.objects;
    if (!data->sender)
        throw std::logic_error("Only a behaviour can ask for a copy");
    if (all.at(index).parent >= 0)
        throw std::invalid_argument(all[index].name + " must have no parent");
    auto family = familyOf(data->level, int(index));
    for (int i : family)
        for (auto& j : all[size_t(i)].joints)
            if (j.to >= 0 && !std::binary_search(family.begin(), family.end(), j.to))
                throw std::invalid_argument(all[index].name + " has a joint to " + all[size_t(j.to)].name + ", so it cannot be copied");
    data->wishes.push_back({index, data->runs});
}
std::vector<Components::Wish> Components::wishes() { return std::exchange(data->wishes, {}); }
bool Components::wishing() const { return !data->wishes.empty(); }
void Components::discard(size_t index) {
    show(index, false);
    if (auto& k = data->known; !k.any)
        data->discarded.insert(index);
    else if (k.leaving.insert(index).second)
        k.gone.insert(index);
}
std::set<size_t> Components::discarded() { return std::exchange(data->discarded, {}); }
void Components::speak(std::shared_ptr<const Words> words) { data->words = std::move(words); }
std::string Components::say(const std::string& words) const {
    if (data->words)
        if (auto it = data->words->find(words); it != data->words->end())
            return it->second;
    return words;
}
void Components::made(const Wish& wish, size_t object) {
    if (data->known.any)
        data->known.made.insert(object);
    data->run(data->parts.at(wish.part), [&](Behaviour& b) { b.made(object); });
}
void Components::tint(size_t object, const Tint& how) {
    auto& to = data->tints[object];
    const auto last = to;
    to = how, to.dials = last.dials, to.open = last.open, to.hole = last.hole;
}
void Components::open(size_t object, float part) {
    auto& to = data->tints.try_emplace(object, Tint{.paints = false}).first->second.open;
    to = std::max(to, std::clamp(part, 0.f, 1.f));
}
void Components::hole(size_t object, float radius) {
    if (walker())
        data->tints.try_emplace(object, Tint{.paints = false}).first->second.hole = {walker()->feet(), std::clamp(radius, 0.f, 10.f)};
}
void Components::dial(size_t object, int number, float value) {
    if (number < 1 || number > 4 || !(std::abs(value) <= 10000))
        throw std::invalid_argument("A surface has the numbers 1 to 4, from -10000 to 10000");
    data->tints.try_emplace(object, Tint{.paints = false}).first->second.dials[size_t(number - 1)] = value;
}
const std::map<size_t, Components::Tint>& Components::tints() const { return data->tints; }
void Components::label(Vec3 at, const std::string& words, Color color, float size) { data->marks.push_back({at, say(words), color, size, -1}); }
void Components::bar(Vec3 at, float part, Color color) { data->marks.push_back({at, "", color, 0, std::max(part, 0.f)}); }
void Components::turn(float yaw, float pitch) { data->turned[0] += yaw, data->turned[1] += pitch; }
void Components::zoom(float times) { data->zoom = std::max(times, .1f); }
std::array<float, 2> Components::turned() { return std::exchange(data->turned, {}); }
void Components::shaking(float part) { data->shaking = part; }
void Components::shake(float meters) { data->shake = std::max(data->shake, meters * data->shaking); }
void Components::steer(Vec3 way, Vec3 look) {
    data->way = way;
    if (plane() == Plane::None)
        data->aim = unit(look);
    else if (length(way) > 0 || data->aim.z)
        data->aim = unit(way, {1, 0, 0});
}
Vec3 Components::way() const { return data->way; }
void Components::cursor() { data->cursor = true; }
bool Components::cursorShows() const { return data->cursor; }
void Components::point(const std::optional<Pointer>& pointer) { data->pointer = pointer; }
const std::optional<Pointer>& Components::pointer() const { return data->pointer; }
void Components::go(Vec3 way) { data->going = way; }
Vec3 Components::going() const { return data->going; }
void Components::tap(Act act) { data->taps |= uint16_t(1 << size_t(act)); }
uint16_t Components::tapping() const { return data->taps; }
// As holed() in fade.sh. back: to the camera, length 1.
static bool inHole(const Level::Hole& hole, Vec3 at, Vec3 back) {
    const Vec3 low = at - hole.feet - Vec3{0, .6f, 0};
    const float along = dot(low - Vec3{0, .4f, 0}, back);
    if (hole.radius <= 0 || along < .35f || at.y < hole.feet.y + .3f)
        return false;
    const Vec3 to = low - back * dot(low, back), up = (Vec3{0, 1, 0} - back * back.y) * .9f;
    return length(to - up * std::clamp(dot(to, up) / std::max(dot(up, up), 1e-4f), 0.f, 1.f)) < hole.radius - .15f;
}
std::optional<Physics::Hit> Components::seen(Vec3 from, Vec3 way) const {
    const auto start = from;
    for (int i = 0; i < 16; i++) {
        auto hit = data->physics.raycast(from, way, 1000);
        if (hit)
            hit->distance = length(hit->point - start);
        bool gone = false;
        for (int k = hit ? int(hit->object) : -1; k >= 0 && !gone; k = object(size_t(k)).parent)
            if (auto it = data->opened.find(size_t(k)); it != data->opened.end())
                gone = it->second.open > .5f || inHole(it->second.hole, hit->point, unit(way) * -1);
        if (gone) {
            from = hit->point + unit(way) * .02f;
            continue;
        }
        if (!hit || hit->normal.y >= .6f || (object(hit->object).visible && !hidden().contains(hit->object)))
            return hit;
        from = hit->point + unit(way) * .02f;
    }
    return {};
}
void Components::pick(size_t object, float distance) {
    if (distance < data->pick.distance)
        data->pick = {distance, object};
}
std::optional<size_t> Components::picked() const { return data->picked.by != SIZE_MAX ? std::optional(data->picked.by) : std::nullopt; }
Pointer pointAt(const Camera& c, float x, float y, float aspect) {
    const Vec3 ahead = unit(c.target - c.eye), right = unit(cross(c.up, ahead)), up = cross(ahead, right);
    const float high = c.ortho > 0 ? c.ortho / 2 : std::tan(c.fov * pi / 360);
    const Vec3 beside = right * (x * high * aspect) + up * (y * high);
    return c.ortho > 0 ? Pointer{c.eye + beside, ahead} : Pointer{c.eye, unit(ahead + beside)};
}
Vec3 Components::aim() const { return data->aim; }
Vec3 Components::middle() const { return walker()->feet() + Vec3{0, plane() == Plane::None ? .9f : plane() == Plane::Side ? .5f : 0, 0}; }
void Components::settle(Character& body, Vec3& velocity, Vec3& home, FlatPlayer* flat) {
    if (!flat && plane() == Plane::None) {
        const float wanted = data->crouch ? std::clamp(*data->crouch, .65f, 1.75f) : 1.75f;
        if (wanted != body.height())
            body.height(wanted);
        body.through(data->ride ? std::optional(data->ride->object) : std::nullopt);
        if (data->ride && !data->back) {
            const auto m = pose(data->ride->object);
            const auto axis = [&](int k) { return unit(Vec3{m.m[k * 4], m.m[k * 4 + 1], m.m[k * 4 + 2]}); };
            const auto& seat = data->ride->seat;
            body.place(Vec3{m.m[12], m.m[13], m.m[14]} + axis(0) * seat.x + axis(1) * seat.y + axis(2) * seat.z), velocity = {};
            data->placed.reset(), data->launched.reset(), data->carry = {};
        }
    }
    if (length(data->carry) > 0)
        body.move(data->carry, data->last, body.grounded());
    auto placed = std::exchange(data->placed, {});
    const auto launched = std::exchange(data->launched, {});
    if (data->checkpoint)
        home = *data->checkpoint;
    if (sentBack())
        placed = home, data->ride.reset();
    if (placed)
        body.place(*placed), velocity = {};
    else if (launched)
        velocity.y = flat ? flat->launch(*launched) : stride().rise(*launched);
}
const std::optional<Vec3>& Components::checkpoint() const { return data->checkpoint; }
void Components::press(Act act, bool held, std::string key) { data->acts[size_t(act)] = held, data->keys[size_t(act)] = std::move(key); }
void Components::track(Vec3 from, Vec3 to, float radius) {
    if (data->tracks)
        data->tracks->press(from, to, std::clamp(radius, 0.f, 10.f));
}
void Components::rumble(float strong, float weak) {
    auto& r = data->rumble;
    r = {std::max(r.strong, strong), std::max(r.weak, weak)};
}
const Rumble& Components::rumble() const { return data->rumble; }
void Components::letters(float larger) { data->letters = larger; }
float Components::letters() const { return data->letters; }
void Components::hint(Act act, const std::string& words, float distance) {
    if (distance < data->hintAt)
        data->hintAt = distance, data->hint = data->keys[size_t(act)].empty() ? say(words) : data->keys[size_t(act)] + ": " + say(words);
}
void Components::hint(const std::string& words, float distance) {
    if (distance < data->hintAt)
        data->hintAt = distance, data->hint = say(words);
}
bool Components::held(Act act) const { return data->acts[size_t(act)]; }
bool Components::use(Act act, const std::string& words, float distance) {
    if (!data->now)
        return false;
    const auto self = data->now->object;
    const auto k = size_t(act);
    const auto at = position(self);
    // The nearer player has it, and with the same distance both.
    std::array<float, 4> far{walker() ? length(middle() - at) : 0, INFINITY, INFINITY, INFINITY};
    for (auto& o : data->others)
        far[o.number + 1] = length(o.middle - at);
    const float least = *std::ranges::min_element(far);
    for (size_t who = 0; who < far.size(); who++)
        if (auto& claim = data->claims[who][k]; far[who] <= least && distance < claim.distance)
            claim = {distance, self};
    if (!words.empty())
        hint(act, words, distance);
    bool theirs = false;
    for (size_t i = 0; i < data->partners.size(); i++)
        theirs |= data->partners[i].acts[k] && !data->partnersBefore[i].acts[k] && data->claimed[i + 1][k].by == self;
    return theirs || used(act) == self;
}
std::optional<size_t> Components::offered(Act act) const {
    const auto by = data->claimed[0][size_t(act)].by;
    return by != SIZE_MAX ? std::optional(by) : std::nullopt;
}
std::optional<size_t> Components::used(Act act) const {
    const auto k = size_t(act);
    return data->acts[k] && !data->before[k] && data->claimed[0][k].by != SIZE_MAX ? std::optional(data->claimed[0][k].by) : std::nullopt;
}
bool Components::sentBack() { return std::exchange(data->back, false); }
const std::map<std::string, float>& Components::kept() const { return data->kept; }
void Components::keep(const std::string& name, float value) {
    if (!std::isfinite(value))
        throw std::invalid_argument("Invalid value to keep: " + name);
    if (auto [it, first] = data->kept.try_emplace(name, value); first || it->second != value)
        it->second = value, data->tell(Happening::Kept, size_t(-1), value, name);
}
float Components::kept(const std::string& name, float otherwise) const {
    auto it = data->kept.find(name);
    return it == data->kept.end() ? otherwise : it->second;
}
const std::map<size_t, Motion>& Components::motions() const { return data->motions; }
std::vector<Particles> Components::particles() const {
    std::vector<Particles> out;
    for (auto& p : data->parts)
        if (!data->hidden.contains(p.object))
            data->run(p, [&](Behaviour& b) {
                if (auto* now = b.particles(); now && (!now->all.empty() || now->cloud))
                    out.push_back(*now);
                if (auto* e = b.effect())
                    e->particles(out);
            });
    for (auto& e : data->effects)
        e.player.particles(out);
    return out;
}
std::map<size_t, std::shared_ptr<const Voxels>> Components::voxels() const {
    std::map<size_t, std::shared_ptr<const Voxels>> out;
    for (auto& p : data->parts)
        data->run(p, [&](Behaviour& b) {
            if (auto now = b.voxels())
                out[p.object] = std::move(now);
        });
    return out;
}
static Vec3 through(Vec3 p, const Matrix& m) {
    const auto v = bx::mul(bx::Vec3{p.x, p.y, p.z}, m.m);
    return {v.x, v.y, v.z};
}
static std::array<float, 4> digAll(Components& world, Vec3 at, float radius, Voxels::How how, int material) {
    std::array<float, 4> out{};
    std::vector<std::pair<Vec3, Vec3>> free; // Middles and half sizes.
    if (how == Voxels::How::Fill) {
        for (auto p : world.players())
            free.push_back({p, {.4f, .95f, .4f}});
        for (size_t i = 0; i < world.size(); i++)
            if (auto box = world.object(i).body == Body::Dynamic && !world.hidden().contains(i) ? world.physics().box(i) : std::nullopt)
                free.push_back({box->center, {std::abs(box->axes[0].x) + std::abs(box->axes[1].x) + std::abs(box->axes[2].x), std::abs(box->axes[0].y) + std::abs(box->axes[1].y) + std::abs(box->axes[2].y),
                                              std::abs(box->axes[0].z) + std::abs(box->axes[1].z) + std::abs(box->axes[2].z)}});
    }
    for (auto& [object, was] : world.voxels()) {
        if (world.hidden().contains(object))
            continue;
        auto& ground = const_cast<Voxels&>(*was); // The one that the component has.
        const auto place = Voxels::place(world.pose(object));
        Matrix back;
        bx::mtxInverse(back.m, place.m);
        const float half = ground.size / 2;
        const auto some = ground.change(through(at, back), radius, how, material, [&](Vec3 p) {
            const auto q = through(p, place);
            return std::ranges::any_of(free, [&](auto& f) { return std::abs(q.x - f.first.x) < f.second.x + half && std::abs(q.y - f.first.y) < f.second.y + half && std::abs(q.z - f.first.z) < f.second.z + half; });
        });
        for (size_t k = 0; k < out.size(); k++)
            out[k] += some[k];
        if (const auto fresh = ground.refresh(); !fresh.empty())
            world.physics().reshape(object, ground, fresh);
    }
    return out;
}
std::array<float, 4> Components::dig(Vec3 at, float radius) { return digAll(*this, at, radius, Voxels::How::Dig, 0); }
std::array<float, 4> Components::fill(Vec3 at, float radius, int material) { return digAll(*this, at, radius, Voxels::How::Fill, material); }
std::optional<Components::Cell> Components::cell(Vec3 from, Vec3 direction, float length) const {
    const auto hit = data->physics.raycast(from, direction, length);
    if (!hit || object(hit->object).components.empty() || !findComponent(object(hit->object), "Voxels"))
        return {};
    const auto all = voxels();
    const auto it = all.find(hit->object);
    if (it == all.end())
        return {};
    auto& ground = *it->second;
    const auto place = Voxels::place(pose(hit->object));
    Matrix back;
    bx::mtxInverse(back.m, place.m);
    // The surface of the smooth kind is up to a cell away from the middle of what is full.
    const auto along = hit->normal * (ground.size * .25f);
    std::optional<size_t> full, open;
    for (int k = 1; k <= 5 && !full; k++)
        if (const auto c = ground.cell(through(hit->point - along * float(k), back)); c && ground.solid[*c] > 0)
            full = c;
    for (int k = 1; k <= 5 && !open; k++)
        if (const auto c = ground.cell(through(hit->point + along * float(k), back)); c && ground.solid[*c] <= 0)
            open = c;
    if (!full)
        return {};
    return Cell{hit->object, through(ground.middle(*full), place), open ? through(ground.middle(*open), place) : hit->point + hit->normal * ground.size, hit->point, hit->normal, ground.size, ground.kind[*full]};
}
std::map<size_t, std::vector<LitVertex>> Components::meshes() const {
    std::map<size_t, std::vector<LitVertex>> out;
    for (auto& p : data->parts)
        if (!data->hidden.contains(p.object))
            data->run(p, [&](Behaviour& b) {
                if (auto* now = b.mesh(); now && !now->empty())
                    out[p.object] = *now;
            });
    return out;
}
std::vector<std::array<float, 4>> Components::pushing(Vec3 eye) const {
    auto& d = *data;
    std::vector<std::pair<float, std::array<float, 4>>> all;
    if (d.level.plane != Plane::None || std::ranges::none_of(d.level.objects, [](auto& o) {
            return o.terrain && (!o.terrain->plants.empty() || std::ranges::any_of(o.terrain->kinds, [](auto& k) { return k.density > 0; }));
        }))
        return {};
    if (d.feet)
        all.push_back({0, {d.feet->x, d.feet->y, d.feet->z, .9f}});
    for (size_t i = 0; i < size(); i++) {
        auto& o = d.level.objects[i];
        const bool walks = d.motions.contains(i);
        if (o.trigger || d.hidden.contains(i) || !(walks || (o.body != Body::None && (o.body == Body::Dynamic || d.moving.contains(i)))))
            continue;
        const auto at = position(i);
        const float away = length(at - eye);
        if (away > 40)
            continue;
        const auto box = o.body == Body::None ? std::nullopt : d.physics.box(i);
        float wide = .4f, down = 0;
        if (box) {
            wide = 0;
            for (auto& a : box->axes)
                wide = std::max(wide, std::hypot(a.x, a.z)), down += std::abs(a.y);
        }
        const Vec3 middle = box ? box->center : at;
        all.push_back({away, {middle.x, middle.y - down, middle.z, std::min(wide + .5f, 6.f)}});
    }
    std::ranges::sort(all, {}, [](auto& a) { return a.first; });
    std::vector<std::array<float, 4>> out;
    for (size_t k = 0; k < std::min<size_t>(all.size(), 8); k++)
        out.push_back(all[k].second);
    return out;
}
std::optional<float> Components::water(Vec3 at) const {
    for (size_t i = 0; i < size(); i++)
        if (auto* c = object(i).components.empty() ? nullptr : findComponent(object(i), "Water"))
            if (auto top = waterOver(*c, pose(i), at, data->air.seconds)) {
                for (auto& r : data->air.ripples)
                    *top += r->object == i ? r->at(at.x, at.z) : 0;
                return top;
            }
    std::optional<float> top;
    for (auto& p : data->parts)
        if (!top && !data->hidden.contains(p.object))
            data->run(p, [&](Behaviour& b) { top = b.water(at); });
    return top;
}
std::vector<std::pair<size_t, SoundSource>> soundsOf(const Object& o) {
    std::vector<std::pair<size_t, SoundSource>> out;
    if (!o.sound.file.empty())
        out.emplace_back(0, o.sound);
    for (size_t k = 0; k < o.components.size(); k++)
        if (auto& c = o.components[k]; c.type == "ExtraSound" && !c.file.empty())
            out.emplace_back(k + 1, soundOf(c));
    return out;
}
SoundBus busOf(const Object& o, const SoundSource& s) {
    if (s.bus > 0)
        return SoundBus(std::min(s.bus, int(SoundBus::Count)) - 1);
    if (findComponent(o, "Speech"))
        return SoundBus::Voices;
    return !s.loop ? SoundBus::Effects : s.reach <= 0 ? SoundBus::Music : SoundBus::Surroundings;
}
std::vector<Sprites> Components::pictures(std::span<const Matrix> poses, const Camera& camera, float aspect) const {
    return sprites(data->level, poses, camera, aspect, data->hidden);
}
static const std::vector<float>& beamOf(const std::string& file) { // Kept until the program ends. A file with a fault says so once.
    static std::mutex lock;
    static std::map<std::string, std::vector<float>> all;
    std::scoped_lock hold(lock);
    auto [it, fresh] = all.try_emplace(file);
    if (fresh)
        try {
            it->second = loadBeam(file);
        } catch (const std::exception& e) {
            warn("components", "The light of a Lamp: {}", e.what());
        }
    return it->second;
}
static std::vector<std::pair<size_t, Light>> lampsOf(const Level& level, std::span<const Matrix> poses, const std::set<size_t>& hidden) { // With their objects.
    std::vector<std::pair<size_t, Light>> out;
    std::vector<bool> shown(level.objects.size());
    for (size_t i = 0; i < level.objects.size(); i++) {
        auto& o = level.objects[i];
        shown[i] = o.visible && !hidden.contains(i) && (o.parent < 0 || shown[o.parent]);
        if (!shown[i])
            continue;
        for (auto& c : o.components) {
            if (c.type == "Fire" && valueOf(c, "burning", 0) >= 1) {
                auto& m = poses[i].m;
                const float size = std::max({length(Vec3{m[0], m[1], m[2]}), length(Vec3{m[4], m[5], m[6]}), length(Vec3{m[8], m[9], m[10]})});
                Light l;
                l.type = Light::Type::Point, l.position = {m[12], m[13] + size * .8f, m[14]}, l.color = {1, .45f, .12f};
                l.intensity = 8 * size * valueOf(c, "flicker", 1), l.range = 6 + 4 * size;
                out.push_back({i, l});
            }
            if (c.type != "Lamp")
                continue;
            static const auto& fields = findComponent("Lamp")->fields;
            std::map<std::string, float> v;
            for (auto& f : fields)
                v[f.name] = valueOf(c, f.name.c_str(), f.value);
            const Light::Type kinds[] = {Light::Type::Point, Light::Type::Spot, Light::Type::Directional, Light::Type::Area};
            auto& m = poses[i].m;
            Light l;
            l.type = kinds[std::clamp(int(v["kind"]), 0, 3)];
            l.position = {m[12], m[13], m[14]}, l.direction = unit(Vec3{m[8], m[9], m[10]});
            l.color.r = v["red"], l.color.g = v["green"], l.color.b = v["blue"];
            l.intensity = v["intensity"], l.range = v["range"];
            l.outer = std::min(v["angle"] * pi / 360, 1.56f), l.inner = l.outer * (1 - v["soft"]);
            if (l.type == Light::Type::Area) // Its shadows see 140 degrees. Around that it gives little.
                l.wide = unit(Vec3{m[0], m[1], m[2]}) * (v["wide"] / 2), l.high = unit(Vec3{m[4], m[5], m[6]}) * (v["high"] / 2), l.inner = 0, l.outer = 70 * pi / 180;
            l.shadows = v["shadows"] > 0, l.channel = int(v["channel"]);
            if (!c.file.empty() && l.type != Light::Type::Directional && l.type != Light::Type::Area)
                l.beam = beamOf(c.file);
            if (auto lit = c.values.find("lit"); lit != c.values.end()) // It fades: see Lamp.
                l.intensity *= lit->second * lit->second, l.channel = 0;
            out.push_back({i, l});
        }
    }
    return out;
}
std::vector<Light> lamps(const Level& level, std::span<const Matrix> poses, const std::set<size_t>& hidden) {
    std::vector<Light> out;
    for (auto& [object, l] : lampsOf(level, poses, hidden))
        out.push_back(l);
    return out;
}
std::vector<Light> Components::lamps(std::span<const Matrix> poses) const {
    std::vector<Light> out;
    for (auto& [object, l] : lampsOf(data->level, poses, data->hidden)) {
        if (l.channel && !on(l.channel))
            continue;
        if (plane() != Plane::None && l.shadows && l.type != Light::Type::Directional && l.intensity > 0) {
            const float reach = std::clamp(l.range > 0 ? l.range : 10 * std::sqrt(l.intensity * std::max({l.color.r, l.color.g, l.color.b})), 1.f, 200.f);
            for (int k = 0; k < 256; k++) {
                const float turn = (k + .5f) / 256 * 2 * pi - pi;
                auto hit = data->physics.raycast({l.position.x, l.position.y, 0}, {std::cos(turn), std::sin(turn), 0}, reach, 0xffff, object);
                l.stops.push_back(hit ? hit->distance : 1e9f);
            }
        }
        out.push_back(l);
    }
    for (auto& p : data->parts)
        if (!data->hidden.contains(p.object))
            data->run(p, [&](Behaviour& b) {
                if (auto* e = b.effect())
                    e->lights(out);
            });
    for (auto& e : data->effects)
        e.player.lights(out);
    return out;
}
std::vector<std::pair<size_t, Control*>> Components::controls() const {
    std::vector<std::pair<size_t, Control*>> out;
    for (auto& p : data->parts)
        if (p.code && !data->hidden.contains(p.object))
            if (auto* c = p.code->control())
                out.emplace_back(p.object, c);
    std::stable_sort(out.begin(), out.end(), [](auto& a, auto& b) { return a.first < b.first; });
    size_t next = data->level.objects.size();
    for (auto& p : data->parts)
        if (p.code && !data->hidden.contains(p.object))
            for (auto* c : p.code->screen())
                out.emplace_back(next++, c);
    const bool menu = std::ranges::any_of(out, [](auto& o) { return o.second->kind == Control::Kind::Canvas && o.second->of("menu") > 0 && o.second->shown(); });
    for (auto& c : data->hintParts)
        if (!menu) // The keys do nothing behind it.
            out.emplace_back(next++, &c);
    data->showMarks();
    for (auto& c : data->markParts)
        out.emplace_back(next++, &c);
    for (auto& [object, c] : out) // A Slider and an Entry have a name there, which nobody sees.
        c->said = data->words && c->kind != Control::Kind::Slider && c->kind != Control::Kind::Entry ? say(c->settings.text) : std::string{};
    return out;
}
void Components::hold(size_t object, std::vector<Matrix> nodes, float part) {
    auto& motion = data->motions[object];
    motion.nodes = std::move(nodes), motion.held = part;
}
std::vector<std::string> Components::clips(size_t object) const {
    std::vector<std::string> out;
    for (auto& c : data->rig(object).clips)
        out.push_back(c.name);
    return out;
}
void Components::animate(size_t object, const std::string& clip, float fade, float speed, bool loop, const std::vector<Motion::Also>& also) {
    if (!std::isfinite(speed) || !std::isfinite(fade))
        throw std::invalid_argument("Invalid speed or fade of the clip " + clip);
    clipLength(object, clip); // Throws for an unknown clip.
    for (auto& a : also)
        if (clipLength(object, a.clip); !std::isfinite(a.part))
            throw std::invalid_argument("Invalid part of the clip " + a.clip);
    const Motion::Layer layer{clip, speed, fade, loop, 0, 1, also};
    if (data->told)
        if (auto it = data->motions.find(object); it == data->motions.end() || it->second.layers.empty() || it->second.layers.back().clip != clip)
            data->told->push_back({Happening::Clip, object, data->sender.value_or(size_t(-1)), 1, clip});
    if (auto it = data->covered.find(object); it != data->covered.end())
        it->second = layer;
    else
        data->play(object, layer);
}
std::vector<std::string> Components::bones(size_t object) const {
    std::vector<std::string> out;
    for (auto& name : data->rig(object).names)
        if (!name.empty())
            out.push_back(name);
    return out;
}
void Components::cover(size_t object, const std::string& clip, float fade, float speed, bool loop, const std::string& bone) {
    if (!std::isfinite(speed) || !std::isfinite(fade))
        throw std::invalid_argument("Invalid speed or fade of the clip " + clip);
    clipLength(object, clip); // Throws for an unknown clip.
    if (bone.empty())
        data->asked[object] = {clip, speed, fade, loop};
    else
        data->askedParts[{object, bone}] = {clip, speed, fade, loop, 0, 0};
}
Motion& Components::limbs(size_t object) { return data->motions[object]; }
float Components::impact() const { return data->impact; }
void Components::shape(size_t object, const std::string& name, float value, float weight) {
    if (!std::isfinite(value) || !std::isfinite(weight) || !data->rig(object).has(name))
        throw std::invalid_argument(data->level.objects.at(object).name + " has no shape " + name);
    data->motions[object].shapes[name] = {value, std::clamp(weight, 0.f, 1.f)};
}
float Components::clipLength(size_t object, const std::string& clip) const {
    if (auto* found = data->rig(object).find(clip))
        return found->length;
    throw std::invalid_argument(data->level.objects.at(object).name + " has no clip " + clip);
}
std::optional<Camera> Components::view(const Character* walker, float yaw, float pitch, float fov, float aspect) const {
    data->aspect = aspect;
    if (plane() == Plane::None && !(data->film && data->film->camera))
        if (auto from = eye())
            return data->camera = data->blend(from);
    return data->camera = data->blend(data->view(walker, yaw, pitch, fov / data->zoom, aspect));
}
std::optional<Camera> Components::Data::blend(std::optional<Camera> to) const {
    if (!to || since >= over || film || to->ortho > 0)
        return to;
    const float t = since / over, k = t * t * (3 - 2 * t), far_ = length(to->target - to->eye);
    const Vec3 look = unit(unit(from.target - from.eye) * (1 - k) + unit(to->target - to->eye) * k, unit(to->target - to->eye));
    to->eye = from.eye + (to->eye - from.eye) * k, to->target = to->eye + look * far_;
    to->up = unit(from.up * (1 - k) + to->up * k, {0, 1, 0}), to->fov = mix(from.fov, to->fov, k);
    return to;
}
std::optional<size_t> Components::lens() const {
    std::optional<size_t> best;
    int channel = 0;
    for (size_t i = 0; i < data->level.objects.size(); i++)
        if (auto* c = findComponent(data->level.objects[i], "Camera"); c && !data->hidden.contains(i)) {
            const int at = int(valueOf(*c, "channel", 0));
            if (valueOf(*c, "on", 1) > 0 && (!at || on(at)) && (!best || (at && !channel)))
                best = i, channel = at;
        }
    return best;
}
std::optional<Camera> Components::eye() const {
    const auto best = lens();
    if (!best)
        return {};
    const auto& lens = *findComponent(data->level.objects[*best], "Camera");
    const float angle = valueOf(lens, "angle", 58), tall = valueOf(lens, "flat", 0);
    const auto m = pose(*best);
    const Vec3 right = unit(Vec3{m.m[0], m.m[1], m.m[2]}), up = unit(Vec3{m.m[4], m.m[5], m.m[6]});
    const float t = data->air.seconds * 40;
    Camera out;
    out.eye = Vec3{m.m[12], m.m[13], m.m[14]} + (right * std::sin(t) + up * std::sin(t * 1.37f + 1)) * data->shake;
    out.target = out.eye + unit(Vec3{m.m[8], m.m[9], m.m[10]}), out.up = up;
    out.fov = std::clamp(angle / data->zoom, 1.f, 150.f), out.nearPlane = .05f, out.farPlane = std::clamp(valueOf(lens, "far", 1800), 10.f, 30000.f);
    if (tall > 0) { // Without perspective, all rays go one way, so the sky is one color.
        const auto part = [](float v) { return uint32_t(std::lround(std::clamp(v, 0.f, 1.f) * 255)); };
        const Color sky = data->level.horizon;
        // The sizes for the detail, and the ear, are those at the target: what it follows, or what is in the middle.
        const auto all = lens.text.empty() || lens.text == "player" ? std::vector<size_t>{} : find(lens.text);
        const auto of = !all.empty() ? std::optional(all.front()) : lens.text == "player" && data->follow ? std::optional(data->follow->object) : std::nullopt;
        const Vec3 ahead = out.target - out.eye;
        const auto hit = of ? std::nullopt : data->physics.raycast(out.eye, ahead, 1000);
        out.target = out.eye + ahead * std::max(1.f, of ? dot(position(*of) - out.eye, ahead) : hit ? hit->distance : 100);
        out.ortho = tall / data->zoom, out.clear = part(sky.r) << 24 | part(sky.g) << 16 | part(sky.b) << 8 | 255;
    }
    return out;
}
float sightOf(const Level& level) {
    float far_ = 1800;
    for (auto& o : level.objects)
        if (auto* c = o.components.empty() ? nullptr : findComponent(o, "Camera"))
            far_ = std::max(far_, valueOf(*c, "far", 1800));
    return std::min(far_, 30000.f);
}
std::optional<Camera> Components::Data::view(const Character* walker, float yaw, float pitch, float fov, float aspect) const {
    auto& d = *this;
    if (d.film && d.film->camera)
        return d.film->camera;
    const float t = d.air.seconds * 40;
    const Vec3 shaken = Vec3{std::sin(t), std::sin(t * 1.37f + 1), 0} * d.shake;
    if (d.course) { // From behind and above, along the course.
        const auto p = d.physics.pose(d.course->player).position;
        Camera out;
        out.fov = 57, out.eye = Vec3{p.x * .65f, 5.35f, p.z - 8.25f} + shaken, out.target = Vec3{p.x * .72f, .55f, p.z + 4.2f} + shaken;
        return out;
    }
    if (d.level.plane != Plane::None) {
        const auto view = d.flat.value_or(FlatView{});
        Camera out;
        out.target = (d.flat || !walker ? view : FlatView{walker->feet()}).centre(aspect) + shaken;
        out.eye = out.target - Vec3{0, 0, 200}, out.farPlane = 400, out.ortho = view.size;
        view.paint(out);
        return out;
    }
    if (!walker)
        return {};
    auto look = heading(yaw) * std::cos(pitch) + Vec3{0, std::sin(pitch), 0};
    Camera out;
    out.eye = walker->feet() + Vec3{0, std::max(.4f, (d.follow ? d.follow->height : 1.6f) - 1.75f + walker->height()), 0};
    out.target = out.eye + look, out.fov = fov, out.nearPlane = .05f, out.farPlane = d.sight;
    if (const float back = d.ride && d.ride->distance > 0 ? d.ride->distance : d.follow ? d.follow->distance : 0; back > 0) {
        auto wall = d.physics.raycast(out.eye, look * -1.f, back + .25f, 0xffff, d.ride ? d.ride->object : SIZE_MAX);
        out.eye = out.eye - look * (wall ? std::max(.1f, wall->distance - .25f) : back);
    }
    const Vec3 moved = Vec3{std::cos(yaw), 0, -std::sin(yaw)} * shaken.x + Vec3{0, shaken.y, 0};
    out.eye = out.eye + moved, out.target = out.target + moved;
    return out;
}
const std::optional<Sequence::Frame>& Components::film() const { return data->film; }
void Components::film(std::optional<Sequence::Frame> frame, std::set<size_t> actors) {
    if (frame && frame->line && data->words)
        data->said = *frame->line, data->said.speaker = say(data->said.speaker), data->said.text = say(data->said.text), frame->line = &data->said;
    data->film = std::move(frame), data->actors = std::move(actors);
}
bool Components::acts(size_t object) const { return data->actors.contains(object); }
void Components::skip() { data->skip = true; }
bool Components::skipped() const { return data->skip; }
void Components::follow(size_t object, float distance, float height, bool looks) { data->follow = {object, distance, height, looks}; }
bool Components::looks(size_t object) const { return data->follow && data->follow->object == object && data->follow->looks; }
void Components::set(size_t object, const std::string& type, const std::string& field, float value, size_t slot) {
    auto& all = data->level.objects.at(object).components;
    for (auto& c : all)
        if (c.type == type && (slot == SIZE_MAX || slot == size_t(&c - all.data())))
            return void(c.values[field] = value);
    throw std::invalid_argument(data->level.objects[object].name + " has no " + type);
}
Plane Components::plane() const { return data->level.plane; }
// The method follows the sampled velocities of DetourCrowd (github.com/recastnavigation, zlib license). The code is our own.
std::optional<Vec3> Components::steer(size_t self, Vec3 want, Vec3 goal, const std::function<bool(Vec3)>& open) {
    auto& d = *data;
    if (plane() == Plane::Side) // Nobody can go around there.
        return want;
    const Vec3 up = plane() == Plane::Above ? Vec3{0, 0, 1} : Vec3{0, 1, 0};
    const auto at = position(self);
    const auto& o = object(self);
    float radius = .4f;
    if (auto box = d.physics.box(self))
        radius = std::min(length(box->axes[0]), length(box->axes[plane() == Plane::Above ? 1 : 2]));
    else if (o.model.starts_with("@"))
        radius = std::min(o.transform.scale.x, plane() == Plane::Above ? o.transform.scale.y : o.transform.scale.z) / 2;
    const auto known = d.walkers.find(self);
    const Vec3 before = known == d.walkers.end() ? Vec3{} : known->second.velocity;
    const auto across = [&](Vec3 p) { return plane() == Plane::Above ? p.y : p.z; };
    if (d.crowd.step != d.steps) {
        d.crowd = {.step = d.steps};
        for (auto& [i, w] : d.walkers) {
            const auto place = w.step + 1 < d.steps ? position(i) : w.at;
            d.crowd.put(i, place.x, across(place), w.radius, length(w.velocity));
        }
    }
    if (known == d.walkers.end())
        d.crowd.put(self, at.x, across(at), radius, 0);
    d.crowd.radius = std::max(d.crowd.radius, radius);
    d.walkers[self] = {at, {}, goal, radius, true, d.steps};
    const float speed = length(want);
    if (speed < .01f)
        return want;
    constexpr float ahead = 1.5f; // Seconds.
    struct Near {
        Vec3 way, velocity; // way: from this one to the other.
        float gap, both;
        bool rests, first; // first: it stands before this one at the same goal.
    };
    std::vector<Near> near;
    std::vector<size_t> others;
    const float reach = radius + d.crowd.radius + (speed + d.crowd.speed) * ahead + 1; // 1: what they walked since the grid was made.
    const auto cell = [&](float v) { return d.crowd.along(v); };
    if (const float side = 2 * reach / d.crowd.cell + 1; side * side > float(d.walkers.size())) {
        for (auto& [i, w] : d.walkers)
            others.push_back(i);
    } else {
        for (int x = cell(at.x - reach); x <= cell(at.x + reach); x++)
            for (int y = cell(across(at) - reach); y <= cell(across(at) + reach); y++)
                if (auto it = d.crowd.cells.find(d.crowd.key(x, y)); it != d.crowd.cells.end())
                    others.insert(others.end(), it->second.begin(), it->second.end());
        std::sort(others.begin(), others.end()); // The same order each time.
    }
    for (auto i : others) {
        const auto found = d.walkers.find(i);
        if (i == self || found == d.walkers.end() || d.hidden.contains(i))
            continue;
        auto& w = found->second;
        const bool old = w.step + 1 < d.steps, still = w.rests || old;
        const auto place = old ? position(i) : w.at, way = ground(place - at);
        const auto velocity = still ? Vec3{} : w.velocity;
        const float far = length(way), gap = far - radius - w.radius;
        if (gap > (speed + length(velocity)) * ahead || std::abs(dot(place - at, up)) > 1.5f)
            continue;
        const bool first = still && gap < .3f && length(ground(w.goal - goal)) < .5f && length(ground(place - goal)) < length(ground(at - goal)) - .01f;
        near.push_back({far > .001f ? way : ground(heading(float(self))) * .001f, velocity, gap, radius + w.radius, still, first});
    }
    // The player stands still for them: they do all of the way around. Not for those that want to be with the player.
    if (auto* walker = d.walker) {
        const auto place = middle(), way = ground(place - at);
        const float gap = length(way) - radius - .35f;
        if (gap < speed * ahead && std::abs(dot(place - at, up)) < 1.5f && length(ground(place - goal)) > radius + .35f + 1)
            near.push_back({length(way) > .001f ? way : ground(heading(float(self))) * .001f, {}, gap, radius + .35f, true, false});
    }
    if (near.size() > 8) // The others are behind these.
        std::nth_element(near.begin(), near.begin() + 8, near.end(), [](auto& a, auto& b) { return a.gap < b.gap; }), near.resize(8);
    Vec3 best = want;
    if (!near.empty()) {
        float least = INFINITY;
        const auto look = [&](Vec3 v, float cost) {
            cost += (length(v - want) + .3f * length(v - before)) / speed;
            if (cost >= least)
                return;
            float hit = ahead;
            for (auto& n : near) {
                const auto to = n.rests ? v : v * 2 - before - n.velocity; // The other one does half of it.
                const float a = dot(to, to), b = dot(to, n.way), c = dot(n.way, n.way) - n.both * n.both;
                if (b <= 0 || a < 1e-6f)
                    continue;
                if (c <= 0)
                    hit = 0;
                else if (const float in = b * b - a * c; in > 0)
                    hit = std::min(hit, (b - std::sqrt(in)) / a);
            }
            cost += 4 * (1 - hit / ahead);
            if (cost < least && open(v))
                least = cost, best = v;
        };
        look({}, 1); // Else two groups that meet take much longer.
        for (int k = -8; k <= 8; k++)
            for (float part : {1.f, .5f}) {
                const float turn = float(k) * pi / 9;
                look((want * std::cos(turn) + cross(up, want) * std::sin(turn)) * part, k < 0 ? .1f : 0); // Two that meet go to the same side.
            }
        if (dot(best, want) < .4f * speed * speed && std::any_of(near.begin(), near.end(), [](auto& n) { return n.first; })) {
            if (std::none_of(near.begin(), near.end(), [](auto& n) { return n.gap < -.05f; }))
                return std::nullopt;
            best = {};
        }
        for (auto& n : near) // Already in each other.
            if (n.gap < 0)
                if (const auto out = best - unit(n.way) * std::min(-n.gap * 10, 1.5f * speed) * (n.rests ? 1.f : .5f); open(out))
                    best = out;
    }
    auto& me = d.walkers[self];
    me.velocity = best, me.rests = false;
    d.crowd.speed = std::max(d.crowd.speed, length(best));
    return best;
}
Vec3 Components::ground(Vec3 way) const {
    const auto kind = plane();
    return {way.x, kind == Plane::Above ? way.y : 0, kind == Plane::None ? way.z : 0};
}
void Components::look(const FlatView& view) { data->flat = view; }
const FlatView& Components::look() const {
    static const FlatView none;
    return data->flat ? *data->flat : none;
}
const std::vector<Components::Second>& Components::others() const { return data->others; }
void Components::other(const Second& who) {
    auto at = std::ranges::lower_bound(data->others, who.number, {}, &Second::number);
    at != data->others.end() && at->number == who.number ? void(*at = who) : void(data->others.insert(at, who));
}
std::vector<Vec3> Components::players() const { return data->players; }
Camera Components::eyeOf(const Second& who, float yaw, float pitch) const {
    Camera eye;
    const auto look = heading(yaw) * std::cos(pitch) + Vec3{0, std::sin(pitch), 0};
    eye.target = who.neck + look, eye.nearPlane = .05f, eye.fov = 70;
    const auto wall = data->physics.raycast(who.neck, look * -1.f, who.distance + .25f);
    eye.eye = who.neck - look * (wall ? std::max(.1f, wall->distance - .25f) : who.distance);
    return eye;
}
void Components::apart(bool on) { data->apart = on; }
bool Components::splits() const { return !data->apart && !data->others.empty() && data->others[0].split < 2 && plane() == Plane::None && !(data->film && data->film->camera) && !eye(); }
void Components::partners(const Partners& input) { data->partners = input; }
const Partner& Components::partner(size_t number) const { return data->partners.at(number); }
Components::Moved Components::moved(size_t number) { return std::exchange(data->moved.at(number), {}); }
float Components::nearest(Vec3 at) const {
    float out = walker() ? length(middle() - at) : 1e9f;
    for (auto& o : data->others)
        out = std::min(out, length(o.middle - at));
    return out;
}
const Level& Components::level() const { return data->level; }
const Character* Components::walker() const { return data->walker; }
const Character* Components::walkerOf(size_t object) const { return data->follow && data->follow->object == object ? data->walker : nullptr; }
std::vector<Physics::Contact> Components::contacts() { return std::exchange(data->contacts, {}); }
size_t Components::running() const {
    return size_t(std::count_if(data->parts.begin(), data->parts.end(), [](auto& p) { return bool(p.code); }));
}
const std::set<size_t>& Components::hidden() const { return data->hidden; }
const Object& Components::object(size_t index) const { return data->level.objects.at(index); }
Vec3 Components::position(size_t index) const {
    if (object(index).body == Body::Dynamic)
        return data->physics.position(index);
    auto m = pose(index);
    return {m.m[12], m.m[13], m.m[14]};
}
bool Components::inside(size_t object, Vec3 at) const {
    const auto m = pose(object);
    const Vec3 to = at - Vec3{m.m[12], m.m[13], m.m[14]};
    for (int k : {0, 4, 8}) {
        const Vec3 axis{m.m[k], m.m[k + 1], m.m[k + 2]};
        if (std::abs(dot(to, axis)) > dot(axis, axis) / 2)
            return false;
    }
    return true;
}
Matrix Components::pose(size_t index) const {
    auto& o = object(index);
    if (o.body == Body::Dynamic) {
        auto body = data->physics.pose(index);
        return engine::pose(body.position, {body.rotation[0], body.rotation[1], body.rotation[2], body.rotation[3]});
    }
    Matrix m = o.transform.matrix();
    for (int p = o.parent; p >= 0; p = data->level.objects[p].parent) {
        auto& top = data->level.objects[p];
        Matrix own = m, above = top.transform.matrix();
        if (top.body == Body::Dynamic) { // The body moves it.
            Transform size;
            size.scale = top.transform.scale;
            bx::mtxMul(above.m, size.matrix().m, pose(size_t(p)).m);
        }
        bx::mtxMul(m.m, own.m, above.m);
    }
    return m;
}
const std::shared_ptr<Navigation>& Components::navigation() const { return data->walks; }
const std::shared_ptr<Minds>& Components::minds() const { return data->minds; }
size_t Components::size() const { return data->level.objects.size(); }
std::optional<Matrix> Components::placeOf(const std::string& name) const {
    if (name == "Player") {
        const auto feet = data->walker ? std::optional(data->walker->feet()) : data->feet;
        return feet ? std::optional(engine::pose(*feet, Quat::axis({0, 1, 0}, yawOf(data->aim)))) : std::nullopt;
    }
    const auto all = find(name);
    return all.empty() ? std::nullopt : std::optional(pose(all[0]));
}
std::vector<size_t> Components::find(const std::string& name) const {
    std::vector<size_t> out;
    for (size_t i = 0; i < data->level.objects.size(); i++)
        if (data->level.objects[i].name == name)
            out.push_back(i);
    return out;
}
Physics& Components::physics() { return data->physics; }
void Components::move(size_t index, Vec3 position, Vec3 rotation) {
    auto& o = data->level.objects.at(index);
    if (o.body == Body::Dynamic)
        throw std::invalid_argument("Physics moves a dynamic body");
    if (o.body == Body::Fixed && !data->physics.canMove(index)) // Physics made it for good.
        throw std::invalid_argument(o.name + " is static and has no component, so it cannot move");
    if (!std::isfinite(length(position)) || !std::isfinite(length(rotation)))
        throw std::invalid_argument("Invalid position");
    o.transform.position = position, o.transform.rotation = rotation;
    data->moving.insert(index);
}
void Components::resize(size_t index, Vec3 s) {
    auto& o = data->level.objects.at(index);
    if (o.body == Body::Dynamic)
        throw std::invalid_argument("Physics moves a dynamic body");
    if (!std::isfinite(length(s)) || std::min({s.x, s.y, s.z}) <= 0)
        throw std::invalid_argument("Invalid scale");
    if (o.body != Body::None && s != o.transform.scale)
        data->physics.resize(index, s);
    o.transform.scale = s;
    data->moving.insert(index);
}
void Components::show(size_t index, bool on) {
    auto& objects = data->level.objects;
    if (objects.at(index).body != Body::None)
        data->physics.enable(index, on);
    if (on ? data->off.erase(index) > 0 : data->off.insert(index).second)
        data->tell(Happening::Shown, index, on);
    data->findHidden();
}
void Components::send(int channel, bool on) {
    if (channel < 1)
        throw std::invalid_argument("Use channel 1 or higher");
    const int now = data->channels[channel] += on ? 1 : -1;
    if (now == (on ? 1 : 0))
        data->tell(Happening::Channel, size_t(-1), float(on ? channel : -channel));
    if (data->sender)
        data->sent[*data->sender][channel] += on ? 1 : -1;
}
std::set<int> Components::channels() const {
    std::set<int> out;
    for (auto [channel, count] : data->channels)
        if (count > 0)
            out.insert(channel);
    return out;
}
void Components::tell(std::vector<Happening>* to) { data->told = to; }
bool Components::on(int channel) const {
    auto it = data->channels.find(channel);
    return it != data->channels.end() && it->second > 0;
}
} // namespace engine
