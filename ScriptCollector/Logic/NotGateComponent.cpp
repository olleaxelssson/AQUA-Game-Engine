#include <engine/component.hpp>
#include <engine/math.hpp>
using namespace engine;
namespace {
struct Code : Behaviour {
    int first, channel;
    bool sent = false;
    explicit Code(const Component& c) : first(int(c.values.at("first"))), channel(int(c.values.at("channel"))) {}
    void tell(bool now) {
        if (channel && now != sent)
            world->send(channel, sent = now);
    }
    void update(float) override { tell(!world->on(first)); }
    std::vector<float> save() const override { return {float(sent)}; }
    void load(const std::vector<float>& v) override { tell(v.at(0) > 0); }
};
Script script({"NotGateComponent",
               "On while another channel is off: a lamp that goes out, or a door that closes",
               {{"first", 1, 1, 64, true, "The other channel"},
                {"channel", 2, 0, 64, true, "On while the other is off"}},
               ComponentType::Needs::Nothing,
               makeBehaviour<Code>});
}
