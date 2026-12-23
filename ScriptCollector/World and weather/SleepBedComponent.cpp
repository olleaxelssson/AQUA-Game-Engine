#include <engine/component.hpp>
#include <engine/math.hpp>
using namespace engine;
namespace {
struct Code : Behaviour {
    float wakes, from, seconds, heals, reach;
    float left = 0;
    bool turned = false;
    explicit Code(const Component& c)
        : wakes(c.values.at("wakes")), from(c.values.at("from")), seconds(c.values.at("seconds")), heals(c.values.at("heals")), reach(c.values.at("reach")) {}
    float away() const { return world->walker() ? length(world->middle() - world->position(self)) : 1e9f; }
    void sound() {
        if (!world->object(self).sound.file.empty())
            world->play(self);
    }
    void update(float dt) override {
        if (left > 0) {
            left -= dt;
            const float part = 1 - left / seconds;
            world->mood(std::clamp(std::abs(part * 2 - 1) * 1.4f - .4f, .01f, 1.f), 0);
            if (part > .5f && !std::exchange(turned, true)) {
                world->air().hour = wakes;
                if (heals > 0)
                    world->hurt(player, -heals, world->position(self));
            }
            return;
        }
        const float hour = world->air().hour, far = away();
        if (hour < 0 || far > reach)
            return;
        if (from != wakes && (from > wakes ? hour < from && hour >= wakes : hour < from || hour >= wakes))
            return world->hint("Sleep from " + std::to_string(int(from)) + ":00", far);
        if (world->use(Act::Use, "Sleep", far))
            left = seconds, turned = false, sound();
    }
};
Script script({"SleepBedComponent",
               "The player sleeps here with E until the morning. The level needs a Day",
               {{"wakes", 7, 0, 24, false, "The hour"},
                {"from", 20, 0, 24, false, "The player can sleep from this hour until the morning. The same as above: always"},
                {"seconds", 2, .2f, 60, false, "How long it is dark"},
                {"heals", 100, 0, 1000000, false, "Health that the player gets back"},
                {"reach", 2, .1f, 100, false, "Meters from the player"}},
               ComponentType::Needs::Nothing,
               makeBehaviour<Code>});
}
