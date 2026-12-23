#include <engine/component.hpp>
#include <engine/math.hpp>
using namespace engine;
namespace {
struct Code : Behaviour {
    Vec3 wind;
    float gusts, time = 0;
    int channel;
    std::set<size_t> in;
    explicit Code(const Component& c) : wind{c.values.at("x"), c.values.at("y"), c.values.at("z")}, gusts(c.values.at("gusts")), channel(int(c.values.at("channel"))) {}
    void start() override {
        if (!world->object(self).trigger)
            throw std::runtime_error("turn on Trigger, so that things can be in it");
    }
    void touch(size_t other, bool begin) override { begin ? void(in.insert(other)) : void(in.erase(other)); }
    void update(float dt) override {
        time += dt;
        if (channel && !world->on(channel))
            return;
        const auto now = wind * (1 + gusts * std::sin(time * 1.7f) * std::sin(time * .73f + 1));
        for (auto i : in) {
            if (i == player || world->hidden().contains(i) || world->object(i).body != Body::Dynamic)
                continue;
            const float mass = world->object(i).mass;
            auto push = (now - world->physics().velocity(i)) * 2;
            if (now.y > 0)
                push.y += 9.81f;
            else if (now.y == 0)
                push.y = 0;
            world->physics().impulse(i, push * (mass * dt));
        }
        if (!in.contains(player) || !world->walker() || world->riding())
            return;
        if (now.y > 0 && world->plane() != Plane::Above)
            world->launch(world->stride().gravity * dt * dt / 2);
        world->carry(now.y > 0 ? now : world->ground(now) * .5f);
    }
};
Script script({"WindZoneComponent",
               "Wind in this trigger: it pushes dynamic objects and the player. With Y above 0 it carries them up, like a fan",
               {{"x", 4, -200, 200, false, "Meters per second"},
                {"y", 0, -200, 200, false, "Meters per second"},
                {"z", 0, -200, 200, false, "Meters per second"},
                {"gusts", .4f, 0, 1, false, "How much it changes"},
                {"channel", 0, 0, 64, true, "Only while this channel is on. 0: always"}},
               ComponentType::Needs::Solid,
               makeBehaviour<Code>});
}
