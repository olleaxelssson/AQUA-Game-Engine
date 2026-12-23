#include <engine/component.hpp>
#include <engine/math.hpp>
using namespace engine;
namespace {
struct Code : Behaviour {
    float times, seconds;
    int channel, burst;
    float part = 0;
    Vec3 full;
    bool sent = false;
    explicit Code(const Component& c)
        : times(c.values.at("times")), seconds(c.values.at("seconds")), channel(int(c.values.at("channel"))), burst(int(c.values.at("burst"))) {}
    void sound() {
        if (!world->object(self).sound.file.empty())
            world->play(self);
    }
    void tell(bool now) {
        if (burst && now != sent)
            world->send(burst, sent = now);
    }
    void start() override { full = world->object(self).transform.scale; }
    void update(float dt) override {
        if (part >= 1 || !world->on(channel))
            return;
        part = std::min(1.f, part + dt / seconds);
        world->resize(self, full * (mix(1.f, times, part) + .02f * std::sin(part * 200) * part));
        if (part >= 1)
            sound(), world->show(self, false), tell(true);
    }
    std::vector<float> save() const override { return {part, float(sent)}; }
    void load(const std::vector<float>& v) override { part = v.at(0); tell(v.at(1) > 0); }
};
Script script({"InflateBurstComponent",
               "Gets larger while a channel is on, until it bursts: a balloon or a pump. On bursting a channel goes on",
               {{"times", 2.5f, 1.01f, 100, false, "Times its size when it bursts"},
                {"seconds", 4, .1f, 600, false, "Until then"},
                {"channel", 1, 1, 64, true, "While this channel is on"},
                {"burst", 0, 0, 64, true, "On when it bursts. 0: none"}},
               ComponentType::Needs::Still,
               makeBehaviour<Code>});
}
