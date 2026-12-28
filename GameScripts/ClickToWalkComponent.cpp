#include <engine/component.hpp>
#include <engine/log.hpp>
#include <engine/math.hpp>
#include <engine/navigation.hpp>
using namespace engine;
namespace {
struct Code : Behaviour {
    std::vector<Vec3> route;
    size_t next = 0;
    Vec3 asked{}, was{};
    float still = 0; // Seconds without a way ahead.
    bool held = false;
    explicit Code(const Component&) {}
    void start() override {
        if (world->plane() != Plane::None)
            throw std::runtime_error("it is for 3D levels");
        if (world->navigation()->maps().empty())
            warn("ClickToWalk", "The level has no Navigation, so a click does nothing");
    }
    std::optional<Physics::Hit> seen(Vec3 from, Vec3 way) { // Through walls that nobody sees, but not through such floors.
        for (int i = 0; i < 16; i++) {
            const auto hit = world->physics().raycast(from, way, 1000);
            if (!hit || hit->normal.y >= .6f || (world->object(hit->object).visible && !world->hidden().contains(hit->object)))
                return hit;
            from = hit->point + unit(way) * .02f;
        }
        return {};
    }
    void stop() { route.clear(), asked = {}; }
    void click(const Pointer& p) {
        auto hit = seen(p.from, p.way);
        if (hit && hit->normal.y < .6f) // A wall: to the ground before it.
            hit = seen(hit->point + hit->normal * .4f, {0, -1, 0});
        if (!hit)
            return;
        stop(), next = 1, still = 0;
        for (auto& point : world->navigation()->route(world->walker()->feet(), hit->point).points)
            route.push_back(point.at);
    }
    void update(float dt) override {
        world->cursor();
        if (!world->walker())
            return;
        const auto& p = world->pointer();
        const bool now = p && p->held;
        if (now && !std::exchange(held, now))
            click(*p);
        held = now;
        const auto way = world->way(), feet = world->walker()->feet();
        if (length(asked) > 0 && length(way) > .001f && dot(unit(way), asked) < .99f) // The keys.
            stop();
        while (next < route.size() && length(flat(route[next] - feet)) < (next + 1 < route.size() ? .2f : .1f))
            next++;
        still = length(flat(feet - was)) < .2f * dt ? still + dt : 0, was = feet;
        if (next >= route.size() || still > .7f)
            return stop();
        world->go(asked = unit(flat(route[next] - feet)));
    }
};
Script script({"ClickToWalkComponent",
               "The player walks to the place on the ground that you click, around what is in the way. The keys also walk, and stop it. Needs Navigation in the level, and a fixed camera",
               {},
               ComponentType::Needs::Nothing,
               makeBehaviour<Code>});
}
