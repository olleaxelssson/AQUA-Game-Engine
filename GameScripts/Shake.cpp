#include <engine/component.hpp>
#include <engine/math.hpp>
using namespace engine;
namespace {
struct Code : Behaviour {
    float strength, speed, time = 0;
    int channel;
    Vec3 home;
    explicit Code(const Component& c)
        : strength(c.values.at("strength")), speed(c.values.at("speed")), channel(int(c.values.at("channel"))) {}
    void start() override { home = world->object(self).transform.position; }
    void update(float dt) override {
        const bool on = !channel || world->on(channel);
        const float t = (time += dt) * speed * 2 * pi;
        Vec3 off{std::sin(t), std::sin(t * 1.31f + 1), std::sin(t * .83f + 2)}; // Three speeds that do not fit together look like chance.
        world->move(self, home + off * (on ? strength : 0), world->object(self).transform.rotation);
    }
};
Script script({"Shake",
               "Trembles in its place",
               {{"strength", .05, 0, 10, false, "Meters"},
                {"speed", 12, .1, 60, false, "How often each second"},
                {"channel", 0, 0, 64, true, "0: always. Else only while a Switch has this channel on."}},
               ComponentType::Needs::Still,
               makeBehaviour<Code>});
} // namespace
