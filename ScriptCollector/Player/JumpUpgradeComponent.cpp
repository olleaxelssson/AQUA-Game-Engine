#include <engine/component.hpp>
#include <engine/math.hpp>
using namespace engine;
namespace {
struct Code : Behaviour {
    float gain, most;
    std::string name;
    explicit Code(const Component& c) : gain(c.values.at("gain")), most(c.values.at("most")), name(c.text) {}
    void start() override {
        if (name.empty())
            throw std::runtime_error("write the name of the number");
    }
    void update(float) override { world->boost({1, 1, std::max(0.f, 1 + gain * std::clamp(world->kept(name), 0.f, most)), 1}); }
};
Script script({.name = "JumpUpgradeComponent",
               .help = "The player jumps higher with each one of a kept number: springs, feathers or levels. Text: the name of the number",
               .fields = {{"gain", .25f, -1, 10, false, "The part that one of them adds"},
                          {"most", 10, 1, 1000, false, "More than this many do not count"}},
               .make = makeBehaviour<Code>,
               .text = true});
}
