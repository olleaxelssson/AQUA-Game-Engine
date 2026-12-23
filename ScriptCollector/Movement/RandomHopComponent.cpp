#include <engine/component.hpp>
#include <engine/math.hpp>
using namespace engine;
namespace {
struct Code : Behaviour {
    float radius, height, every, seconds;
    float time = 0;
    Vec3 home, from, to;
    std::minstd_rand random{std::random_device{}()};
    explicit Code(const Component& c) : radius(c.values.at("radius")), height(c.values.at("height")), every(c.values.at("every")), seconds(c.values.at("seconds")) {}
    float any(float low, float high) {
        return low + (high - low) * float(random() % 10001) / 10000;
    }
    void start() override { home = from = to = world->object(self).transform.position; }
    void update(float dt) override {
        auto t = world->object(self).transform;
        if ((time += dt) >= std::max(every, seconds)) {
            time = 0, from = t.position;
            to = home + world->ground(Vec3{any(-1, 1), world->plane() == Plane::Above ? any(-1, 1) : 0, any(-1, 1)} * radius);
        }
        const float part = std::min(1.f, time / seconds);
        t.position = mix(from, to, part);
        if (world->plane() != Plane::Above)
            t.position.y += height * 4 * part * (1 - part);
        if (world->plane() == Plane::None && length(to - from) > .01f)
            t.rotation.y = -yawOf(to - from);
        world->move(self, t.position, t.rotation);
    }
};
Script script({"RandomHopComponent",
               "Hops to one place after another near its start: a frog, a flea or a toy",
               {{"radius", 3, .1f, 1000, false, "Meters around its start"},
                {"height", .8f, 0, 100, false, "Meters up"},
                {"every", 1.5f, .1f, 600, false, "Seconds between two hops"},
                {"seconds", .5f, .05f, 60, false, "For one hop"}},
               ComponentType::Needs::Still,
               makeBehaviour<Code>});
}
