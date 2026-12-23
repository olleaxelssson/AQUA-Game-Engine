#include <engine/component.hpp>
#include <engine/math.hpp>
using namespace engine;
namespace {
struct Code : Behaviour {
    float angle, seconds;
    Act key;
    float left = 0;
    bool down = true;
    explicit Code(const Component& c) : angle(c.values.at("angle")), seconds(c.values.at("seconds")), key(Act(int(c.values.at("key")))) {}
    bool pressed(Act act) {
        const bool now = world->held(act);
        return !std::exchange(down, now) && now;
    }
    void start() override {
        if (world->plane() != Plane::None)
            throw std::runtime_error("it is for 3D levels");
    }
    void update(float dt) override {
        if (pressed(key) && left <= 0)
            left = seconds;
        if (left <= 0)
            return;
        const float part = std::min(left, dt);
        left -= dt;
        world->turn(angle * pi / 180 * part / seconds, 0);
    }
};
Script script({"QuickTurnComponent",
               "A key turns the player around at once, to see what is behind",
               {{"angle", 180, -360, 360, false, "Degrees"},
                {"seconds", .2f, .01f, 10, false, "For the turn"},
                {"key", 4, 0, 6, true, "The key of the player", "Use\0Attack\0Jump\0Dash\0Reload\0Aim\0Crouch\0"}},
               ComponentType::Needs::Nothing,
               makeBehaviour<Code>});
}
