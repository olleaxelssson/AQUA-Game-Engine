#include <engine/component.hpp>
#include <engine/math.hpp>
using namespace engine;
namespace {
struct Code : Behaviour {
    float reach, push;
    int channel;
    explicit Code(const Component& c) : reach(c.values.at("reach")), push(c.values.at("push")), channel(int(c.values.at("channel"))) {}
    bool on() const { return !channel || world->on(channel); }
    void update(float dt) override {
        if (!on())
            return;
        const auto middle = world->position(self);
        for (auto& [i, far] : world->around(middle, reach))
            if (auto& o = world->object(i); i != self && o.body == Body::Dynamic)
                world->physics().impulse(i, unit(world->position(i) - middle, {0, 1, 0}) * (push * (1 - far / reach) * o.mass * dt));
    }
};
Script script({"RepelObjectsComponent",
               "Pushes dynamic objects away that come near: a force field, a fan or the wrong end of a magnet",
               {{"reach", 3, .1f, 1000, false, "Meters"},
                {"push", 20, -1000, 1000, false, "Meters per second that they get faster, each second. Below 0: it pulls"},
                {"channel", 0, 0, 64, true, "Only while this channel is on. 0: always"}},
               ComponentType::Needs::Nothing,
               makeBehaviour<Code>});
}
