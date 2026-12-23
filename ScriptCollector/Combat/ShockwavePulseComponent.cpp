#include <engine/component.hpp>
#include <engine/math.hpp>
using namespace engine;
namespace {
struct Code : Behaviour {
    float radius, damage, height, speed, every;
    int channel;
    float wait = 0, at = -1;
    bool struck = false;
    std::set<size_t> done;
    Particles ring;
    bool was = false;
    explicit Code(const Component& c)
        : radius(c.values.at("radius")), damage(c.values.at("damage")), height(c.values.at("height")), speed(c.values.at("speed")), every(c.values.at("every")), channel(int(c.values.at("channel"))) {}
    float away() const { return world->walker() ? length(world->middle() - world->position(self)) : 1e9f; }
    void sound() {
        if (!world->object(self).sound.file.empty())
            world->play(self);
    }
    bool went() {
        const bool now = world->on(channel);
        return now != std::exchange(was, now) && now;
    }
    void start() override { wait = every; }
    void update(float dt) override {
        if (went() || (every > 0 && (wait -= dt) <= 0))
            at = 0, wait = every, struck = false, done.clear(), sound();
        ring.all.clear();
        if (at < 0)
            return;
        at += speed * dt;
        const auto middle = world->position(self);
        for (auto& [i, far] : world->around(middle, at))
            if (i != self && done.insert(i).second) {
                world->hurt(i, damage, middle);
                if (auto& o = world->object(i); o.body == Body::Dynamic)
                    world->physics().impulse(i, (unit(flat(world->position(i) - middle)) + Vec3{0, 1, 0}) * (o.mass * 3));
            }
        if (!struck && away() < at && world->walker()->feet().y < middle.y + .6f) {
            struck = true, world->hurt(player, damage, middle);
            if (height > 0)
                world->launch(height);
        }
        ring.glow = 2;
        for (int i = 0; i < 64; i++)
            ring.all.push_back({middle + heading(float(i) * pi / 32) * at, {}, {1, .6f, .25f}, 1 - at / radius, .35f, 0});
        if (at >= radius)
            at = -1;
    }
    const Particles* particles() override { return &ring; }
};
Script script({"ShockwavePulseComponent",
               "Sends out a ring that hurts and throws the player and all near it, again and again or when a channel goes on",
               {{"radius", 5, .1f, 1000, false, "Meters"},
                {"damage", 15, 0, 100000, false, "Health that it takes"},
                {"height", 1, 0, 100, false, "Meters that it throws the player up"},
                {"speed", 8, .1f, 1000, false, "Meters per second of the ring"},
                {"every", 4, 0, 3600, false, "Seconds between two. 0: only by the channel"},
                {"channel", 0, 0, 64, true, "Also when this channel goes on. 0: none"}},
               ComponentType::Needs::Nothing,
               makeBehaviour<Code>});
}
