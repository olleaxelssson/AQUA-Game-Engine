#include <engine/component.hpp>
#include <engine/math.hpp>
using namespace engine;
namespace {
struct Code : Behaviour {
    float times, reach, angle, seconds;
    float part = 0;
    Vec3 full;
    explicit Code(const Component& c) : times(c.values.at("times")), reach(c.values.at("reach")), angle(c.values.at("angle")), seconds(c.values.at("seconds")) {}
    float away() const { return world->walker() ? length(world->middle() - world->position(self)) : 1e9f; }
    void start() override {
        if (world->plane() != Plane::None)
            throw std::runtime_error("it is for 3D levels");
        full = world->object(self).transform.scale;
    }
    void update(float dt) override {
        const float before = part;
        const bool seen = away() < reach && dot(unit(world->position(self) - (world->walker()->feet() + Vec3{0, 1.6f, 0})), world->aim()) > std::cos(angle * pi / 180);
        part = std::clamp(part + (seen ? dt : -dt) / seconds, 0.f, 1.f);
        if (part != before)
            world->resize(self, full * mix(1.f, times, ease(part)));
    }
};
Script script({"GrowWhenSeenComponent",
               "Gets larger while the player looks at it: buttons, choices and things to take",
               {{"times", 1.2f, .1f, 10, false, "Times its size"},
                {"reach", 6, .1f, 1000, false, "Meters"},
                {"angle", 12, 1, 90, false, "Degrees from the middle of the picture"},
                {"seconds", .15f, .01f, 60, false, "For the way"}},
               ComponentType::Needs::Still,
               makeBehaviour<Code>});
}
