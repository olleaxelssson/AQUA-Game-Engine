#include <engine/component.hpp>
#include <engine/math.hpp>
using namespace engine;
namespace {
struct Code : Behaviour {
    float angle, seconds, wait;
    int channel;
    float time = 0;
    Vec3 home;
    explicit Code(const Component& c) : angle(c.values.at("angle")), seconds(c.values.at("seconds")), wait(c.values.at("wait")), channel(int(c.values.at("channel"))) {}
    bool on() const { return !channel || world->on(channel); }
    void start() override { home = world->object(self).transform.rotation; }
    void update(float dt) override {
        if (!on())
            return;
        time = std::fmod(time + dt, (seconds + wait) * 2);
        const bool back = time >= seconds + wait;
        const float part = ease((back ? time - seconds - wait : time) / seconds);
        world->move(self, world->object(self).transform.position, home + Vec3{0, angle * pi / 180 * (back ? 1 - part * 2 : part * 2 - 1), 0});
    }
    std::vector<float> save() const override { return {time}; }
    void load(const std::vector<float>& v) override { time = v.at(0); }
};
Script script({"ScanSweepComponent",
               "Looks from left to right and back, with a rest at each side: a camera, a lamp or a guard",
               {{"angle", 60, 0, 180, false, "Degrees to each side"},
                {"seconds", 3, .1f, 600, false, "From one side to the other"},
                {"wait", 1, 0, 600, false, "Seconds of rest at each side"},
                {"channel", 0, 0, 64, true, "Only while this channel is on. 0: always"}},
               ComponentType::Needs::Still,
               makeBehaviour<Code>});
}
