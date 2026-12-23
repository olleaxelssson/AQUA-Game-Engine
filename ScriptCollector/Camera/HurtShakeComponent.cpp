#include <engine/component.hpp>
#include <engine/math.hpp>
using namespace engine;
namespace {
struct Code : Behaviour {
    float strength, seconds;
    float left = 0, force = 0;
    explicit Code(const Component& c) : strength(c.values.at("strength")), seconds(c.values.at("seconds")) {}
    void hurt(size_t who, float amount, Vec3) override {
        if (who == player && amount > 0)
            left = 1, force = strength * std::min(2.f, amount / 25);
    }
    void update(float dt) override {
        if (left <= 0)
            return;
        world->shake(force * left), world->rumble(left, left);
        left -= dt / seconds;
    }
};
Script script({"HurtShakeComponent",
               "The picture and the controller shake when the player is hurt. A larger hit shakes more",
               {{"strength", .12f, 0, 5, false, "Meters after a hit of 25"},
                {"seconds", .4f, .02f, 60, false, "It fades away in this time"}},
               ComponentType::Needs::Nothing,
               makeBehaviour<Code>});
}
