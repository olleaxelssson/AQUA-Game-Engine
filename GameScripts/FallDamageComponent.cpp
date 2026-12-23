#include <engine/component.hpp>
#include <engine/math.hpp>
using namespace engine;
namespace {
struct Code : Behaviour {
    float safe, damage, top = 0, last = 0;
    bool known = false;
    explicit Code(const Component& c) : safe(c.values.at("safe")), damage(c.values.at("damage")) {}
    void start() override {
        if (world->plane() == Plane::Above)
            throw std::runtime_error("nothing falls in a level from above");
    }
    void update(float dt) override {
        auto* walker = world->walker();
        if (!walker || world->riding()) {
            known = false;
            return;
        }
        const float y = walker->feet().y, speed = known ? (y - last) / dt : 0;
        if (!known || std::abs(y - last) > 1)
            top = y;
        known = true, last = y;
        if (walker->grounded()) {
            const float far = top - y - safe;
            if (far > 0)
                world->hurt(player, far * damage, walker->feet()), world->shake(std::min(.4f, .1f + far * .05f)), world->rumble(1, 0);
            top = y;
        } else if (speed > -3)
            top = y;
    }
};
Script script({"FallDamageComponent",
               "A long fall hurts the player. Gliding, swimming and a jetpack are safe. Use it together with HealthComponent",
               {{"safe", 4, 0, 1000, false, "Meters without damage"},
                {"damage", 15, 0, 100000, false, "Health for each meter more"}},
               ComponentType::Needs::Nothing,
               makeBehaviour<Code>});
}
