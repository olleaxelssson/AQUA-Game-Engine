#include <engine/component.hpp>
#include <engine/math.hpp>
using namespace engine;
namespace {
struct Code : Behaviour {
    float from, to, fog;
    explicit Code(const Component& c) : from(c.values.at("from")), to(c.values.at("to")), fog(c.values.at("fog")) {}
    void update(float) override {
        const float hour = world->air().hour;
        if (hour < 0)
            return;
        const float all = std::fmod(to - from + 24, 24.f), now = std::fmod(hour - from + 24, 24.f);
        if (all > 0 && now < all)
            world->mood(1, fog * std::sin(now / all * pi));
    }
};
Script script({"MorningFogComponent",
               "Fog between two hours, thickest in the middle of them. The level needs a Day",
               {{"from", 4, 0, 24, false, "The hour when it comes"},
                {"to", 9, 0, 24, false, "The hour when it is gone"},
                {"fog", .03f, 0, 1, false, "More fog for each meter. .05 is thick"}},
               ComponentType::Needs::Nothing,
               makeBehaviour<Code>});
}
