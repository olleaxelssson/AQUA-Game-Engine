#include <engine/component.hpp>
#include <engine/math.hpp>
using namespace engine;
namespace {
struct Code : Behaviour {
    float radius, speed;
    int count, channel;
    Color color;
    float time = 0, part = 0;
    Particles dots;
    explicit Code(const Component& c)
        : radius(c.values.at("radius")), speed(c.values.at("speed")), count(int(c.values.at("count"))), channel(int(c.values.at("channel"))), color{c.values.at("red"), c.values.at("green"), c.values.at("blue")} {}
    bool on() const { return !channel || world->on(channel); }
    void update(float dt) override {
        time += dt, part = std::clamp(part + (on() ? dt : -dt) * 1.5f, 0.f, 1.f);
        dots.glow = 3.5f, dots.all.clear();
        if (part <= 0)
            return;
        const auto m = world->pose(self);
        const auto right = unit(Vec3{m.m[0], m.m[1], m.m[2]}), up = unit(Vec3{m.m[4], m.m[5], m.m[6]});
        for (int i = 0; i < count; i++) {
            const float own = std::fmod(float(i) * .618f, 1.f), in = std::fmod(time * .35f + own, 1.f), far = radius * part * (1 - in * in * .95f), a = float(i) * 2.4f + time * speed * pi / 180 * (1 + in);
            dots.all.push_back({world->position(self) + right * (std::cos(a) * far) + up * (std::sin(a) * far), {}, color, std::sin(in * pi) * part, .1f * (1 - in * .5f), 0});
        }
    }
    const Particles* particles() override { return &dots; }
};
Script script({"PortalSwirlComponent",
               "Lights turn in a ring and are drawn into the middle: a portal, a magic door or a black hole",
               {{"radius", 1.2f, .1f, 100, false, "Meters"},
                {"speed", 200, -10000, 10000, false, "Degrees per second"},
                {"count", 120, 1, 2000, true, "How many lights"},
                {"red", .45f, 0, 1, false, "Color"},
                {"green", .5f, 0, 1, false, "Color"},
                {"blue", 1, 0, 1, false, "Color"},
                {"channel", 0, 0, 64, true, "Only while this channel is on. 0: always"}},
               ComponentType::Needs::Nothing,
               makeBehaviour<Code>});
}
