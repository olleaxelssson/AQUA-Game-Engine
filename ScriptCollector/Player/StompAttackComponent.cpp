#include <engine/component.hpp>
#include <engine/flat.hpp>
#include <engine/math.hpp>
using namespace engine;
namespace {
struct Code : Behaviour {
    float damage, height;
    float last = 0;
    explicit Code(const Component& c) : damage(c.values.at("damage")), height(c.values.at("height")) {}
    void sound() {
        if (!world->object(self).sound.file.empty())
            world->play(self);
    }
    void update(float dt) override {
        auto* walker = world->walker();
        if (!walker)
            return;
        const auto feet = walker->feet();
        const float speed = (feet.y - std::exchange(last, feet.y)) / dt;
        if (speed > -1.5f)
            return;
        for (auto& [i, far] : world->around(feet, .35f))
            if (world->position(i).y < feet.y && findComponent(world->object(i), "HealthComponent")) {
                world->hurt(i, damage, world->middle()), world->launch(height), sound();
                break;
            }
    }
};
Script script({"StompAttackComponent",
               "The player who falls onto something with HealthComponent hurts it and jumps off",
               {{"damage", 50, 0, 100000, false, "Health that it takes"},
                {"height", 1.5f, 0, 100, false, "Meters that the player jumps up again"}},
               ComponentType::Needs::Nothing,
               makeBehaviour<Code>});
}
