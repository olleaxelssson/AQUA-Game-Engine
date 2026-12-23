#include <engine/component.hpp>
#include <engine/math.hpp>
using namespace engine;
namespace {
struct Code : Behaviour {
    Vec3 speed;
    int channel;
    std::set<size_t> on; // What touches it.
    explicit Code(const Component& c) : speed{c.values.at("x"), 0, c.values.at("z")}, channel(int(c.values.at("channel"))) {}
    void start() override {
        if (world->plane() != Plane::None) // In 2D z is up the picture, for a level from above.
            speed = world->ground({speed.x, speed.z, 0});
    }
    void touch(size_t other, bool begin) override {
        if (!begin)
            on.erase(other);
        else if (other == player || world->object(other).body == Body::Dynamic)
            on.insert(other);
    }
    void update(float dt) override {
        if (channel && !world->on(channel))
            return;
        for (auto i : on)
            if (i == player)
                world->carry(speed);
            else {
                auto& sim = world->physics();
                sim.impulse(i, world->ground(speed - sim.velocity(i)) * (world->object(i).mass * std::min(1.f, dt * 10)));
            }
    }
};
Script script({"Conveyor",
               "Moves the player and dynamic objects along: a belt to stand on, or wind in a trigger",
               {{"x", 0, -50, 50, false, "Meters per second"},
                {"z", 2, -50, 50, false, "Meters per second"},
                {"channel", 0, 0, 64, true, "Only while this channel is on. 0: always"}},
               ComponentType::Needs::Solid,
               makeBehaviour<Code>});
} // namespace
