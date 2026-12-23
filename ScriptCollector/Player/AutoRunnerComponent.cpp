#include <engine/component.hpp>
#include <engine/math.hpp>
using namespace engine;
namespace {
struct Code : Behaviour {
    float speed, gain, most;
    int channel;
    float time = 0;
    explicit Code(const Component& c) : speed(c.values.at("speed")), gain(c.values.at("gain")), most(c.values.at("most")), channel(int(c.values.at("channel"))) {}
    bool on() const { return !channel || world->on(channel); }
    void update(float dt) override {
        if (!on() || !world->walker())
            return;
        time += dt;
        world->carry(unit(world->plane() == Plane::None ? flat(world->aim()) : Vec3{1, 0, 0}) * std::min(most, speed + gain * time));
    }
    std::vector<float> save() const override { return {time}; }
    void load(const std::vector<float>& v) override { time = v.at(0); }
};
Script script({"AutoRunnerComponent",
               "The player runs ahead all the time and only turns and jumps: an endless runner",
               {{"speed", 5, .1f, 100, false, "Meters per second at the start"},
                {"gain", .05f, 0, 10, false, "Meters per second that it gets faster, each second"},
                {"most", 12, .1f, 200, false, "Not faster than this"},
                {"channel", 0, 0, 64, true, "Only while this channel is on. 0: always"}},
               ComponentType::Needs::Nothing,
               makeBehaviour<Code>});
}
