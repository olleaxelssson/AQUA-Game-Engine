#include <engine/component.hpp>
#include <engine/math.hpp>
using namespace engine;
namespace {
struct Code : Behaviour {
    int first, channel;
    bool before = true;
    bool sent = false;
    explicit Code(const Component& c) : first(int(c.values.at("first"))), channel(int(c.values.at("channel"))) {}
    void tell(bool now) {
        if (channel && now != sent)
            world->send(channel, sent = now);
    }
    void update(float) override {
        const bool now = world->on(first);
        if (now && !std::exchange(before, now))
            tell(!sent);
        before = now;
    }
    std::vector<float> save() const override { return {float(sent)}; }
    void load(const std::vector<float>& v) override { tell(v.at(0) > 0); }
};
Script script({"ToggleGateComponent",
               "Each time that a channel goes on, this one changes between on and off: a push button for a lamp",
               {{"first", 1, 1, 64, true, "The channel of the button"},
                {"channel", 2, 0, 64, true, "On after the first time, off after the next"}},
               ComponentType::Needs::Nothing,
               makeBehaviour<Code>});
}
