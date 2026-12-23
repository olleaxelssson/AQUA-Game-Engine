#include <engine/component.hpp>
#include <engine/math.hpp>
using namespace engine;
namespace {
struct Code : Behaviour {
    float pull, reach;
    bool also;
    int channel;
    explicit Code(const Component& c) : pull(c.values.at("pull")), reach(c.values.at("reach")), also(c.values.at("player") > 0), channel(int(c.values.at("channel"))) {}
    void update(float dt) override {
        if (world->hidden().contains(self) || (channel && !world->on(channel)))
            return;
        const auto at = world->position(self);
        const auto force = [&](Vec3 way) {
            const float far = length(way), part = std::max(0.f, 1 - far / reach);
            return far < .05f ? Vec3{} : way * (pull * part / far);
        };
        for (auto& [i, far] : world->around(at, reach))
            if (i != self && world->object(i).body == Body::Dynamic)
                world->physics().impulse(i, force(at - world->position(i)) * (world->object(i).mass * dt));
        if (also && world->walker() && !world->riding())
            world->carry(world->ground(force(at - world->middle())) * .25f);
    }
};
Script script({"GravityWellComponent",
               "Pulls dynamic objects and the player to it, stronger when they are near: a magnet, a black hole or a vortex",
               {{"pull", 30, -1000, 1000, false, "In m/s each second, at the middle. Below 0 it pushes away"},
                {"reach", 8, .1f, 1000, false, "Meters"},
                {"player", 1, 0, 1, true, "It also pulls the player"},
                {"channel", 0, 0, 64, true, "Only while this channel is on. 0: always"}},
               ComponentType::Needs::Nothing,
               makeBehaviour<Code>});
}
