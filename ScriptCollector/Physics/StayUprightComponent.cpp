#include <engine/component.hpp>
#include <engine/math.hpp>
using namespace engine;
namespace {
struct Code : Behaviour {
    float strength, damping;
    explicit Code(const Component& c) : strength(c.values.at("strength")), damping(c.values.at("damping")) {}
    void start() override {
        if (world->object(self).body != Body::Dynamic)
            throw std::runtime_error("give the object a Dynamic body");
    }
    void update(float dt) override {
        const auto now = world->physics().pose(self);
        const auto up = Quat{now.rotation[0], now.rotation[1], now.rotation[2], now.rotation[3]}.rotate({0, 1, 0});
        const auto turn = cross(up, {0, 1, 0});
        world->physics().spin(self, now.spin * (1 - approach(damping, dt)) + turn * (strength * dt) + (up.y < -.98f ? Vec3{.5f * dt, 0, 0} : Vec3{}));
    }
};
Script script({"StayUprightComponent",
               "This dynamic object stands up again when something pushes it over: a skittle, a buoy or a toy",
               {{"strength", 30, .1f, 1000, false, "How strongly it goes back"},
                {"damping", 6, .01f, 100, false, "How soon it stops swinging"}},
               ComponentType::Needs::Solid,
               makeBehaviour<Code>});
}
