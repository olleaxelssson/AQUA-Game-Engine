#include <engine/component.hpp>
#include <engine/math.hpp>
using namespace engine;
namespace {
struct Code : Behaviour {
    float height, speed, slide, seconds, now = 1.75f, left = 0;
    bool stays, on = false, was = true;
    Vec3 way;
    explicit Code(const Component& c)
        : height(c.values.at("height")), speed(c.values.at("speed")), slide(c.values.at("slide")), seconds(c.values.at("seconds")), stays(c.values.at("stays") > 0) {}
    void start() override {
        if (world->plane() != Plane::None)
            throw std::runtime_error("it is for 3D levels");
    }
    void update(float dt) override {
        auto* walker = world->walker();
        if (!walker || world->riding()) {
            now = 1.75f, left = 0;
            return;
        }
        const bool down = world->held(Act::Crouch), press = !std::exchange(was, down) && down;
        on = stays ? on != press : down;
        left -= dt;
        const float pace = length(world->way());
        if (press && slide > 0 && walker->grounded() && pace > world->stride().speed * 1.2f)
            left = seconds, way = unit(flat(world->way()));
        now += std::clamp((on || left > 0 ? height : 1.75f) - now, -6 * dt, 6 * dt);
        now = std::min(now, walker->height() + .15f);
        if (now > 1.74f)
            return;
        world->crouch(now);
        if (left > 0)
            world->boost({.1f, .1f, 1, 1}), world->carry(way * (slide * std::sqrt(left / seconds)));
        else
            world->boost({speed, speed, 1, 1});
    }
};
Script script({"CrouchComponent",
               "The player gets low with C, and slides when that key goes down while running",
               {{"height", .9f, .7f, 1.7f, false, "Meters"},
                {"speed", .5f, .05f, 1, false, "Times the usual speed"},
                {"slide", 9, 0, 100, false, "Speed at the start of a slide, in meters per second. 0: no slide"},
                {"seconds", .8f, .1f, 10, false, "How long a slide takes"},
                {"stays", 0, 0, 1, true, "One press goes down and the next one up. Off: hold the key"}},
               ComponentType::Needs::Nothing,
               makeBehaviour<Code>});
}
