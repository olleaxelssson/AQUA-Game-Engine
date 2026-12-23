#include <engine/component.hpp>
#include <engine/math.hpp>
using namespace engine;
namespace {
struct Code : Behaviour {
    float seconds;
    float sum = 0, quiet = 0, time = 0;
    explicit Code(const Component& c) : seconds(c.values.at("seconds")) {}
    void hurt(size_t who, float amount, Vec3) override {
        if (who != self || amount <= 0)
            return;
        if (quiet > seconds)
            sum = time = 0;
        sum += amount, quiet = 0;
    }
    void update(float dt) override {
        quiet += dt;
        if (sum <= 0 || quiet > seconds)
            return;
        if (quiet < .5f)
            time += dt;
        world->label(world->position(self) + Vec3{0, world->object(self).transform.scale.y / 2 + .5f, 0}, std::to_string(int(std::round(sum))) + "   " + std::to_string(int(std::round(sum / std::max(time, 1.f)))) + " per second", {1, .85f, .5f}, 24);
    }
};
Script script({"TargetDummyComponent",
               "A target to try weapons. It shows the damage of the last hits together and for each second",
               {{"seconds", 3, .5f, 60, false, "Without a hit it begins anew"}},
               ComponentType::Needs::Nothing,
               makeBehaviour<Code>});
}
