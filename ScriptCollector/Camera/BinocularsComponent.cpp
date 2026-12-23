#include <engine/component.hpp>
#include <engine/math.hpp>
using namespace engine;
namespace {
struct Code : Behaviour {
    float times;
    int steps;
    Act key;
    int step = 0;
    float now = 1;
    bool down = true;
    explicit Code(const Component& c) : times(c.values.at("times")), steps(int(c.values.at("steps"))), key(Act(int(c.values.at("key")))) {}
    void sound() {
        if (!world->object(self).sound.file.empty())
            world->play(self);
    }
    bool pressed(Act act) {
        const bool now = world->held(act);
        return !std::exchange(down, now) && now;
    }
    void start() override {
        if (world->plane() != Plane::None)
            throw std::runtime_error("it is for 3D levels");
    }
    void update(float dt) override {
        if (pressed(key))
            step = (step + 1) % (steps + 1), sound();
        now += (std::pow(times, float(step)) - now) * approach(12, dt);
        if (now > 1.01f)
            world->zoom(now);
    }
};
Script script({"BinocularsComponent",
               "Each press of a key brings the view one step nearer. After the last it is as before",
               {{"times", 2.5f, 1.1f, 20, false, "Times nearer with each step"},
                {"steps", 2, 1, 10, true, "How many steps"},
                {"key", 5, 0, 6, true, "The key of the player", "Use\0Attack\0Jump\0Dash\0Reload\0Aim\0Crouch\0"}},
               ComponentType::Needs::Nothing,
               makeBehaviour<Code>});
}
