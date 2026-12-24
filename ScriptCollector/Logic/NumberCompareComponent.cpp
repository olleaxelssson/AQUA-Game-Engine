#include <engine/component.hpp>
#include <engine/math.hpp>
using namespace engine;
namespace {
struct Code : Behaviour {
    float value;
    int kind, channel;
    std::string name;
    bool sent = false;
    explicit Code(const Component& c) : value(c.values.at("value")), kind(int(c.values.at("kind"))), channel(int(c.values.at("channel"))), name(c.text) {}
    void tell(bool now) {
        if (channel && now != sent)
            world->send(channel, sent = now);
    }
    void start() override {
        if (name.empty())
            throw std::runtime_error("write the name of the number");
    }
    void update(float) override {
        const float now = world->kept(name);
        tell(kind == 0 ? now >= value : kind == 1 ? now < value : std::abs(now - value) < .001f);
    }
    std::vector<float> save() const override { return {float(sent)}; }
    void load(const std::vector<float>& v) override { tell(v.at(0) > 0); }
};
Script script({.name = "NumberCompareComponent",
               .help = "On while a kept number is large enough, or small enough: 10 coins, no health or a full bag. Text: the name of the number",
               .fields = {{"kind", 0, 0, 2, true, "What it looks for", "At least\0Less than\0Exactly\0"},
                          {"value", 10, -1000000, 1000000, false, "The number to compare with"},
                          {"channel", 1, 0, 64, true, "On while it is so"}},
               .make = makeBehaviour<Code>,
               .text = true});
}
