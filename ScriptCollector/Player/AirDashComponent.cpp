#include <engine/component.hpp>
#include <engine/math.hpp>
using namespace engine;
namespace {
struct Code : Behaviour {
    float speed, seconds;
    int times;
    float left = 0;
    int done = 0;
    Vec3 way;
    bool down = true;
    explicit Code(const Component& c) : speed(c.values.at("speed")), seconds(c.values.at("seconds")), times(int(c.values.at("times"))) {}
    void sound() {
        if (!world->object(self).sound.file.empty())
            world->play(self);
    }
    bool pressed(Act act) {
        const bool now = world->held(act);
        return !std::exchange(down, now) && now;
    }
    void update(float dt) override {
        auto* walker = world->walker();
        if (!walker)
            return;
        if (walker->grounded())
            done = 0;
        if (pressed(Act::Dash) && !walker->grounded() && done < times)
            done++, left = seconds, way = unit(world->ground(length(world->way()) > 0 ? world->way() : world->aim())), sound();
        if (left <= 0)
            return;
        left -= dt;
        world->carry(way * speed), world->launch(0);
    }
};
Script script({"AirDashComponent",
               "Q in the air throws the player ahead, once until the next landing",
               {{"speed", 14, 1, 200, false, "Meters per second"},
                {"seconds", .2f, .02f, 10, false, "How long"},
                {"times", 1, 1, 100, true, "How often in one jump"}},
               ComponentType::Needs::Nothing,
               makeBehaviour<Code>});
}
