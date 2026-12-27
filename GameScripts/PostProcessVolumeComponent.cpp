#include <engine/component.hpp>
#include <engine/math.hpp>
using namespace engine;
namespace {
struct Code : Behaviour {
    float light, fog, color, contrast, warmth, corners, reach, edge, fade, now = 0;
    int channel;
    explicit Code(const Component& c)
        : light(c.values.at("light")), fog(c.values.at("fog")), color(c.values.at("color")), contrast(c.values.at("contrast")), warmth(c.values.at("warmth")),
          corners(c.values.at("corners")), reach(c.values.at("reach")), edge(c.values.at("edge")), fade(c.values.at("fade")), channel(int(c.values.at("channel"))) {}
    void update(float dt) override {
        float to = !channel || world->on(channel) ? 1.f : 0.f;
        if (reach > 0) {
            const float inside = world->walker() ? reach - length(world->middle() - world->position(self)) : 0;
            to *= inside <= 0 ? 0 : edge > 0 ? std::min(inside / edge, 1.f) : 1;
        }
        now += std::clamp(to - now, -dt / fade, dt / fade);
        if (now > 0) {
            const float part = ease(now);
            world->mood(mix(1.f, light, part), fog * part), world->tone(mix(1.f, color, part), mix(1.f, contrast, part), warmth * part, corners * part);
        }
    }
};
Script script({"PostProcessVolumeComponent",
               "Gives a place its own look: brightness, fog, colors, contrast, warmth and dark corners. Near this object, or while a channel is on: a cave, a swamp or a dream",
               {{"light", 1, .05f, 20, false, "Times the brightness"},
                {"fog", 0, 0, 1, false, "More fog, for each meter. .05 is thick"},
                {"reach", 0, 0, 100000, false, "Meters. 0: everywhere"},
                {"fade", 1.5f, .01f, 600, false, "Seconds to come and go"},
                {"channel", 0, 0, 64, true, "Only while this channel is on. 0: always"},
                {"color", 1, 0, 4, false, "Times how strong the colors are. 0: gray"},
                {"contrast", 1, 0, 4, false, "Times the contrast"},
                {"warmth", 0, -1, 1, false, "Below 0: colder, bluer. Above 0: warmer"},
                {"corners", 0, 0, 1, false, "How much darker the corners are"},
                {"edge", 0, 0, 100000, false, "The last meters of reach, in which the look comes step by step as the player walks in. 0: all at once"}},
               ComponentType::Needs::Nothing,
               makeBehaviour<Code>});
}
