#include <engine/component.hpp>
#include <engine/math.hpp>
using namespace engine;
namespace {
struct Code : Behaviour {
    float reach, wait = 0;
    int channel;
    bool hit = false, was = false;
    explicit Code(const Component& c) : reach(c.values.at("reach")), channel(int(c.values.at("channel"))) {}
    void touch(size_t other, bool begin) override { hit |= begin && other != player && world->object(self).body == Body::Dynamic && length(world->physics().velocity(self)) > 1; }
    void update(float dt) override {
        const bool on = channel && world->on(channel), starts = !std::exchange(was, on) && on;
        wait -= dt;
        if ((std::exchange(hit, false) || starts) && wait <= 0 && !world->hidden().contains(self)) {
            wait = .5f, world->noise(world->position(self), reach);
            if (!world->object(self).sound.file.empty())
                world->play(self);
        }
    }
};
Script script({"NoiseEmitterComponent",
               "Enemies come to look when this dynamic object hits something, or when a channel goes on: a stone to throw, or an alarm",
               {{"reach", 14, .1f, 1000, false, "Meters from which they hear it"},
                {"channel", 0, 0, 64, true, "0: only when it hits something"}},
               ComponentType::Needs::Nothing,
               makeBehaviour<Code>});
}
