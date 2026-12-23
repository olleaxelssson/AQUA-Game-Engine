#include <engine/component.hpp>
#include <engine/math.hpp>
using namespace engine;
namespace {
struct Code : Behaviour {
    float seconds, again;
    Act key;
    Color color;
    float left = 0, wait = 0;
    Particles dots;
    bool down = true;
    explicit Code(const Component& c)
        : seconds(c.values.at("seconds")), again(c.values.at("again")), key(Act(int(c.values.at("key")))), color{c.values.at("red"), c.values.at("green"), c.values.at("blue")} {}
    void sound() {
        if (!world->object(self).sound.file.empty())
            world->play(self);
    }
    bool pressed(Act act) {
        const bool now = world->held(act);
        return !std::exchange(down, now) && now;
    }
    void update(float dt) override {
        left -= dt, wait -= dt;
        if (pressed(key) && wait <= 0)
            left = seconds, wait = seconds + again, sound();
        dots.all.clear();
        if (left <= 0 || !world->walker())
            return;
        world->protect();
        dots.glow = 2;
        for (int i = 0; i < 90; i++) {
            const float up = 1 - 2 * (float(i) + .5f) / 90, a = float(i) * 2.4f + left, wide = std::sqrt(1 - up * up);
            dots.all.push_back({world->middle() + Vec3{std::cos(a) * wide, up, std::sin(a) * wide} * 1.2f, {}, color, std::min(1.f, left) * .7f, .07f, 0});
        }
    }
    const Particles* particles() override { return &dots; }
};
Script script({"ShieldBubbleComponent",
               "A bubble around the player keeps all hits off for some seconds after a key is pressed",
               {{"seconds", 3, .1f, 600, false, "How long"},
                {"again", 8, 0, 3600, false, "Seconds until it can be used again"},
                {"red", .4f, 0, 1, false, "Color"},
                {"green", .8f, 0, 1, false, "Color"},
                {"blue", 1, 0, 1, false, "Color"},
                {"key", 4, 0, 6, true, "The key of the player", "Use\0Attack\0Jump\0Dash\0Reload\0Aim\0Crouch\0"}},
               ComponentType::Needs::Nothing,
               makeBehaviour<Code>});
}
