#include <engine/component.hpp>
#include <engine/math.hpp>
using namespace engine;
namespace {
struct Code : Behaviour {
    float speed, reach, angle, damage, again;
    Act key;
    float wait = 0;
    bool down = true;
    explicit Code(const Component& c)
        : speed(c.values.at("speed")), reach(c.values.at("reach")), angle(c.values.at("angle")), damage(c.values.at("damage")), again(c.values.at("again")), key(Act(int(c.values.at("key")))) {}
    void sound() {
        if (!world->object(self).sound.file.empty())
            world->play(self);
    }
    bool pressed(Act act) {
        const bool now = world->held(act);
        return !std::exchange(down, now) && now;
    }
    void update(float dt) override {
        wait -= dt;
        if (!pressed(key) || wait > 0 || !world->walker())
            return;
        wait = again, sound(), world->shake(.05f);
        for (auto& [i, far] : world->around(world->middle(), reach)) {
            const auto way = unit(world->position(i) - world->middle());
            auto& o = world->object(i);
            if (dot(way, world->aim()) < std::cos(angle * pi / 180))
                continue;
            if (o.body == Body::Dynamic)
                world->physics().impulse(i, (way + Vec3{0, .3f, 0}) * (speed * o.mass * (1 - .5f * far / reach)));
            if (damage > 0)
                world->hurt(i, damage, world->middle());
        }
    }
};
Script script({"ForcePushComponent",
               "A key throws away all dynamic objects in front of the player",
               {{"speed", 9, .1f, 200, false, "Meters per second"},
                {"reach", 6, .1f, 1000, false, "Meters"},
                {"angle", 45, 1, 180, false, "Degrees from the middle of the picture"},
                {"damage", 0, 0, 100000, false, "Health that it takes from all that it hits"},
                {"again", 1.5f, 0, 3600, false, "Seconds until the next time"},
                {"key", 3, 0, 6, true, "The key of the player", "Use\0Attack\0Jump\0Dash\0Reload\0Aim\0Crouch\0"}},
               ComponentType::Needs::Nothing,
               makeBehaviour<Code>});
}
