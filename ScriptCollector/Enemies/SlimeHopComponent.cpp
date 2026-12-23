#include <engine/component.hpp>
#include <engine/math.hpp>
using namespace engine;
namespace {
struct Code : Behaviour {
    float hop, height, seconds, rest, sees, damage;
    float time = 0;
    bool hops = false;
    Vec3 from, to, full;
    explicit Code(const Component& c)
        : hop(c.values.at("hop")), height(c.values.at("height")), seconds(c.values.at("seconds")), rest(c.values.at("rest")), sees(c.values.at("sees")), damage(c.values.at("damage")) {}
    float away() const { return world->walker() ? length(world->middle() - world->position(self)) : 1e9f; }
    void sound() {
        if (!world->object(self).sound.file.empty())
            world->play(self);
    }
    void start() override {
        if (world->object(self).parent >= 0)
            throw std::runtime_error("it must have no parent");
        full = world->object(self).transform.scale;
    }
    void update(float dt) override {
        auto t = world->object(self).transform;
        time += dt;
        if (!hops) {
            const float low = .3f * std::max(0.f, 1 - time / .25f);
            world->resize(self, {full.x * (1 + low / 2), full.y * (1 - low), full.z * (1 + low / 2)});
            if (time < rest || away() > sees)
                return;
            const auto way = world->ground(world->middle() - t.position);
            const auto step = unit(way) * std::min(hop, length(way));
            from = to = t.position, time = 0, hops = true;
            if (length(step) > .05f && !world->physics().raycast(from, step, length(step) + .4f, 0xffff, self))
                to = from + step;
            if (world->plane() == Plane::None)
                t.rotation.y = -yawOf(way);
        }
        const float part = std::min(1.f, time / seconds);
        world->move(self, mix(from, to, part) + Vec3{0, world->plane() == Plane::Above ? 0 : height * 4 * part * (1 - part), 0}, t.rotation);
        if (part < 1)
            return;
        hops = false, time = 0, sound();
        if (away() < 1.3f)
            world->hurt(player, damage, from);
    }
};
Script script({"SlimeHopComponent",
               "Hops to the player and gets flat on landing: a slime, a frog or a living box",
               {{"hop", 2, .1f, 100, false, "Meters of one hop"},
                {"height", 1, 0, 100, false, "Meters up"},
                {"seconds", .5f, .05f, 60, false, "In the air"},
                {"rest", .7f, 0, 60, false, "On the ground"},
                {"sees", 12, .1f, 1000, false, "Meters"},
                {"damage", 10, 0, 100000, false, "Health that it takes when it lands on the player"}},
               ComponentType::Needs::Still,
               makeBehaviour<Code>});
}
