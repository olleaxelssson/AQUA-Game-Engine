#include <engine/component.hpp>
#include <engine/flat.hpp>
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
    bool held = false, dashed = true;
    explicit Code(const Component&) {}
    void start() override {
        if (world->plane() != Plane::None)
            throw std::runtime_error("it is for 3D levels");
        if (world->navigation()->maps().empty())
            warn("ClickToWalk", "The level has no Navigation, so a click does nothing");
    }
    std::optional<size_t> goal; // The thing to go to.
    bool uses = false, ready = false; // uses: and press Use there. ready: a click waits until picked() is of this place.
    float turning = 0, since = 9, down = 0, wait = 0; // since: the mark on the ground is so old.
    size_t last = size_t(-1); // The thing of the button for the next one.
    Vec3 mark{};
    void stop() { route.clear(), asked = {}, goal.reset(), turning = 0; }
    void walkTo(Vec3 to) {
        next = 1, still = 0;
        for (auto& point : world->navigation()->route(world->walker()->feet(), to).points)
            route.push_back(point.at);
    }
    bool takes(size_t object) const { return !findComponent(world->object(object), "HighlightComponent"); } // The click is for a script there, and not to go there.
    void goTo(size_t object, bool use) { stop(), goal = object, uses = use, walkTo(world->position(object)); }
    void click(const Pointer& p) {
        auto hit = world->seen(p.from, p.way);
        if (hit && hit->normal.y < .6f) // A wall: to the ground before it.
            hit = world->seen(hit->point + hit->normal * .4f, {0, -1, 0});
        if (!hit)
            return;
        stop(), walkTo(hit->point);
        if (!route.empty())
            mark = route.back(), since = 0;
    }
    void another() { // The next thing within 12 m, for a controller.
        std::vector<size_t> all;
        for (size_t i = 0; i < world->size(); i++)
            if (findComponent(world->object(i), "HighlightComponent") && !world->hidden().contains(i) && length(world->position(i) - world->middle()) < 12)
                all.push_back(i);
        if (all.empty())
            return;
        const auto it = std::ranges::upper_bound(all, last);
        goTo(last = it == all.end() ? all.front() : *it, false);
    }
    void update(float dt) override {
        world->cursor();
        if (!world->walker())
            return;
        const auto& p = world->pointer();
        const bool now = p && p->held;
        if (std::exchange(ready, false) && p) {
            const auto thing = world->picked();
            if (!thing)
                click(*p);
            else if (!takes(*thing))
                goTo(*thing, true);
        }
        ready = now && !held;
        down = now ? down + dt : 0, wait -= dt;
        if (down > .3f && wait <= 0 && !goal && !(world->picked() && takes(*world->picked()))) // The button stays down: after the pointer.
            click(*p), wait = .15f;
        held = now;
        if (world->held(Act::Dash) && !std::exchange(dashed, true))
            another();
        dashed = world->held(Act::Dash);
        if ((since += dt) < .5f)
            world->label(mark + Vec3{0, .1f, 0}, "\xc3\x97", {1, .93f, .75f}, 34 - 28 * since);
        const auto way = world->way(), feet = world->walker()->feet();
        if (length(asked) > 0 && length(way) > .001f && dot(unit(way), asked) < .99f) // The keys.
            stop();
        if (goal && uses && (turning > 0 || world->offered(Act::Use) == goal)) { // There: turn to it, and use it.
            const auto to = flat(world->position(*goal) - feet);
            if ((turning += dt) < .25f && length(to) > .3f)
                return world->go(asked = unit(to));
            world->tap(Act::Use);
            return stop();
        }
        while (next < route.size() && length(flat(route[next] - feet)) < (next + 1 < route.size() ? .2f : .1f))
            next++;
        still = length(flat(feet - was)) < .2f * dt ? still + dt : 0, was = feet;
        if (next >= route.size() || still > .7f)
            return stop();
        world->go(asked = unit(flat(route[next] - feet)));
    }
};
Script script({"ClickToWalkComponent",
               "The player walks to the place on the ground that you click, around what is in the way, and goes to a thing with HighlightComponent and uses it. Q or LB goes to the next such thing. The keys also walk, and stop it. Needs Navigation in the level, and a fixed camera",
               {},
               ComponentType::Needs::Nothing,
               makeBehaviour<Code>});
}
