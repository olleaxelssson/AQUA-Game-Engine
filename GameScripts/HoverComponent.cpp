#include <engine/component.hpp>
#include <engine/math.hpp>
using namespace engine;
namespace {
struct Code : Behaviour {
    float height, force;
    int channel;
    explicit Code(const Component& c) : height(c.values.at("height")), force(c.values.at("force")), channel(int(c.values.at("channel"))) {}
    void start() override {
        if (world->object(self).body != Body::Dynamic || world->plane() == Plane::Above)
            throw std::runtime_error("its body must be Dynamic, and not in a level from above");
    }
    void update(float dt) override {
        if (world->hidden().contains(self) || (channel && !world->on(channel)))
            return;
        auto& sim = world->physics();
        const auto hit = sim.raycast(world->position(self), {0, -1, 0}, height * 2, 0xffff, self);
        if (!hit)
            return;
        const float push = 9.81f + force * (height - hit->distance) - 2 * std::sqrt(force) * sim.velocity(self).y;
        sim.impulse(self, {0, std::clamp(push, 0.f, 60.f) * world->object(self).mass * dt, 0});
    }
};
Script script({"HoverComponent",
               "A dynamic object that floats over the ground, like a hovercraft",
               {{"height", 1.2f, .1f, 100, false, "Meters over the ground, from its middle"},
                {"force", 20, 1, 400, false, "How hard it holds the height"},
                {"channel", 0, 0, 64, true, "Only while this channel is on. 0: always"}},
               ComponentType::Needs::Solid,
               makeBehaviour<Code>});
}
