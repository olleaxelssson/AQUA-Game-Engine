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
    void update(float) override { tell(world->on(first) != world->on(second)); }
    std::vector<float> save() const override { return {float(sent)}; }
    void load(const std::vector<float>& v) override { tell(v.at(0) > 0); }
};
Script script({"XorGateComponent",
               "On while only one of two channels is on, but not both: two switches for one lamp",
               {{"first", 1, 1, 64, true, "The first channel"},
                {"second", 2, 1, 64, true, "The second channel"},
                {"channel", 3, 0, 64, true, "On while only one of them is on"}},
               ComponentType::Needs::Nothing,
               makeBehaviour<Code>});
}
