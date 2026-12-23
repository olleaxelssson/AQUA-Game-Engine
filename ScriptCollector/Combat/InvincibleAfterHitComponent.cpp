#include <engine/component.hpp>
#include <engine/math.hpp>
using namespace engine;
namespace {
struct Code : Behaviour {
    float seconds;
    float left = 0;
    explicit Code(const Component& c) : seconds(c.values.at("seconds")) {}
    void hurt(size_t who, float amount, Vec3) override {
        if (who == player && amount > 0)
            left = seconds;
    }
    void update(float dt) override {
        if (left > 0)
            left -= dt, world->protect(), world->mood(std::fmod(left, .2f) > .1f ? 1.25f : 1.f, 0);
    }
};
Script script({"InvincibleAfterHitComponent",
               "After a hit nothing hurts the player for a moment, so that one trap does not hit twice",
               {{"seconds", 1, .05f, 60, false, "How long"}},
               ComponentType::Needs::Nothing,
               makeBehaviour<Code>});
}
