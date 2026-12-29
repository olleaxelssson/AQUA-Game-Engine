// The components Fire, Storm and Rewind.
#include "internal.hpp"
#include <deque>
#include <engine/component.hpp>
#include <engine/flat.hpp>
#include <engine/math.hpp>
#include <random>
namespace engine {
namespace {
float halfOf(const Matrix& m) { // The longest half side of its box.
    return std::max({length(Vec3{m.m[0], m.m[1], m.m[2]}), length(Vec3{m.m[4], m.m[5], m.m[6]}), length(Vec3{m.m[8], m.m[9], m.m[10]})}) / 2;
}
struct Fire : Behaviour {
    float seconds, spread, warm, harm, age = 0, next = 0, wide = 0, deep = 0;
    int channel, tell;
    bool gone, told = false, over = false;
    Emitter flames{flame(1, 1)};
    std::minstd_rand random;
    explicit Fire(const Component& c)
        : seconds(c.values.at("seconds")), spread(c.values.at("spread")), warm(c.values.at("warm")), harm(c.values.at("harm")), channel(int(c.values.at("channel"))), tell(int(c.values.at("tell"))), gone(c.values.at("gone") > 0) {}
    static Component flame(float size, float height) {
        Component c{"Particles"};
        for (auto& f : findComponent("Particles")->fields)
            c.values[f.name] = f.value;
        for (auto [name, value] : std::initializer_list<std::pair<const char*, float>>{{"rate", 70}, {"life", .9f}, {"speed", height}, {"cone", 8}, {"radius", size * .8f}, {"gravity", -1.5f}, {"size", size * .75f + .1f}, {"grow", .25f}, {"turn", 60}, {"red", 1}, {"green", .55f}, {"blue", .15f}, {"opacity", .8f}, {"end_red", .9f}, {"end_green", .12f}, {"end_blue", .02f}, {"glow", 3}, {"most", 200}})
            c.values[name] = value;
        return c;
    }
    float burning() const { return valueOf(world->object(self).components[slot], "burning", 0); }
    void start() override {
        const auto m = world->pose(self);
        wide = halfOf(m), deep = length(Vec3{m.m[4], m.m[5], m.m[6]}) / 4;
        flames = Emitter(flame(wide, .8f + wide), unsigned(self));
        random.seed(unsigned(self) + 1);
        over = false;
    }
    void burn(float part) { world->set(self, "Fire", "burning", std::clamp(part, 0.f, 1.f), slot); }
    void report(bool on) {
        if (tell && on != told)
            world->send(tell, told = on);
    }
    void update(float dt) override {
        const Vec3 at = world->position(self);
        if (over) { // Black, and cold.
            world->tint(self, {{.02f, .02f, .02f}, .9f});
            return void(flames.step(dt, world->pose(self), false));
        }
        float part = channel && world->on(channel) ? 1.f : burning();
        const float rain = world->air().lastRain;
        if (part > 0 && rain > 0 && !world->physics().raycast(at + Vec3{0, wide + .05f, 0}, {0, 1, 0}, 100, 0xffff, self))
            part -= dt * rain / 5;
        else if (part < 1)
            part = std::max(0.f, part - dt / 60); // What did not catch fire gets cold.
        const bool on = part >= 1 || (age > 0 && part > 0); // Rain has to put it all the way out.
        burn(part), report(on);
        auto top = world->pose(self);
        top.m[13] += deep; // Most of them would not show inside it.
        flames.step(dt, top, on);
        if (!on)
            return void(age = 0);
        age += dt;
        world->set(self, "Fire", "flicker", .75f + .25f * std::sin(age * 13 + float(self)) * std::sin(age * 7.3f), slot);
        if (seconds > 0)
            world->tint(self, {{.02f, .02f, .02f}, .9f * std::min(1.f, age / seconds), .15f});
        if ((next -= dt) <= 0) {
            next = .5f;
            for (auto [i, far0] : world->around(at, wide + spread)) {
                if (i == self)
                    continue;
                if (auto* other = findComponent(world->object(i), "Fire"))
                    world->set(i, "Fire", "burning", std::min(1.f, valueOf(*other, "burning", 0) + .5f / std::max(warm, .5f)));
                else if (harm > 0 && far0 < wide + .3f)
                    world->hurt(i, harm * .5f, at);
            }
            if (harm > 0 && world->walker() && length(world->middle() - at) < wide + .8f)
                world->hurt(player, harm * .5f, at);
        }
        if (seconds > 0 && age >= seconds) {
            over = true, burn(0), report(false);
            if (gone)
                world->discard(self);
        }
    }
    const Particles* particles() override { return &flames.particles(); }
    std::vector<float> save() const override { return {burning(), age, float(over)}; }
    void load(const std::vector<float>& v) override { age = v.at(1), over = v.at(2) > 0, burn(v[0]); }
};
struct Storm : Behaviour {
    float every, reach, harm, bright, wait = 0, since = 100; // wait: in times of every.
    int channel;
    std::vector<std::pair<float, float>> thunder; // Seconds until one hears it, and how loud.
    Particles bolt{.glow = 6, .stretch = 1};
    explicit Storm(const Component& c) : every(c.values.at("every")), reach(c.values.at("reach")), harm(c.values.at("harm")), bright(c.values.at("bright")), channel(int(c.values.at("channel"))) {}
    void start() override {
        if (world->plane() != Plane::None)
            throw std::runtime_error("It is for 3D levels");
        wait = any(.3f, 1);
    }
    void strike() {
        const bool there = world->walker();
        const Vec3 ear = there ? world->middle() : world->position(self);
        const float turn = any(0, 2 * pi), far0 = reach * std::sqrt(any(0, 1));
        Vec3 to = ear + Vec3{std::cos(turn) * far0, 0, std::sin(turn) * far0};
        const auto hit = world->physics().raycast(to + Vec3{0, 200, 0}, {0, -1, 0}, 400);
        if (hit)
            to = hit->point;
        bolt.all.clear();
        const Vec3 from = to + Vec3{any(-25, 25), 120, any(-25, 25)};
        constexpr int bends = 24;
        Vec3 last = from;
        for (int i = 1; i <= bends; i++) {
            const float t = float(i) / bends, off = i == bends ? 0 : 3.5f;
            const Vec3 next = mix(from, to, t) + Vec3{any(-off, off), 0, any(-off, off)};
            for (int k = 0; k < 4; k++) // Short pieces, which look like one line.
                bolt.all.push_back({mix(last, next, (float(k) + .5f) / 4), (next - last) * .25f, {.75f, .85f, 1}, 1, .35f, 0});
            last = next;
        }
        since = 0;
        const float away0 = length(to - ear);
        thunder.push_back({away0 / 343, 1 / (1 + away0 / 80)});
        if (harm <= 0)
            return;
        if (hit)
            for (auto [i, near0] : world->around(to, 2.5f))
                if (findComponent(world->object(i), "Fire"))
                    world->set(i, "Fire", "burning", 1);
                else
                    world->hurt(i, harm, from);
        if (there && away0 < 2.5f)
            world->hurt(player, harm, from);
    }
    void update(float dt) override {
        since += dt;
        every = valueOf(*findComponent(world->object(self), "Storm"), "every", every); // Climate changes it.
        if (every > 0 && (!channel || world->on(channel)) && (wait -= dt / every) <= 0)
            strike(), wait = any(.4f, 1.6f);
        world->air().flash += bright * (since < .08f ? 1.f : since < .14f ? .15f : since < .22f ? .8f : std::exp(-(since - .22f) * 9) * .8f);
        for (auto& t : thunder)
            if ((t.first -= dt) <= 0 && !world->object(self).sound.file.empty())
                world->play(self, t.second);
        std::erase_if(thunder, [](auto& t) { return t.first <= 0; });
    }
    const Particles* particles() override { return since < .3f ? &bolt : nullptr; }
};
struct Rewind : Behaviour {
    struct Moment {
        std::vector<std::pair<size_t, Physics::Pose>> bodies;
        std::optional<Vec3> feet;
        Components::Change change; // From the moment before.
    };
    std::deque<Moment> past;
    size_t most;
    int speed, channel, key, tell;
    bool back = false, all;
    explicit Rewind(const Component& c) : most(size_t(c.values.at("seconds") * 60)), speed(int(c.values.at("speed"))), channel(int(c.values.at("channel"))), key(int(c.values.at("key"))), tell(int(c.values.at("tell"))), all(c.values.at("all") > 0) {}
    void update(float) override {
        const bool wanted = (channel && world->on(channel)) || (key && world->held(Act(key - 1)));
        const bool now = wanted && !past.empty();
        if (tell && now != back)
            world->send(tell, now);
        back = now;
        if (!wanted) {
            auto& moment = past.emplace_back();
            for (size_t i = 0; i < world->size(); i++)
                if (world->object(i).body == Body::Dynamic)
                    moment.bodies.push_back({i, world->physics().pose(i)});
            if (auto* person = world->walker())
                moment.feet = person->feet();
            if (all)
                moment.change = world->remember();
            if (past.size() > most)
                world->forget(past.front().change), past.pop_front();
            return;
        }
        if (past.empty())
            return;
        if (all) {
            world->undo(world->remember(), channel); // What the others did since.
            for (size_t i = 0; i < world->size(); i++)
                if (auto& o = world->object(i); !o.components.empty() && !findComponent(o, "SecondPlayer") && !(channel && world->sends(i, channel))) // Who turns it on can turn it off.
                    world->pace(i, 0);
        }
        for (int i = 0; i < speed && past.size() > 1; i++) // The first one stays: time stands still there.
            world->undo(past.back().change, channel), past.pop_back();
        const auto& moment = past.back();
        for (auto& [i, pose] : moment.bodies)
            if (world->lived(i, all ? moment.change : Components::Change{.born = SIZE_MAX}) && world->object(i).body == Body::Dynamic)
                world->physics().pose(i, pose);
        if (moment.feet && world->walker())
            world->place(*moment.feet);
    }
};
} // namespace
std::vector<ComponentType> elementTypes() {
    using Needs = ComponentType::Needs;
    return {
        {"Fire",
         "This object can burn: flames, light and harm. The heat goes over to others near it that have Fire, and rain puts it out under the open sky. Burned, it is black",
         {{"burning", 0, 0, 1, false, "How hot it is as play begins. 1: it burns. Other fires, lightning and scripts raise it"},
          {"channel", 0, 0, 64, true, "0: none. Else it burns while this channel is on"},
          {"tell", 0, 0, 64, true, "A channel that is on while it burns, such as for a sound or for smoke"},
          {"seconds", 20, 0, 3600, false, "Until it has burned down. 0: never"},
          {"spread", 1, 0, 50, false, "Meters from it that others get hot"},
          {"warm", 3, .5f, 600, false, "Seconds that another one must be near it to burn too"},
          {"harm", 10, 0, 1000, false, "Damage each second to the player and to objects that touch it"},
          {"gone", 0, 0, 1, true, "It goes away when it has burned down"}},
         Needs::Nothing,
         makeBehaviour<Fire>},
        {"Storm",
         "Lightning around the player. The flash lights the level, and the thunder comes later: the sound of this object, with a reach of 0. What it strikes is hurt, or burns when it has Fire. Use it with Weather",
         {{"every", 8, 0, 1200, false, "Seconds from one to the next, about. 0: none"},
          {"reach", 120, 1, 1000, false, "Meters around the player, or around this object when nobody walks"},
          {"harm", 60, 0, 10000, false, "Damage to what is less than 2.5 m from where it strikes. 0: it does nothing to them"},
          {"bright", 3, 0, 20, false, "Of the flash, next to a sun of 1"},
          {"channel", 0, 0, 64, true, "0: always. Else while this channel is on"}},
         Needs::Nothing,
         makeBehaviour<Storm>},
        {"Rewind",
         "Time goes back: all dynamic bodies, the player, doors, characters, counters and what else a component remembers go the way that they came, while a key is down or a channel is on. Things that were made go away, and things that went away come back. After that they go on from there. Once in a level",
         {{"seconds", 10, .1f, 120, false, "How far back it can go"},
          {"speed", 1, 1, 8, true, "Times as fast as it went"},
          {"key", 5, 0, int(Act::Count), true, "", "None\0Use\0Attack\0Jump\0Dash\0Reload\0Aim\0Crouch\0"},
          {"channel", 0, 0, 64, true, "0: none. Else also while this channel is on"},
          {"tell", 0, 0, 64, true, "A channel that is on while time goes back, such as for a sound"},
          {"all", 1, 0, 1, true, "Off: only bodies and the player go back"}},
         Needs::Nothing,
         makeBehaviour<Rewind>},
    };
}
} // namespace engine
