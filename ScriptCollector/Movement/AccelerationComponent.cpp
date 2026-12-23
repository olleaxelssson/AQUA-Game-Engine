#include <engine/component.hpp>
#include <engine/math.hpp>
using namespace engine;
namespace {
struct Code : Behaviour {
    float x, y, z, gain, most;
    int channel;
    float speed = 0;
    explicit Code(const Component& c)
        : x(c.values.at("x")), y(c.values.at("y")), z(c.values.at("z")), gain(c.values.at("gain")), most(c.values.at("most")), channel(int(c.values.at("channel"))) {}
    bool on() const { return !channel || world->on(channel); }
    void update(float dt) override {
        if (!on())
            return;
        speed = std::min(most, speed + gain * dt);
        auto t = world->object(self).transform;
        world->move(self, t.position + unit({x, y, z}, {0, 1, 0}) * (speed * dt), t.rotation);
    }
    std::vector<float> save() const override { return {speed}; }
    void load(const std::vector<float>& v) override { speed = v.at(0); }
};
Script script({"AccelerationComponent",
               "Begins slowly and gets faster: a rocket, a train or a trap that rolls away",
               {{"x", 0, -1000, 1000, false, "The direction"},
                {"y", 1, -1000, 1000, false, "The direction"},
                {"z", 0, -1000, 1000, false, "The direction"},
                {"gain", 3, .01f, 1000, false, "Meters per second that it gets faster, each second"},
                {"most", 30, .01f, 1000, false, "Meters per second that it does not pass"},
                {"channel", 0, 0, 64, true, "Only while this channel is on. 0: always"}},
               ComponentType::Needs::Still,
               makeBehaviour<Code>});
}
