#include <engine/component.hpp>
#include <engine/math.hpp>
using namespace engine;
namespace {
struct Code : Behaviour {
    float strength, reach;
    int channel;
    explicit Code(const Component& c) : strength(c.values.at("strength")), reach(c.values.at("reach")), channel(int(c.values.at("channel"))) {}
    bool on() const { return !channel || world->on(channel); }
    float away() const { return world->walker() ? length(world->middle() - world->position(self)) : 1e9f; }
    void update(float) override {
        if (const float far = away(); on() && far < reach)
            world->shake(strength * (1 - far / reach)), world->rumble(0, .3f * (1 - far / reach));
    }
};
Script script({"MachineShakeComponent",
               "The ground shakes near this object: a machine, a train or a giant",
               {{"strength", .04f, 0, 5, false, "Meters next to it"},
                {"reach", 8, .1f, 1000, false, "Meters"},
                {"channel", 0, 0, 64, true, "Only while this channel is on. 0: always"}},
               ComponentType::Needs::Nothing,
               makeBehaviour<Code>});
}
