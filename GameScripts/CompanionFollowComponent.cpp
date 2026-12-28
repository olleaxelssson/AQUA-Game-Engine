#include <engine/component.hpp>
#include <engine/math.hpp>
using namespace engine;
namespace {
struct Code : Behaviour {
    float speed, stop, sees, reach, damage, every, left = 0;
    std::string names;
    std::vector<size_t> foes;
    Legs legs;
    bool away = false; // It was hidden. When it shows again, it comes in beside the player.
    explicit Code(const Component& c)
        : speed(c.values.at("speed")), stop(c.values.at("stop")), sees(c.values.at("sees")), reach(c.values.at("reach")), damage(c.values.at("damage")), every(c.values.at("every")), names(c.text) {}
    void start() override {
        for (auto& one : splitNames(names))
            for (auto i : world->find(one))
                foes.push_back(i);
        legs.start(*world, self);
    }
    void update(float dt) override {
        left -= dt;
        if (!world->walker())
            return;
        if (world->hidden().contains(self))
            return void(away = true);
        const auto at = world->position(self), home = world->middle();
        std::optional<size_t> foe;
        float best = sees;
        for (auto i : foes)
            if (!world->hidden().contains(i))
                if (const float far = length(world->position(i) - at); far < best && length(world->position(i) - home) < sees * 1.5f)
                    best = far, foe = i;
        if (foe) {
            const auto to = world->position(*foe);
            const auto close = world->around(at, reach);
            if (std::none_of(close.begin(), close.end(), [&](auto& c) { return c.first == *foe; }))
                return void(legs.go(*world, self, {to.x, world->object(self).transform.position.y, to.z}, speed, dt));
            legs.rest(*world, self);
            if (left <= 0)
                left = every, world->hurt(*foe, damage, at);
            return;
        }
        const auto feet = world->walker()->feet();
        const float far = length(world->ground(feet - at));
        const bool maps = world->navigation() && !world->navigation()->maps().empty(); // Then it also finds the player on another floor.
        if (std::exchange(away, false) || far > 40) {
            auto to = feet - unit(world->ground(world->aim())) * stop;
            if (maps)
                if (const auto way = world->navigation()->route(feet, to).points; !way.empty())
                    to = way.back().at; // Not in a wall, and not beside the floor.
            return world->move(self, to + Vec3{0, legs.above(), 0}, world->object(self).transform.rotation);
        }
        if (far > stop)
            legs.go(*world, self, {feet.x, world->plane() == Plane::Above ? feet.y : maps ? feet.y + legs.above() : world->object(self).transform.position.y, feet.z}, speed * std::clamp((far - stop) / 2, .3f, 1.f), dt);
        else
            legs.rest(*world, self);
    }
};
Script script({.name = "CompanionFollowComponent",
               .help = "Walks with the player and fights the objects with the names in the text, such as Enemy. They need HealthComponent",
               .fields = {{"speed", 5, .1f, 100, false, "Meters per second"},
                          {"stop", 2.5f, .5f, 100, false, "Meters that it stays away from the player"},
                          {"sees", 10, .1f, 1000, false, "Meters"},
                          {"reach", 1.2f, .1f, 100, false, "It hits at this distance, in meters"},
                          {"damage", 10, 0, 100000, false, "Health that one hit takes"},
                          {"every", .8f, .05f, 60, false, "Seconds between two hits"}},
               .needs = ComponentType::Needs::Still,
               .make = makeBehaviour<Code>,
               .text = true,
               .walks = true, .names = true});
}
