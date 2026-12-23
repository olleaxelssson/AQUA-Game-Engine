#include <engine/component.hpp>
#include <engine/math.hpp>
using namespace engine;
namespace {
struct Code : Behaviour {
    float amount, seconds, low;
    Act key;
    float time = 0, side = 0, up = 0;
    explicit Code(const Component& c) : amount(c.values.at("amount")), seconds(c.values.at("seconds")), low(c.values.at("low")), key(Act(int(c.values.at("key")))) {}
    void start() override {
        if (world->plane() != Plane::None)
            throw std::runtime_error("it is for 3D levels");
    }
    void update(float dt) override {
        time += dt;
        const float a = time / seconds * 2 * pi, most = world->held(key) ? amount * pi / 180 * (world->held(Act::Crouch) ? low : 1) : 0, part = approach(10, dt);
        const float moreSide = (most * .6f * std::sin(a * .5f) - side) * part, moreUp = (most * std::sin(a) - up) * part;
        side += moreSide, up += moreUp;
        world->turn(moreSide, moreUp);
    }
};
Script script({"BreathingAimComponent",
               "The view moves a little while the player aims. Low on the ground, with C, it is quieter",
               {{"amount", .5f, 0, 10, false, "Degrees"},
                {"seconds", 3, .1f, 60, false, "For one breath"},
                {"low", .3f, 0, 1, false, "Times the movement while C is down"},
                {"key", 5, 0, 6, true, "The key of the player", "Use\0Attack\0Jump\0Dash\0Reload\0Aim\0Crouch\0"}},
               ComponentType::Needs::Nothing,
               makeBehaviour<Code>});
}
