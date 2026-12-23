#include <engine/component.hpp>
#include <engine/math.hpp>
using namespace engine;
namespace {
struct Code : Behaviour {
    float radius, height, speed, amount, size;
    int channel;
    float owed = 0, time = 0;
    Particles dots;
    std::minstd_rand random{std::random_device{}()};
    explicit Code(const Component& c)
        : radius(c.values.at("radius")), height(c.values.at("height")), speed(c.values.at("speed")), amount(c.values.at("amount")), size(c.values.at("size")), channel(int(c.values.at("channel"))) {}
    float any(float low, float high) {
        return low + (high - low) * float(random() % 10001) / 10000;
    }
    bool on() const { return !channel || world->on(channel); }
    void update(float dt) override {
        time += dt;
        const auto at = world->position(self);
        for (auto& p : dots.all)
            p.position += Vec3{std::sin(time * 3 + p.angle) * .25f, speed, std::cos(time * 2.5f + p.angle) * .25f} * dt;
        std::erase_if(dots.all, [&](auto& p) { return p.position.y > at.y + height; });
        owed = on() ? std::min(owed + amount * dt, 20.f) : 0;
        for (; owed >= 1 && dots.all.size() < 2000; owed--)
            dots.all.push_back({at + Vec3{any(-radius, radius), 0, any(-radius, radius)}, {}, {.8f, .95f, 1}, .45f, size * any(.5f, 1.3f), any(0, 6)});
    }
    const Particles* particles() override { return &dots; }
};
Script script({"BubblesComponent",
               "Bubbles go up and sway: under water, soap or a magic pot",
               {{"radius", .5f, 0, 100, false, "Meters where they begin"},
                {"height", 3, .1f, 200, false, "Meters until they burst"},
                {"speed", .8f, .05f, 20, false, "Meters per second"},
                {"amount", 6, 0, 500, false, "New ones each second"},
                {"size", .12f, .01f, 10, false, "Meters across"},
                {"channel", 0, 0, 64, true, "Only while this channel is on. 0: always"}},
               ComponentType::Needs::Nothing,
               makeBehaviour<Code>});
}
