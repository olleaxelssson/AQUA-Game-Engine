#include <engine/component.hpp>
#include <engine/math.hpp>
using namespace engine;
namespace {
struct Code : Behaviour {
    float seconds, reach;
    int channel;
    std::string words;
    float left = 0;
    bool sent = false;
    explicit Code(const Component& c) : seconds(c.values.at("seconds")), reach(c.values.at("reach")), channel(int(c.values.at("channel"))), words(c.text) {}
    float away() const { return world->walker() ? length(world->middle() - world->position(self)) : 1e9f; }
    void sound() {
        if (!world->object(self).sound.file.empty())
            world->play(self);
    }
    void tell(bool now) {
        if (channel && now != sent)
            world->send(channel, sent = now);
    }
    void update(float dt) override {
        const float far = away();
        if (far < reach && world->use(Act::Use, words.empty() ? "Press" : words, far))
            left = seconds, sound();
        left = std::max(0.f, left - dt);
        tell(left > 0);
        if (left > 0) {
            const auto at = world->position(self) + Vec3{0, world->object(self).transform.scale.y / 2 + .4f, 0};
            world->bar(at, left / seconds, left > 3 ? Color{.4f, .85f, .5f} : Color{1, .4f, .3f});
        }
    }
    std::vector<float> save() const override { return {left, float(sent)}; }
    void load(const std::vector<float>& v) override { left = v.at(0); tell(v.at(1) > 0); }
};
Script script({.name = "TimedButtonComponent",
               .help = "The player presses E and a channel is on for some seconds, with a clock over the button: a race to a door",
               .fields = {{"seconds", 8, .1f, 3600, false, "How long"},
                          {"reach", 2, .1f, 100, false, "Meters from the player"},
                          {"channel", 1, 0, 64, true, "On for that time"}},
               .make = makeBehaviour<Code>,
               .text = true});
}
