#include <engine/component.hpp>
#include <engine/math.hpp>
using namespace engine;
namespace {
struct Code : Behaviour {
    float speed, seconds, again, left = 0, wait = 0;
    bool safe, was = true;
    Vec3 way;
    explicit Code(const Component& c) : speed(c.values.at("speed")), seconds(c.values.at("seconds")), again(c.values.at("again")), safe(c.values.at("safe") > 0) {}
    void update(float dt) override {
        const bool down = world->held(Act::Dash), press = !std::exchange(was, down) && down;
        wait -= dt;
        if (!world->walker())
            return;
        if (press && wait <= 0) {
            way = unit(world->ground(length(world->way()) > 0 ? world->way() : world->aim()));
            left = seconds, wait = again;
            if (!world->object(self).sound.file.empty())
                world->play(self);
        }
        if (left <= 0)
            return;
        left -= dt;
        world->carry(way * speed);
        if (world->plane() != Plane::Above)
            world->launch(0);
        if (safe)
            world->protect();
    }
};
Script script({"DashComponent",
               "The player jumps quickly to the side or ahead with Q",
               {{"speed", 14, 1, 200, false, "Meters per second"},
                {"seconds", .2f, .02f, 5, false, "How long"},
                {"again", 1, 0, 600, false, "Seconds until the next one"},
                {"safe", 1, 0, 1, true, "Nothing hurts the player during it"}},
               ComponentType::Needs::Nothing,
               makeBehaviour<Code>});
}
