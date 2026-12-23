#include <engine/component.hpp>
#include <engine/flat.hpp>
#include <engine/math.hpp>
using namespace engine;
namespace {
struct Code : Behaviour {
    float seconds, drop, damage, homing, age = 0;
    int bounces, left = 0;
    bool hit = false;
    explicit Code(const Component& c) : seconds(c.values.at("seconds")), drop(c.values.at("drop")), damage(c.values.at("damage")), homing(c.values.at("homing") * pi / 180), bounces(int(c.values.at("bounces"))) {}
    void start() override {
        if (world->object(self).body != Body::Dynamic)
            throw std::runtime_error("its body must be Dynamic");
        world->show(self, false);
    }
    void touch(size_t other, bool begin) override {
        if (!begin || hit || world->hidden().contains(self))
            return;
        if (left > 0 && other != player && world->object(other).body == Body::Fixed && !findComponent(world->object(other), "HealthComponent"))
            return void(left--);
        hit = true;
        if (other != player)
            world->hurt(other, damage, world->position(self));
    }
    void update(float dt) override {
        if (world->hidden().contains(self)) {
            age = 0, hit = false, left = bounces;
            return;
        }
        age += dt;
        if (world->plane() != Plane::Above)
            world->physics().impulse(self, {0, 9.81f * dt * (1 - drop) * world->object(self).mass, 0});
        auto& flags = findComponent(world->object(self), "ProjectileComponent")->values;
        if (auto* walker = world->walker(); walker && !hit && !(flags.contains("mine") && flags.at("mine") > 0)) {
            auto way = world->position(self) - walker->feet();
            const float tall = world->plane() == Plane::None ? 1.75f : world->plane() == Plane::Side ? 1.f : 0.f;
            way.y -= std::clamp(way.y, 0.f, tall);
            if (length(way) < .45f)
                hit = true, world->hurt(player, damage, world->position(self));
        }
        if (homing > 0 && !hit) {
            const auto at = world->position(self), now = world->physics().velocity(self);
            std::optional<Vec3> to;
            if (!(flags.contains("mine") && flags.at("mine") > 0)) {
                if (world->walker())
                    to = world->middle();
            } else
                for (auto& [i, far] : world->around(at, 40))
                    if (findComponent(world->object(i), "HealthComponent") && dot(unit(world->position(i) - at), unit(now)) > .3f) {
                        to = world->position(i);
                        break;
                    }
            if (to && length(now) > .1f) {
                const auto old = unit(now), want = unit(*to - at);
                const float angle = std::acos(std::clamp(dot(old, want), -1.f, 1.f));
                const auto next = angle < .001f ? want : unit(mix(old, want, std::min(1.f, homing * dt / angle)));
                world->physics().impulse(self, (next * length(now) - now) * world->object(self).mass);
            }
        }
        if (hit || age > seconds)
            world->show(self, false);
    }
};
Script script({"ProjectileComponent",
               "Something that WeaponComponent fires. It hides until then, and goes away when it hits. HealthComponent, DestructibleComponent and the player feel it, but not the one who fired",
               {{"seconds", 3, .1f, 600, false, "Then it goes away"},
                {"drop", 0, 0, 1, false, "0: it flies straight. 1: it falls like a ball"},
                {"damage", 20, 0, 100000, false, "Health that it takes"},
                {"bounces", 0, 0, 100, true, "Walls that it jumps off first. Give its body a high Bounce"},
                {"homing", 0, 0, 3600, false, "Degrees per second that it turns to its target"}},
               ComponentType::Needs::Solid,
               makeBehaviour<Code>});
}
