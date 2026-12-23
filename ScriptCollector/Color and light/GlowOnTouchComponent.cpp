#include <engine/component.hpp>
#include <engine/math.hpp>
using namespace engine;
namespace {
struct Code : Behaviour {
    float seconds, glow;
    Color color;
    float left = 0;
    std::map<size_t, int> all;
    explicit Code(const Component& c)
        : seconds(c.values.at("seconds")), glow(c.values.at("glow")), color{c.values.at("red"), c.values.at("green"), c.values.at("blue")} {}
    void sound() {
        if (!world->object(self).sound.file.empty())
            world->play(self);
    }
    void touch(size_t other, bool begin) override {
        if ((all[other] += begin ? 1 : -1) <= 0)
            all.erase(other);
        if (begin)
            sound();
    }
    void update(float dt) override {
        left = all.empty() ? std::max(0.f, left - dt / seconds) : 1;
        if (left > 0)
            world->tint(self, {color, .7f * left, glow * left});
    }
};
Script script({"GlowOnTouchComponent",
               "Shines when something touches it, and gets dark again slowly: stones to step on, keys of a piano or crystals",
               {{"seconds", 1.2f, .05f, 600, false, "Until it is dark again"},
                {"glow", 3, 0, 50, false, "How much it shines"},
                {"red", .4f, 0, 1, false, "Color"},
                {"green", .9f, 0, 1, false, "Color"},
                {"blue", 1, 0, 1, false, "Color"}},
               ComponentType::Needs::Solid,
               makeBehaviour<Code>});
}
