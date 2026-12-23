#include <engine/component.hpp>
#include <engine/math.hpp>
using namespace engine;
namespace {
struct Code : Behaviour {
    float speed, heaviest, reach;
    explicit Code(const Component& c) : speed(c.values.at("speed")), heaviest(c.values.at("heaviest")), reach(c.values.at("reach")) {}
    void update(float dt) override {
        if (!world->walker() || length(world->way()) < .1f)
            return;
        const auto way = unit(world->way());
        for (auto& [i, far] : world->around(world->middle(), reach)) {
            auto& o = world->object(i);
            if (o.body != Body::Dynamic || o.mass > heaviest || dot(unit(world->ground(world->position(i) - world->middle())), way) < .5f)
                continue;
            if (const float now = dot(world->physics().velocity(i), way); now < speed)
                world->physics().impulse(i, way * ((speed - now) * o.mass * approach(10, dt)));
        }
    }
};
Script script({"PushObjectsComponent",
               "The player pushes dynamic objects by walking against them: crates, carts and balls",
               {{"speed", 2, .1f, 100, false, "Meters per second"},
                {"heaviest", 100, .1f, 100000, false, "Kilogram. Heavier ones do not move"},
                {"reach", .9f, .4f, 10, false, "Meters from the player"}},
               ComponentType::Needs::Nothing,
               makeBehaviour<Code>});
}
