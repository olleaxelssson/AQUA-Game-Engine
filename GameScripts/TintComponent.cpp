#include <engine/component.hpp>
#include <engine/math.hpp>
using namespace engine;
namespace {
struct Code : Behaviour {
    float part, glow, seconds, now = 0;
    int channel;
    Color color{1, 1, 1};
    explicit Code(const Component& c)
        : part(c.values.at("part")), glow(c.values.at("glow")), seconds(c.values.at("seconds")), channel(int(c.values.at("channel"))) {
        color.r = c.values.at("red"), color.g = c.values.at("green"), color.b = c.values.at("blue");
    }
    void update(float dt) override {
        now = std::clamp(now + (world->on(channel) ? dt : -dt) / seconds, 0.f, 1.f);
        if (now > 0)
            world->tint(self, {color, now * part, now * glow});
    }
    std::vector<float> save() const override { return {now}; }
    void inspect(Values& v) override { v("now", now); }
    void load(const std::vector<float>& v) override { now = v.at(0); }
};
Script script({"TintComponent",
               "Changes the color of this object while a channel is on: buttons, lamps and hot metal",
               {{"red", .3f, 0, 1, false, ""}, {"green", 1, 0, 1, false, ""}, {"blue", .4f, 0, 1, false, ""},
                {"part", 1, 0, 1, false, "1: only this color. 0: that of the object"},
                {"glow", 0, 0, 50, false, "How much it shines"},
                {"seconds", .3f, .01f, 600, false, "Until it has the color"},
                {"channel", 1, 1, 64, true, "Turned on by a Switch"}},
               ComponentType::Needs::Nothing,
               makeBehaviour<Code>});
}
