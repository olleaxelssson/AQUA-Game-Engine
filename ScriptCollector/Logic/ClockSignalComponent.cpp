#include <engine/component.hpp>
#include <engine/math.hpp>
using namespace engine;
namespace {
struct Code : Behaviour {
    float high, low, later;
    int channel;
    float time = 0;
    bool sent = false;
    explicit Code(const Component& c) : high(c.values.at("high")), low(c.values.at("low")), later(c.values.at("later")), channel(int(c.values.at("channel"))) {}
    void tell(bool now) {
        if (channel && now != sent)
            world->send(channel, sent = now);
    }
    void start() override { time = -later; }
    void update(float dt) override {
        tell(time >= 0 && std::fmod(time, high + low) < high);
        time += dt;
    }
    std::vector<float> save() const override { return {time, float(sent)}; }
    void load(const std::vector<float>& v) override { time = v.at(0); tell(v.at(1) > 0); }
};
Script script({"ClockSignalComponent",
               "Goes on and off again and again: traps, lamps and fountains",
               {{"high", 1, .02f, 3600, false, "Seconds that it is on"},
                {"low", 1, .02f, 3600, false, "Seconds that it is off"},
                {"later", 0, 0, 3600, false, "Seconds that it waits first"},
                {"channel", 1, 0, 64, true, "On and off in turns"}},
               ComponentType::Needs::Nothing,
               makeBehaviour<Code>});
}
