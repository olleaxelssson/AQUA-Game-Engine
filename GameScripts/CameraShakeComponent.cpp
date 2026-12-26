#include <engine/component.hpp>
#include <engine/math.hpp>
using namespace engine;
namespace {
struct Code : Behaviour {
    float strength, seconds, left = 0;
    int channel;
    bool was = false;
    explicit Code(const Component& c) : strength(c.values.at("strength")), seconds(c.values.at("seconds")), channel(int(c.values.at("channel"))) {}
    void update(float dt) override {
        const bool on = world->on(channel);
        if (on && !std::exchange(was, on))
            left = seconds;
        was = on;
        if (left > 0)
            world->shake(strength * left / seconds), left -= dt;
    }
    std::vector<float> save() const override { return {float(was)}; }
    void inspect(Values& v) override { v("was", was); }
    void load(const std::vector<float>& v) override { was = v.at(0) > 0; }
};
Script script({"CameraShakeComponent",
               "Shakes the picture when a channel goes on: doors that slam, hits and earthquakes",
               {{"strength", .1f, 0, 5, false, "Meters"},
                {"seconds", .5f, .05f, 60, false, "It fades away in this time"},
                {"channel", 1, 1, 64, true, "Turned on by a Switch"}},
               ComponentType::Needs::Nothing,
               makeBehaviour<Code>});
}
