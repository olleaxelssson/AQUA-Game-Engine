#include <engine/component.hpp>
#include <engine/math.hpp>
using namespace engine;
namespace {
struct Code : Behaviour {
    float push, up, seconds, left = 0;
    Vec3 way;
    explicit Code(const Component& c) : push(c.values.at("push")), up(c.values.at("up")), seconds(c.values.at("seconds")) {}
    void hurt(size_t who, float amount, Vec3 from) override {
        const bool me = who == player && isPlayer(world->object(self));
        if (amount <= 0 || (who != self && !me))
            return;
        way = unit(world->ground((me ? world->middle() : world->position(self)) - from), {0, 0, 0});
        const float high = world->plane() == Plane::Above ? 0 : up;
        if (me) {
            left = seconds;
            if (high > 0)
                world->launch(high * high / 36);
        } else if (auto& o = world->object(self); o.body == Body::Dynamic)
            world->physics().impulse(self, (way * push + Vec3{0, high, 0}) * o.mass);
        else
            left = seconds;
    }
    void update(float dt) override {
        if (left <= 0)
            return;
        const auto speed = way * (push * left / seconds);
        left -= dt;
        if (isPlayer(world->object(self)))
            return world->carry(speed);
        const auto& t = world->object(self).transform;
        if (length(speed) > 0 && !world->physics().raycast(t.position, speed, .6f, 0xffff, self))
            world->move(self, t.position + speed * dt, t.rotation);
    }
};
Script script({"KnockbackComponent",
               "Hits push this object away. On the object with CharacterMovementComponent it is for the player",
               {{"push", 8, 0, 200, false, "Meters per second at the start"},
                {"up", 3, 0, 100, false, "The same, up. For the player and dynamic objects"},
                {"seconds", .25f, .02f, 10, false, "How long, when it is not dynamic"}},
               ComponentType::Needs::Nothing,
               makeBehaviour<Code>});
}
