#include <engine/component.hpp>
#include <engine/math.hpp>
using namespace engine;
namespace {
struct Code : Behaviour {
    float still, low, cloak, steps, wait = 0;
    int channel;
    explicit Code(const Component& c)
        : still(c.values.at("still")), low(c.values.at("low")), cloak(c.values.at("cloak")), steps(c.values.at("steps")), channel(int(c.values.at("channel"))) {}
    void start() override { world->conceal(still); }
    void update(float dt) override {
        auto* walker = world->walker();
        if (!walker)
            return;
        const float pace = length(world->way());
        float seen = 1;
        if (pace < .1f)
            seen *= still;
        if (walker->height() < 1.5f && world->plane() == Plane::None)
            seen *= low;
        if (channel && world->on(channel))
            seen *= cloak;
        world->conceal(seen), world->keep("seen", std::round(seen * 100));
        if ((wait -= dt) <= 0 && steps > 0 && walker->grounded() && pace > world->stride().speed * 1.2f)
            wait = .4f, world->noise(walker->feet(), steps);
    }
};
Script script({"StealthVisibilityComponent",
               "Enemies see the player from less far when the player stands still or crouches, and hear running steps. {seen} shows it, 0 to 100",
               {{"still", .6f, 0, 1, false, "Part of the distance while the player stands still"},
                {"low", .5f, 0, 1, false, "Part of the distance while the player crouches"},
                {"steps", 7, 0, 1000, false, "Meters from which enemies hear the player run. 0: never"},
                {"cloak", .05f, 0, 1, false, "Part of the distance while the channel is on: a cloak or a bush"},
                {"channel", 0, 0, 64, true, "0: none"}},
               ComponentType::Needs::Nothing,
               makeBehaviour<Code>});
}
