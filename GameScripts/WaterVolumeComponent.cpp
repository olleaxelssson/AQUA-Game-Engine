#include <engine/component.hpp>
#include <engine/flat.hpp>
#include <engine/math.hpp>
using namespace engine;
namespace {
struct Code : Behaviour {
    float lift, speed;
    std::set<size_t> in;
    explicit Code(const Component& c) : lift(c.values.at("lift")), speed(c.values.at("speed")) {}
    void start() override {
        if (!world->object(self).trigger || world->plane() != Plane::None)
            throw std::runtime_error("it is for a trigger in a 3D level");
    }
    void touch(size_t other, bool begin) override { begin ? void(in.insert(other)) : void(in.erase(other)); }
    void update(float dt) override {
        const float top = world->position(self).y + world->object(self).transform.scale.y / 2;
        auto& sim = world->physics();
        const bool floats = findComponent(world->object(self), "Water");
        for (auto i : in) {
            if (floats || i == player || world->object(i).body != Body::Dynamic || world->hidden().contains(i))
                continue;
            const auto box = sim.box(i);
            if (!box)
                continue;
            const float half = std::max(.05f, std::abs(box->axes[0].y) + std::abs(box->axes[1].y) + std::abs(box->axes[2].y)), mass = world->object(i).mass;
            const float part = std::clamp((top - (box->center.y - half)) / (2 * half), 0.f, 1.f);
            sim.impulse(i, Vec3{0, 9.81f * lift * part * mass * dt, 0} - sim.velocity(i) * (mass * part * std::min(1.f, 2 * dt)));
        }
        auto* walker = world->walker();
        if (!walker || !in.contains(player))
            return;
        const float deep = world->water(walker->feet()).value_or(top) - walker->feet().y;
        if (deep < 1.1f)
            return;
        const float gravity = world->stride().gravity;
        world->boost({.6f, .6f, 1, 1});
        if (world->held(Act::Jump) && deep < 1.5f)
            return world->launch(.9f);
        world->launch(gravity * dt * dt / 2);
        const float dive = length(world->way()) > 0 ? world->aim().y * dot(unit(world->way()), unit(flat(world->aim()))) : 0;
        const float up = world->held(Act::Jump) ? speed : dive < -.3f ? dive * speed : std::clamp(deep - 1.3f, -1.f, 1.f);
        world->carry({0, up, 0});
    }
};
Script script({"WaterVolumeComponent",
               "Dynamic objects float in this trigger, and the player swims. A Water on the same object gives it waves. Space goes up. Look down and go ahead to dive",
               {{"lift", 1.6f, 0, 20, false, "More than 1: things float. Less: they sink slowly"},
                {"speed", 2, .1f, 20, false, "Meters per second that the player goes up and down"}},
               ComponentType::Needs::Solid,
               makeBehaviour<Code>});
}
