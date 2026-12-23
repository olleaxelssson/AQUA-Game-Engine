#include <engine/component.hpp>
#include <engine/math.hpp>
using namespace engine;
namespace {
struct Code : Behaviour {
    int first, second, channel;
    bool sent = false;
    explicit Code(const Component& c) : first(int(c.values.at("first"))), second(int(c.values.at("second"))), channel(int(c.values.at("channel"))) {}
    void tell(bool now) {
        if (channel && now != sent)
            world->send(channel, sent = now);
    }
    void update(float) override {
        if (world->on(second))
            tell(false);
        else if (world->on(first))
            tell(true);
    }
    std::vector<float> save() const override { return {float(sent)}; }
    void load(const std::vector<float>& v) override { tell(v.at(0) > 0); }
};
Script script({"LatchGateComponent",
               "One channel turns it on and another turns it off. In between it stays as it is",
               {{"first", 1, 1, 64, true, "This channel turns it on"},
                {"second", 2, 1, 64, true, "This channel turns it off, also when both are on"},
                {"channel", 3, 0, 64, true, "On from the first until the second"}},
               ComponentType::Needs::Nothing,
               makeBehaviour<Code>});
}
