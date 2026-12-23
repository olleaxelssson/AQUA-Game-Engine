#include <engine/component.hpp>
#include <engine/math.hpp>
using namespace engine;
namespace {
struct Code : Behaviour {
    float speed;
    bool in = false;
    explicit Code(const Component& c) : speed(c.values.at("speed")) {}
    void start() override {
        if (world->plane() != Plane::None)
            throw std::runtime_error("it is for 3D levels");
        if (!world->object(self).trigger)
            throw std::runtime_error("turn on Trigger, so that the player can go into it");
    }
    void touch(size_t other, bool begin) override {
        if (other == player)
            in = begin;
    }
    void update(float dt) override {
        auto* walker = world->walker();
        if (!in || !walker)
            return;
        const auto way = world->way(), look = flat(world->aim());
        const float ahead = length(way) > 0 ? dot(unit(way), unit(look)) : 0, gravity = world->stride().gravity;
        if (walker->grounded() && ahead <= .1f)
            return; // It can walk away.
        const float up = ahead > .1f ? speed : ahead < -.1f ? -speed : 0;
        if (up < 0)
            world->launch(0), world->carry({0, up, 0});
        else
            world->launch(up > 0 ? up * up / (2 * gravity) : gravity * dt * dt / 2); // Without a key the player hangs still.
    }
};
Script script({"Ladder",
               "The player climbs in it: W goes up and S goes down. Put a trigger in front of the wall, a little higher than it",
               {{"speed", 2.5f, .1f, 50, false, "Meters per second"}},
               ComponentType::Needs::Solid,
               makeBehaviour<Code>});
} // namespace
