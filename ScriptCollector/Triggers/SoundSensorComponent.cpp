#include <engine/component.hpp>
#include <engine/math.hpp>
using namespace engine;
namespace {
struct Code : Behaviour {
    float seconds;
    int channel;
    float left = 0;
    bool sent = false;
    explicit Code(const Component& c) : seconds(c.values.at("seconds")), channel(int(c.values.at("channel"))) {}
    void tell(bool now) {
        if (channel && now != sent)
            world->send(channel, sent = now);
    }
    void hear(Vec3, float) override { left = seconds; }
    void update(float dt) override {
        left -= dt;
        tell(left > 0);
    }
    std::vector<float> save() const override { return {left, float(sent)}; }
    void load(const std::vector<float>& v) override { left = v.at(0); tell(v.at(1) > 0); }
};
Script script({"SoundSensorComponent",
               "On for some seconds after it hears a noise: a door that opens by clapping, or an alarm. NoiseEmitterComponent makes noises",
               {{"seconds", 3, .05f, 3600, false, "How long"},
                {"channel", 1, 0, 64, true, "On after a noise"}},
               ComponentType::Needs::Nothing,
               makeBehaviour<Code>});
}
