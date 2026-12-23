#include <engine/component.hpp>
#include <engine/math.hpp>
using namespace engine;
namespace {
struct Code : Behaviour {
    float x, y, z;
    int channel;
    explicit Code(const Component& c) : x(c.values.at("x")), y(c.values.at("y")), z(c.values.at("z")), channel(int(c.values.at("channel"))) {}
    bool on() const { return !channel || world->on(channel); }
    void start() override {
        if (world->object(self).body != Body::Dynamic)
            throw std::runtime_error("give the object a Dynamic body");
    }
    void update(float) override {
        if (on())
            world->physics().spin(self, Vec3{x, y, z} * (pi / 180));
    }
};
Script script({"KeepSpinningComponent",
               "This dynamic object turns all the time, whatever it hits: a saw, a propeller or a top",
               {{"x", 0, -10000, 10000, false, "Degrees per second"},
                {"y", 360, -10000, 10000, false, "Degrees per second"},
                {"z", 0, -10000, 10000, false, "Degrees per second"},
                {"channel", 0, 0, 64, true, "Only while this channel is on. 0: always"}},
               ComponentType::Needs::Solid,
               makeBehaviour<Code>});
}
