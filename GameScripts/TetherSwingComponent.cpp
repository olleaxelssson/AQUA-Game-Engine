#include <engine/component.hpp>
#include <engine/math.hpp>
using namespace engine;
namespace {
struct Code : Behaviour {
    float reach, long_ = 0;
    bool holds = false, flies = false, jumped = true;
    Vec3 speed;
    Particles rope;
    explicit Code(const Component& c) : reach(c.values.at("reach")) {}
    void update(float dt) override {
        rope.all.clear();
        const bool jump = world->held(Act::Jump), hop = !std::exchange(jumped, jump) && jump;
        auto* walker = world->walker();
        if (!walker || world->riding() || world->plane() == Plane::Above) {
            holds = flies = false;
            return;
        }
        const auto hook = world->position(self), at = world->middle();
        const float gravity = world->stride().gravity;
        if (flies) {
            if (walker->grounded() || length(speed) < .5f || world->used(Act::Use))
                flies = false;
            speed = speed * std::exp(-.5f * dt);
            world->carry(speed);
            return;
        }
        if (!holds) {
            const float far = length(hook - at);
            if (far > reach || hook.y < at.y + 1 || world->physics().raycast(at, hook - at, std::max(far - .6f, .01f), 0xffff, self))
                return;
            if (world->use(Act::Use, "Swing", far))
                holds = true, long_ = std::max(1.f, far * .9f), speed = world->way();
            return;
        }
        if (world->use(Act::Use, "", -1) || hop) {
            holds = false, flies = true;
            world->launch((hop ? .5f : 0) + std::max(0.f, speed.y) * std::max(0.f, speed.y) / (2 * gravity));
            speed = flat(speed);
            return;
        }
        world->boost({.02f, .02f, 1, 1});
        if (length(world->way()) > 0)
            speed += unit(world->ground(world->way())) * (3 * dt);
        speed.y -= gravity * dt;
        auto to = at + speed * dt;
        if (const auto way = to - hook; length(way) > long_)
            to = hook + unit(way) * long_;
        speed = (to - at) * (1 / dt);
        if (length(speed) > 30)
            speed = unit(speed) * 30;
        world->launch(gravity * dt * dt / 2);
        world->carry(speed);
        addLine(rope, at + Vec3{0, .5f, 0}, hook, {.35f, .25f, .15f}, .05f);
    }
    const Particles* particles() override { return &rope; }
};
Script script({"TetherSwingComponent",
               "The player swings on a rope from this object. E takes it, and E or a jump lets go",
               {{"reach", 9, 1, 100, false, "Meters"}},
               ComponentType::Needs::Nothing,
               makeBehaviour<Code>});
}
