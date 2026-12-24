#include <engine/component.hpp>
#include <engine/math.hpp>
using namespace engine;
namespace {
struct Code : Behaviour {
    float seconds;
    int first, channel;
    float left = 0;
    bool before = false;
    bool sent = false;
    explicit Code(const Component& c) : seconds(c.values.at("seconds")), first(int(c.values.at("first"))), channel(int(c.values.at("channel"))) {}
    void tell(bool now) {
        if (channel && now != sent)
            world->send(channel, sent = now);
    }
    void update(float dt) override {
        const bool now = world->on(first);
        if (now && !std::exchange(before, now))
            left = seconds;
        before = now;
        tell(left > 0);
        left -= dt;
    }
    std::vector<float> save() const override { return {float(before), left, float(sent)}; }
    void load(const std::vector<float>& v) override { before = v.at(0) > 0, left = v.at(1), tell(v.at(2) > 0); }
};
Script script({"PulseGateComponent",
               "On for a short time each time that another channel goes on, however long that one stays on",
               {{"first", 1, 1, 64, true, "The other channel"},
                {"seconds", .2f, .02f, 3600, false, "How long"},
                {"channel", 2, 0, 64, true, "On for that time"}},
               ComponentType::Needs::Nothing,
               makeBehaviour<Code>});
}
