#include <engine/component.hpp>
#include <engine/math.hpp>
using namespace engine;
namespace {
struct Code : Behaviour {
    float low, high, glow;
    std::string name;
    explicit Code(const Component& c) : low(c.values.at("low")), high(c.values.at("high")), glow(c.values.at("glow")), name(c.text) {}
    void start() override {
        if (name.empty())
            throw std::runtime_error("write the name of the number");
    }
    void update(float) override {
        const float part = low == high ? 1 : std::clamp((world->kept(name) - low) / (high - low), 0.f, 1.f);
        world->tint(self, {{std::min(1.f, 2 - 2 * part), std::min(1.f, 2 * part), .15f}, .85f, glow});
    }
};
Script script({.name = "ColorByNumberComponent",
               .help = "Goes from one color to another with a kept number: green to red for health, or a lamp for fuel. Text: the name of the number",
               .fields = {{"low", 0, -1000000, 1000000, false, "The number for red"},
                          {"high", 100, -1000000, 1000000, false, "The number for green"},
                          {"glow", .4f, 0, 50, false, "How much it shines"}},
               .make = makeBehaviour<Code>,
               .text = true});
}
