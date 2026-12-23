#include <engine/component.hpp>
#include <engine/math.hpp>
using namespace engine;
namespace {
struct Code : Behaviour {
    float times, seconds;
    std::string name;
    float left = 0, last = 0;
    Vec3 full;
    explicit Code(const Component& c) : times(c.values.at("times")), seconds(c.values.at("seconds")), name(c.text) {}
    void start() override {
        if (name.empty())
            throw std::runtime_error("write the name of the number");
        full = world->object(self).transform.scale, last = world->kept(name);
    }
    void update(float dt) override {
        if (const float now = world->kept(name); now != std::exchange(last, now))
            left = 1;
        if (left <= 0)
            return;
        left = std::max(0.f, left - dt / seconds);
        world->resize(self, full * mix(1.f, times, left));
    }
};
Script script({.name = "PulseOnNumberComponent",
               .help = "Jumps in size when a kept number changes: a coin next to the score. Text: the name of the number",
               .fields = {{"times", 1.4f, .1f, 10, false, "Times its size"},
                          {"seconds", .25f, .02f, 60, false, "Until it has its size again"}},
               .needs = ComponentType::Needs::Still,
               .make = makeBehaviour<Code>,
               .text = true});
}
