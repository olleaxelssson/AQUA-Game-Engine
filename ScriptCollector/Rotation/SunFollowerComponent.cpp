#include <engine/component.hpp>
#include <engine/math.hpp>
using namespace engine;
namespace {
struct Code : Behaviour {
    float angle;
    int axis;
    Vec3 home;
    explicit Code(const Component& c) : angle(c.values.at("angle")), axis(int(c.values.at("axis"))) {}
    void start() override { home = world->object(self).transform.rotation; }
    void update(float dt) override {
        const float hour = world->air().hour;
        if (hour < 0)
            return;
        const float a = angle * pi / 180 * std::clamp((hour - 12) / 6, -1.f, 1.f) * (hour > 5 && hour < 19 ? 1.f : 0.f);
        auto t = world->object(self).transform;
        const Vec3 goal = home + Vec3{axis == 0 ? a : 0, 0, axis == 1 ? a : 0};
        world->move(self, t.position, mix(t.rotation, goal, approach(1, dt)));
    }
};
Script script({"SunFollowerComponent",
               "Leans to the sun from morning to evening, as a sunflower or a solar panel does. The level needs a Day",
               {{"angle", 60, 0, 90, false, "Degrees in the morning and in the evening"},
                {"axis", 1, 0, 1, true, "The axis that it turns around", "X\0Z\0"}},
               ComponentType::Needs::Still,
               makeBehaviour<Code>});
}
