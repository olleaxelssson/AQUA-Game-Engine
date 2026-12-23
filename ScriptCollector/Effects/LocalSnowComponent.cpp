#include <engine/component.hpp>
#include <engine/math.hpp>
using namespace engine;
namespace {
struct Code : Behaviour {
    float wide, height, amount, speed;
    int channel;
    float owed = 0, time = 0;
    Particles snow;
    std::minstd_rand random{std::random_device{}()};
    explicit Code(const Component& c)
        : wide(c.values.at("wide")), height(c.values.at("height")), amount(c.values.at("amount")), speed(c.values.at("speed")), channel(int(c.values.at("channel"))) {}
    float any(float low, float high) {
        return low + (high - low) * float(random() % 10001) / 10000;
    }
    bool on() const { return !channel || world->on(channel); }
    void update(float dt) override {
        time += dt;
        for (auto& p : snow.all)
            p.position += Vec3{std::sin(time + p.angle) * .3f, -speed, std::cos(time * .8f + p.angle) * .3f} * dt;
        const auto at = world->position(self);
        std::erase_if(snow.all, [&](auto& p) { return p.position.y < at.y - height / 2; });
        owed = on() ? std::min(owed + amount * dt, 50.f) : 0;
        for (; owed >= 1 && snow.all.size() < 4000; owed--)
            snow.all.push_back({at + Vec3{any(-wide, wide) / 2, height / 2, any(-wide, wide) / 2}, {}, {1, 1, 1}, .9f, any(.03f, .07f), any(0, 6)});
    }
    const Particles* particles() override { return &snow; }
};
Script script({"LocalSnowComponent",
               "Snow that falls only around this object: a snow globe, a mountain top or a cold room",
               {{"wide", 6, .5f, 200, false, "Meters across"},
                {"height", 5, .5f, 200, false, "Meters that it falls"},
                {"amount", 60, 0, 1000, false, "Flakes each second"},
                {"speed", .9f, .05f, 20, false, "Meters per second"},
                {"channel", 0, 0, 64, true, "Only while this channel is on. 0: always"}},
               ComponentType::Needs::Nothing,
               makeBehaviour<Code>});
}
