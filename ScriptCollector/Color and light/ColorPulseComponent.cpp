#include <engine/component.hpp>
#include <engine/math.hpp>
using namespace engine;
namespace {
struct Code : Behaviour {
    float part, glow, seconds;
    int channel;
    Color color;
    float time = 0;
    explicit Code(const Component& c)
        : part(c.values.at("part")), glow(c.values.at("glow")), seconds(c.values.at("seconds")), channel(int(c.values.at("channel"))), color{c.values.at("red"), c.values.at("green"), c.values.at("blue")} {}
    bool on() const { return !channel || world->on(channel); }
    void update(float dt) override {
        if (!on())
            return void(time = 0);
        time += dt;
        const float now = .5f - .5f * std::cos(time / seconds * 2 * pi);
        world->tint(self, {color, part * now, glow * now});
    }
};
Script script({"ColorPulseComponent",
               "Gets another color and its own again, softly: a sign, a button or a thing to take",
               {{"red", 1, 0, 1, false, "Color"},
                {"green", .85f, 0, 1, false, "Color"},
                {"blue", .3f, 0, 1, false, "Color"},
                {"part", .6f, 0, 1, false, "How much of its own color it covers"},
                {"glow", 1, 0, 50, false, "How much it shines"},
                {"seconds", 1.6f, .05f, 600, false, "For one time to and fro"},
                {"channel", 0, 0, 64, true, "Only while this channel is on. 0: always"}},
               ComponentType::Needs::Nothing,
               makeBehaviour<Code>});
}
