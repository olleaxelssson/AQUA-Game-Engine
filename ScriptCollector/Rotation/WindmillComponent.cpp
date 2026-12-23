#include <engine/component.hpp>
#include <engine/math.hpp>
using namespace engine;
namespace {
struct Code : Behaviour {
    float speed, gusts;
    int axis;
    float time = 0;
    explicit Code(const Component& c) : speed(c.values.at("speed")), gusts(c.values.at("gusts")), axis(int(c.values.at("axis"))) {}
    void update(float dt) override {
        time += dt;
        const float wind = 1 + gusts * .6f * (std::sin(time * .5f) + .5f * std::sin(time * 1.3f + 2));
        auto t = world->object(self).transform;
        const float step = speed * wind * pi / 180 * dt;
        t.rotation += Vec3{axis == 0 ? step : 0, axis == 1 ? step : 0, axis == 2 ? step : 0};
        world->move(self, t.position, t.rotation);
    }
    std::vector<float> save() const override { return {time}; }
    void load(const std::vector<float>& v) override { time = v.at(0); }
};
Script script({"WindmillComponent",
               "Turns in a wind that gets stronger and weaker",
               {{"speed", 60, 0, 10000, false, "Degrees per second"},
                {"gusts", .5f, 0, 1, false, "How much the wind changes. 0: not at all"},
                {"axis", 2, 0, 2, true, "The axis that it turns around", "X\0Y\0Z\0"}},
               ComponentType::Needs::Still,
               makeBehaviour<Code>});
}
