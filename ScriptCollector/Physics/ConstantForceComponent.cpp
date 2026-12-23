#include <engine/component.hpp>
#include <engine/math.hpp>
using namespace engine;
namespace {
struct Code : Behaviour {
    float x, y, z;
    int channel;
    bool turns;
    explicit Code(const Component& c)
        : x(c.values.at("x")), y(c.values.at("y")), z(c.values.at("z")), channel(int(c.values.at("channel"))), turns(c.values.at("turns") > 0) {}
    bool on() const { return !channel || world->on(channel); }
    void start() override {
        if (world->object(self).body != Body::Dynamic)
            throw std::runtime_error("give the object a Dynamic body");
    }
    void update(float dt) override {
        if (!on())
            return;
        Vec3 push{x, y, z};
        if (turns) {
            const auto q = world->physics().pose(self).rotation;
            push = Quat{q[0], q[1], q[2], q[3]}.rotate(push);
        }
        world->physics().impulse(self, push * (world->object(self).mass * dt));
    }
};
Script script({"ConstantForceComponent",
               "Pushes this dynamic object all the time: a rocket, wind or a current",
               {{"x", 0, -100000, 100000, false, "Meters per second that it gets faster, each second"},
                {"y", 12, -100000, 100000, false, "The same, up. More than 9.81 lifts it"},
                {"z", 0, -100000, 100000, false, "The same"},
                {"turns", 0, 0, 1, true, "The push turns with the object"},
                {"channel", 0, 0, 64, true, "Only while this channel is on. 0: always"}},
               ComponentType::Needs::Solid,
               makeBehaviour<Code>});
}
