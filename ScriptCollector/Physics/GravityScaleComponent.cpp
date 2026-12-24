#include <engine/component.hpp>
#include <engine/math.hpp>
using namespace engine;
namespace {
struct Code : Behaviour {
    float times;
    int channel;
    explicit Code(const Component& c) : times(c.values.at("times")), channel(int(c.values.at("channel"))) {}
    bool on() const { return !channel || world->on(channel); }
    void start() override {
        if (world->object(self).body != Body::Dynamic)
            throw std::runtime_error("give the object a Dynamic body");
        if (world->plane() == Plane::Above)
            throw std::runtime_error("a level from above has no gravity");
    }
    void update(float dt) override {
        if (on())
            world->physics().impulse(self, {0, 9.81f * (1 - times) * world->object(self).mass * dt, 0});
    }
};
Script script({"GravityScaleComponent",
               "This dynamic object has a gravity of its own: 0 floats, 2 falls hard, and below 0 it falls up",
               {{"times", .3f, -100, 100, false, "Times the gravity"},
                {"channel", 0, 0, 64, true, "Only while this channel is on. 0: always"}},
               ComponentType::Needs::Solid,
               makeBehaviour<Code>});
}
