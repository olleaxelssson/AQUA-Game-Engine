#include <engine/component.hpp>
#include <engine/math.hpp>
using namespace engine;
namespace {
struct Code : Behaviour {
    float light, fog, reach, fade, now = 0;
    int channel;
    explicit Code(const Component& c)
        : light(c.values.at("light")), fog(c.values.at("fog")), reach(c.values.at("reach")), fade(c.values.at("fade")), channel(int(c.values.at("channel"))) {}
    void update(float dt) override {
        const bool on = (!channel || world->on(channel)) && (reach <= 0 || (world->walker() && length(world->middle() - world->position(self)) < reach));
        now = std::clamp(now + (on ? dt : -dt) / fade, 0.f, 1.f);
        if (now > 0)
            world->mood(mix(1.f, light, ease(now)), fog * ease(now));
    }
};
Script script({"PostProcessVolumeComponent",
               "Makes the picture darker or brighter, or foggy, near this object or while a channel is on: a cave, a swamp or a dream",
               {{"light", 1, .05f, 20, false, "Times the brightness"},
                {"fog", 0, 0, 1, false, "More fog, for each meter. .05 is thick"},
                {"reach", 0, 0, 100000, false, "Meters. 0: everywhere"},
                {"fade", 1.5f, .01f, 600, false, "Seconds to come and go"},
                {"channel", 0, 0, 64, true, "Only while this channel is on. 0: always"}},
               ComponentType::Needs::Nothing,
               makeBehaviour<Code>});
}
