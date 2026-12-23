#include <engine/component.hpp>
#include <engine/math.hpp>
using namespace engine;
namespace {
struct Code : Behaviour {
    float speed, top, sway;
    float time = 0;
    Vec3 home;
    explicit Code(const Component& c) : speed(c.values.at("speed")), top(c.values.at("top")), sway(c.values.at("sway")) {}
    void start() override { home = world->object(self).transform.position; }
    void update(float dt) override {
        time = std::fmod(time + dt, top / speed);
        const float grow = std::min(1.f, time);
        world->move(self, home + Vec3{sway * grow * std::sin(time * 1.1f), speed * time, sway * grow * std::sin(time * .7f)}, world->object(self).transform.rotation);
    }
    std::vector<float> save() const override { return {time}; }
    void load(const std::vector<float>& v) override { time = v.at(0); }
};
Script script({"BalloonRiseComponent",
               "Goes up slowly and sways in the wind. At the top it starts again: balloons, bubbles and lanterns",
               {{"speed", .6f, .01f, 100, false, "Meters per second"},
                {"top", 12, .1f, 10000, false, "Meters over its start"},
                {"sway", .4f, 0, 100, false, "Meters to the sides"}},
               ComponentType::Needs::Still,
               makeBehaviour<Code>});
}
