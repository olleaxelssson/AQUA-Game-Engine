#include <engine/component.hpp>
#include <engine/math.hpp>
using namespace engine;
namespace {
struct Code : Behaviour {
    float x, y, z, distance;
    int channel;
    Vec3 home;
    explicit Code(const Component& c)
        : x(c.values.at("x")), y(c.values.at("y")), z(c.values.at("z")), distance(c.values.at("distance")), channel(int(c.values.at("channel"))) {}
    bool on() const { return !channel || world->on(channel); }
    void start() override { home = world->object(self).transform.position; }
    void update(float dt) override {
        if (!on())
            return;
        auto t = world->object(self).transform;
        t.position += Vec3{x, y, z} * dt;
        if (distance > 0 && length(t.position - home) >= distance)
            t.position = home;
        world->move(self, t.position, t.rotation);
    }
};
Script script({"ConstantVelocityComponent",
               "Goes on and on in one direction: clouds, a car in the background, a star",
               {{"x", 1, -1000, 1000, false, "Meters per second"},
                {"y", 0, -1000, 1000, false, "Meters per second"},
                {"z", 0, -1000, 1000, false, "Meters per second"},
                {"distance", 0, 0, 100000, false, "Meters until it starts again from its place. 0: never"},
                {"channel", 0, 0, 64, true, "Only while this channel is on. 0: always"}},
               ComponentType::Needs::Still,
               makeBehaviour<Code>});
}
