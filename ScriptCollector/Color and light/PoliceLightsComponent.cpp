#include <engine/component.hpp>
#include <engine/flat.hpp>
#include <engine/math.hpp>
using namespace engine;
namespace {
struct Code : Behaviour {
    float seconds;
    int channel;
    float time = 0, full = 0;
    explicit Code(const Component& c) : seconds(c.values.at("seconds")), channel(int(c.values.at("channel"))) {}
    bool on() const { return !channel || world->on(channel); }
    void start() override {
        if (!findComponent(world->object(self), "Lamp"))
            throw std::runtime_error("give the object a Lamp");
        full = valueOf(*findComponent(world->object(self), "Lamp"), "intensity", 20);
    }
    void update(float dt) override {
        time += dt;
        const bool shines = on(), red = std::fmod(time, seconds * 2) < seconds, flash = std::fmod(time, seconds) < seconds * .7f;
        world->set(self, "Lamp", "intensity", shines && flash ? full : 0);
        world->set(self, "Lamp", "red", red ? 1.f : .1f), world->set(self, "Lamp", "green", .1f), world->set(self, "Lamp", "blue", red ? .1f : 1.f);
        if (shines && flash)
            world->tint(self, {red ? Color{1, .1f, .1f} : Color{.15f, .25f, 1}, .9f, 2});
    }
};
Script script({"PoliceLightsComponent",
               "The Lamp of this object, and its color, go from red to blue and back: a police car or an alarm",
               {{"seconds", .5f, .05f, 60, false, "For one color"},
                {"channel", 0, 0, 64, true, "Only while this channel is on. 0: always"}},
               ComponentType::Needs::Nothing,
               makeBehaviour<Code>});
}
