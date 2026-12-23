#include <engine/component.hpp>
#include <engine/math.hpp>
using namespace engine;
namespace {
struct Code : Behaviour {
    float amount, seconds;
    float time = 0;
    Vec3 full;
    explicit Code(const Component& c) : amount(c.values.at("amount")), seconds(c.values.at("seconds")) {}
    void start() override { full = world->object(self).transform.scale; }
    void update(float dt) override {
        time = std::fmod(time + dt, seconds);
        const float part = time / seconds;
        const float air = part < .35f ? ease(part / .35f) : part < .45f ? 1 : 1 - ease((part - .45f) / .4f);
        world->resize(self, {full.x * (1 + amount * air), full.y * (1 + amount * air * .5f), full.z * (1 + amount * air)});
    }
    std::vector<float> save() const override { return {time}; }
    void load(const std::vector<float>& v) override { time = v.at(0); }
};
Script script({"BreathingComponent",
               "Breathes in, holds, breathes out and rests: animals, sleepers and monsters",
               {{"amount", .06f, 0, 1, false, "How much larger it gets"},
                {"seconds", 4, .2f, 600, false, "For one breath"}},
               ComponentType::Needs::Still,
               makeBehaviour<Code>});
}
