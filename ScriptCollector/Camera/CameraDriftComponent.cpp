#include <engine/component.hpp>
#include <engine/math.hpp>
using namespace engine;
namespace {
struct Code : Behaviour {
    float x, y, seconds;
    int channel;
    float time = 0;
    explicit Code(const Component& c) : x(c.values.at("x")), y(c.values.at("y")), seconds(c.values.at("seconds")), channel(int(c.values.at("channel"))) {}
    bool on() const { return !channel || world->on(channel); }
    void start() override {
        if (world->plane() != Plane::None)
            throw std::runtime_error("it is for 3D levels");
    }
    void update(float dt) override {
        if (!on())
            return;
        const float before = std::sin(time / seconds * 2 * pi);
        time += dt;
        world->turn(x * pi / 180 * dt, y * pi / 180 * (std::sin(time / seconds * 2 * pi) - before));
    }
};
Script script({"CameraDriftComponent",
               "Turns the view slowly by itself: behind a menu, a title or the last words",
               {{"x", 4, -360, 360, false, "Degrees per second to the right"},
                {"y", 0, -90, 90, false, "Degrees that it goes up and down"},
                {"seconds", 10, .1f, 3600, false, "For one time up and down"},
                {"channel", 0, 0, 64, true, "Only while this channel is on. 0: always"}},
               ComponentType::Needs::Nothing,
               makeBehaviour<Code>});
}
