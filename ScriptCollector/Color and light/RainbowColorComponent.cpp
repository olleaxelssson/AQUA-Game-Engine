#include <engine/component.hpp>
#include <engine/math.hpp>
using namespace engine;
namespace {
struct Code : Behaviour {
    float seconds, part, glow;
    int channel;
    float time = 0;
    explicit Code(const Component& c) : seconds(c.values.at("seconds")), part(c.values.at("part")), glow(c.values.at("glow")), channel(int(c.values.at("channel"))) {}
    bool on() const { return !channel || world->on(channel); }
    void update(float dt) override {
        if (!on())
            return;
        time = std::fmod(time + dt / seconds, 1.f);
        const auto part_ = [&](float later) { return std::clamp(std::abs(std::fmod(time + later, 1.f) * 6 - 3) - 1, 0.f, 1.f); };
        world->tint(self, {{part_(0), part_(2 / 3.f), part_(1 / 3.f)}, part, glow});
    }
    std::vector<float> save() const override { return {time}; }
    void load(const std::vector<float>& v) override { time = v.at(0); }
};
Script script({"RainbowColorComponent",
               "Goes through all the colors of the rainbow: a prize, a gem or a dance floor",
               {{"seconds", 4, .1f, 600, false, "For one round"},
                {"part", .8f, 0, 1, false, "How much of its own color it covers"},
                {"glow", .3f, 0, 50, false, "How much it shines"},
                {"channel", 0, 0, 64, true, "Only while this channel is on. 0: always"}},
               ComponentType::Needs::Nothing,
               makeBehaviour<Code>});
}
