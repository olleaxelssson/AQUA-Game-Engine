#include <engine/component.hpp>
#include <engine/math.hpp>
using namespace engine;
namespace {
struct Code : Behaviour {
    float x, y, z, seconds;
    int channel;
    float part = 0;
    bool moving = false;
    Vec3 home;
    bool was = false;
    explicit Code(const Component& c)
        : x(c.values.at("x")), y(c.values.at("y")), z(c.values.at("z")), seconds(c.values.at("seconds")), channel(int(c.values.at("channel"))) {}
    void sound() {
        if (!world->object(self).sound.file.empty())
            world->play(self);
    }
    bool went() {
        const bool now = world->on(channel);
        return now != std::exchange(was, now) && now;
    }
    void start() override { home = world->object(self).transform.position; }
    void update(float dt) override {
        if (went() && part <= 0)
            moving = true, sound();
        if (!moving)
            return;
        part = std::min(1.f, part + dt / seconds), moving = part < 1;
        world->move(self, home + Vec3{x, y, z} * ease(part), world->object(self).transform.rotation);
    }
    std::vector<float> save() const override { return {part, float(moving), float(was)}; }
    void load(const std::vector<float>& v) override { part = v.at(0), moving = v.at(1) > 0, was = v.at(2) > 0; }
};
Script script({"SlideAwayComponent",
               "Slides away once when a channel goes on, and stays there: a secret door, a wall or a lid",
               {{"x", 0, -1000, 1000, false, "Meters"},
                {"y", -3, -1000, 1000, false, "Meters"},
                {"z", 0, -1000, 1000, false, "Meters"},
                {"seconds", 2, .05f, 600, false, "For the way"},
                {"channel", 1, 1, 64, true, "When this channel goes on"}},
               ComponentType::Needs::Still,
               makeBehaviour<Code>});
}
