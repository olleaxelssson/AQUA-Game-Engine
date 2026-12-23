#include <engine/component.hpp>
#include <engine/math.hpp>
using namespace engine;
namespace {
struct Code : Behaviour {
    float seconds, again;
    Act key;
    float left = 0, wait = 0;
    bool down = true;
    explicit Code(const Component& c) : seconds(c.values.at("seconds")), again(c.values.at("again")), key(Act(int(c.values.at("key")))) {}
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
        if (left <= 0)
            return;
        world->conceal(0), world->mood(.75f, 0);
        world->hint("Invisible: " + std::to_string(int(std::ceil(left))), 100);
    }
};
Script script({"InvisibilityComponent",
               "Enemies do not see the player for some seconds after a key is pressed",
               {{"seconds", 5, .1f, 600, false, "How long"},
                {"again", 10, 0, 3600, false, "Seconds until it can be used again"},
                {"key", 4, 0, 6, true, "The key of the player", "Use\0Attack\0Jump\0Dash\0Reload\0Aim\0Crouch\0"}},
               ComponentType::Needs::Nothing,
               makeBehaviour<Code>});
}
