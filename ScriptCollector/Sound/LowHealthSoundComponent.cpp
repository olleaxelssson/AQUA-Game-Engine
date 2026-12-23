#include <engine/component.hpp>
#include <engine/math.hpp>
using namespace engine;
namespace {
struct Code : Behaviour {
    float from, fade;
    float now = -1;
    explicit Code(const Component& c) : from(c.values.at("from")), fade(c.values.at("fade")) {}
    void start() override {
        if (auto& s = world->object(self).sound; s.file.empty() || !s.loop)
            throw std::runtime_error("give the object a Sound with Loop");
    }
    void update(float dt) override {
        const float health = world->kept("health", from), to = health > 0 && health < from ? 1 - .7f * health / from : 0;
        if (now < 0)
            now = 0, world->play(self, 0.001f);
        const float before = now;
        now += std::clamp(to - now, -dt / fade, dt / fade);
        if (now != before)
            world->loudness(self, now);
    }
};
Script script({"LowHealthSoundComponent",
               "A sound that gets louder when {health} is low: a heart, or hard breathing. The Sound has Loop",
               {{"from", 35, .1f, 1000000, false, "It begins at this health"},
                {"fade", .5f, .01f, 60, false, "Seconds to come and go"}},
               ComponentType::Needs::Nothing,
               makeBehaviour<Code>});
}
