#include <engine/component.hpp>
#include <engine/math.hpp>
using namespace engine;
namespace {
struct Code : Behaviour {
    float heals, again, reach, most;
    float wait = 0;
    explicit Code(const Component& c) : heals(c.values.at("heals")), again(c.values.at("again")), reach(c.values.at("reach")), most(c.values.at("most")) {}
    float away() const { return world->walker() ? length(world->middle() - world->position(self)) : 1e9f; }
    void sound() {
        if (!world->object(self).sound.file.empty())
            world->play(self);
    }
    void update(float dt) override {
        wait -= dt;
        const float far = away();
        if (far > reach || world->hidden().contains(self) || world->kept("health") >= most)
            return;
        if (wait > 0)
            return world->hint("Ready in " + std::to_string(int(std::ceil(wait))) + " s", far);
        if (world->use(Act::Use, "Heal", far))
            wait = again, world->hurt(player, -heals, world->position(self)), sound();
    }
    std::vector<float> save() const override { return {wait}; }
    void load(const std::vector<float>& v) override { wait = v.at(0); }
};
Script script({"HealingStationComponent",
               "The player presses E here and gets {health} back",
               {{"heals", 50, .1f, 1000000, false, "Health"},
                {"again", 20, 0, 3600, false, "Seconds until it works again"},
                {"reach", 2, .1f, 100, false, "Meters from the player"},
                {"most", 100, 1, 1000000, false, "The full health of the player"}},
               ComponentType::Needs::Nothing,
               makeBehaviour<Code>});
}
