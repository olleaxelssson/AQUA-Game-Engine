#include <engine/component.hpp>
#include <engine/math.hpp>
using namespace engine;
namespace {
struct Code : Behaviour {
    float reach, ready, seconds, height, damage, rest;
    float time = 0;
    int step = 0;
    Vec3 from, to, full;
    explicit Code(const Component& c)
        : reach(c.values.at("reach")), ready(c.values.at("ready")), seconds(c.values.at("seconds")), height(c.values.at("height")), damage(c.values.at("damage")), rest(c.values.at("rest")) {}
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
        if (step == 0) {
            if (away() > reach || time < rest)
                return;
            step = 1, time = 0;
        }
        if (step == 1) {
            const float low = 1 - .35f * std::min(1.f, time / ready);
            world->resize(self, {full.x, full.y * low, full.z});
            if (!world->walker())
                return;
            if (world->plane() == Plane::None)
                t.rotation.y = -yawOf(world->middle() - t.position);
            world->move(self, t.position, t.rotation);
            if (time < ready)
                return;
            from = t.position, to = from + world->ground(world->middle() - from);
            if (length(to - from) > .1f && world->physics().raycast(from, to - from, length(to - from), 0xffff, self))
                to = from;
            step = 2, time = 0, sound();
            return world->resize(self, full);
        }
        const float part = std::min(1.f, time / seconds);
        world->move(self, mix(from, to, part) + Vec3{0, world->plane() == Plane::Above ? 0 : height * 4 * part * (1 - part), 0}, t.rotation);
        if (part < 1)
            return;
        if (away() < 1.6f)
            world->hurt(player, damage, from);
        step = 0, time = 0;
    }
};
Script script({"LeapAttackComponent",
               "Waits, gets low, and jumps at the player: a spider, a cat or a slime",
               {{"reach", 6, .5f, 1000, false, "Meters from which it jumps"},
                {"ready", .5f, .01f, 60, false, "Seconds that it gets low first"},
                {"seconds", .5f, .05f, 60, false, "For the jump"},
                {"height", 1.5f, 0, 100, false, "Meters up"},
                {"damage", 20, 0, 100000, false, "Health that it takes"},
                {"rest", 2, 0, 600, false, "Seconds until the next jump"}},
               ComponentType::Needs::Still,
               makeBehaviour<Code>});
}
