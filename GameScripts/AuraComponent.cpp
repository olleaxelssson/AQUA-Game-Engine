#include <engine/component.hpp>
#include <engine/flat.hpp>
#include <engine/math.hpp>
using namespace engine;
namespace {
struct Code : Behaviour {
    enum Who { Player, Others, All } who;
    float reach, damage, every, wait = 0;
    int channel;
    explicit Code(const Component& c)
        : who(Who(int(c.values.at("who")))), reach(c.values.at("reach")), damage(c.values.at("damage")), every(c.values.at("every")), channel(int(c.values.at("channel"))) {}
    void update(float dt) override {
        if (world->hidden().contains(self) || (channel && !world->on(channel)) || (wait -= dt) > 0)
            return;
        wait = every;
        const auto at = world->position(self);
        if (who != Others && world->walker() && length(world->middle() - at) < reach)
            world->hurt(player, damage * every, at);
        if (who != Player)
            for (auto& [i, far] : world->around(at, reach))
                if (i != self && findComponent(world->object(i), "HealthComponent"))
                    world->hurt(i, damage * every, at);
    }
};
Script script({"AuraComponent",
               "Hurts or heals everything with HealthComponent around it: a campfire, a poison cloud, a healer",
               {{"who", 0, 0, 2, true, "Who feels it", "The player\0Everything else\0Everybody\0"},
                {"reach", 4, .1f, 1000, false, "Meters"},
                {"damage", 5, -100000, 100000, false, "Health per second. Below 0 it heals"},
                {"every", .5f, .05f, 60, false, "Seconds between two times"},
                {"channel", 0, 0, 64, true, "Only while this channel is on. 0: always"}},
               ComponentType::Needs::Nothing,
               makeBehaviour<Code>});
}
