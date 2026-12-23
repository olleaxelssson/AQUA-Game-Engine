#include <engine/component.hpp>
#include <engine/math.hpp>
using namespace engine;
namespace {
struct Code : Behaviour {
    float reach, slow, fast;
    Color color;
    float time = 0;
    explicit Code(const Component& c)
        : reach(c.values.at("reach")), slow(c.values.at("slow")), fast(c.values.at("fast")), color{c.values.at("red"), c.values.at("green"), c.values.at("blue")} {}
    float away() const { return world->walker() ? length(world->middle() - world->position(self)) : 1e9f; }
    void sound() {
        if (!world->object(self).sound.file.empty())
            world->play(self);
    }
    void update(float dt) override {
        const float far = away();
        if (far > reach || world->hidden().contains(self))
            return void(time = 0);
        time += dt / mix(fast, slow, far / reach);
        if (time >= 1)
            time = 0, sound();
        if (time < .5f)
            world->tint(self, {color, .85f, 2.5f});
    }
};
Script script({"WarningBlinkComponent",
               "Blinks red, faster and faster the nearer the player is: a mine, a camera or an edge",
               {{"reach", 8, .1f, 1000, false, "Meters where it begins"},
                {"slow", 1, .05f, 60, false, "Seconds between two there"},
                {"fast", .12f, .02f, 60, false, "Seconds between two next to it"},
                {"red", 1, 0, 1, false, "Color"},
                {"green", .1f, 0, 1, false, "Color"},
                {"blue", .05f, 0, 1, false, "Color"}},
               ComponentType::Needs::Nothing,
               makeBehaviour<Code>});
}
