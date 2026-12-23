#include <engine/component.hpp>
#include <engine/math.hpp>
using namespace engine;
namespace {
struct Code : Behaviour {
    float angle, seconds;
    int axis;
    float time = 0;
    Vec3 home;
    explicit Code(const Component& c) : angle(c.values.at("angle")), seconds(c.values.at("seconds")), axis(int(c.values.at("axis"))) {}
    void start() override { home = world->object(self).transform.rotation; }
    void update(float dt) override {
        time += dt;
        const float a = angle * pi / 180 * std::sin(time / seconds * pi);
        world->move(self, world->object(self).transform.position, home + Vec3{axis == 0 ? a : 0, axis == 1 ? a : 0, axis == 2 ? a : 0});
    }
    std::vector<float> save() const override { return {time}; }
    void load(const std::vector<float>& v) override { time = v.at(0); }
};
Script script({"MetronomeComponent",
               "Tips from one side to the other: a metronome, a warning arm or a toy",
               {{"angle", 25, 0, 180, false, "Degrees to each side"},
                {"seconds", 1, .05f, 600, false, "From one side to the other"},
                {"axis", 2, 0, 2, true, "The axis that it turns around", "X\0Y\0Z\0"}},
               ComponentType::Needs::Still,
               makeBehaviour<Code>});
}
