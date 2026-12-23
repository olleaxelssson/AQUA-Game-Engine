#include <engine/component.hpp>
#include <engine/math.hpp>
using namespace engine;
namespace {
struct Code : Behaviour {
    float damage, reach;
    explicit Code(const Component& c) : damage(c.values.at("damage")), reach(c.values.at("reach")) {}
    float away() const { return world->walker() ? length(world->middle() - world->position(self)) : 1e9f; }
    void hurt(size_t who, float amount, Vec3) override {
        if (who == self && amount > 0 && away() < reach)
            world->hurt(player, damage, world->position(self));
    }
};
Script script({"SpikyArmorComponent",
               "The player who hits this object from near is hurt too: a cactus, a hedgehog or a wall with nails",
               {{"damage", 10, 0, 100000, false, "Health that it takes from the player"},
                {"reach", 2.5f, .1f, 1000, false, "Meters. From farther away nothing happens"}},
               ComponentType::Needs::Nothing,
               makeBehaviour<Code>});
}
