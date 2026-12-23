#include <engine/component.hpp>
#include <engine/math.hpp>
using namespace engine;
namespace {
struct Code : Behaviour {
    float reach, size;
    int right, start_at, channel;
    int now = 0;
    bool sent = false;
    explicit Code(const Component& c)
        : reach(c.values.at("reach")), size(c.values.at("size")), right(int(c.values.at("right"))), start_at(int(c.values.at("start_at"))), channel(int(c.values.at("channel"))) {}
    float away() const { return world->walker() ? length(world->middle() - world->position(self)) : 1e9f; }
    void sound() {
        if (!world->object(self).sound.file.empty())
            world->play(self);
    }
    void tell(bool now) {
        if (channel && now != sent)
            world->send(channel, sent = now);
    }
    void start() override { now = start_at; }
    void update(float) override {
        const float far = away();
        if (far < reach && world->use(Act::Use, "Next digit", far))
            now = (now + 1) % 10, sound();
        if (far < reach * 5)
            world->label(world->position(self), std::to_string(now), {1, .95f, .75f}, size);
        tell(now == right);
    }
    std::vector<float> save() const override { return {float(now), float(sent)}; }
    void load(const std::vector<float>& v) override { now = int(v.at(0)); tell(v.at(1) > 0); }
};
Script script({"CodeDigitComponent",
               "A digit of a lock. E makes it one more. A channel is on while it is right: use one object for each digit, and AndGateComponent",
               {{"right", 7, 0, 9, true, "The right digit"},
                {"start_at", 0, 0, 9, true, "The digit at the start"},
                {"reach", 1.6f, .1f, 100, false, "Meters from the player"},
                {"size", 44, 4, 200, false, "Of the digit"},
                {"channel", 1, 0, 64, true, "On while it is right"}},
               ComponentType::Needs::Nothing,
               makeBehaviour<Code>});
}
