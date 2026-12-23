#include <engine/component.hpp>
#include <engine/math.hpp>
using namespace engine;
namespace {
struct Code : Behaviour {
    float times, reach, fade;
    float part = 0;
    explicit Code(const Component& c) : times(c.values.at("times")), reach(c.values.at("reach")), fade(c.values.at("fade")) {}
    float away() const { return world->walker() ? length(world->middle() - world->position(self)) : 1e9f; }
    void start() override {
        if (world->plane() != Plane::None)
            throw std::runtime_error("it is for 3D levels");
    }
    void update(float dt) override {
        part = std::clamp(part + (away() < reach ? dt : -dt) / fade, 0.f, 1.f);
        if (part > 0)
            world->zoom(mix(1.f, times, ease(part)));
    }
};
Script script({"ZoomZoneComponent",
               "The view comes nearer, or gets wider, while the player is near this object: a view point, a tunnel or a boss",
               {{"times", 1.4f, .1f, 20, false, "Times nearer. Below 1: wider"},
                {"reach", 5, .1f, 1000, false, "Meters"},
                {"fade", 1, .01f, 60, false, "Seconds to come and go"}},
               ComponentType::Needs::Nothing,
               makeBehaviour<Code>});
}
