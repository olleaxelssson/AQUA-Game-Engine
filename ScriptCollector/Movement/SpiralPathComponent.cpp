#include <engine/component.hpp>
#include <engine/math.hpp>
using namespace engine;
namespace {
struct Code : Behaviour {
    float radius, turns, seconds, rise;
    float time = 0;
    Vec3 home;
    explicit Code(const Component& c) : radius(c.values.at("radius")), turns(c.values.at("turns")), seconds(c.values.at("seconds")), rise(c.values.at("rise")) {}
    void start() override { home = world->object(self).transform.position; }
    void update(float dt) override {
        time = std::fmod(time + dt, seconds * 2);
        const float part = 1 - std::abs(time / seconds - 1), a = part * turns * 2 * pi;
        world->move(self, home + heading(a) * (radius * part) + Vec3{0, rise * part, 0}, world->object(self).transform.rotation);
    }
    std::vector<float> save() const override { return {time}; }
    void load(const std::vector<float>& v) override { time = v.at(0); }
};
Script script({"SpiralPathComponent",
               "Moves in a spiral, from its place to the outside and back",
               {{"radius", 4, .1f, 1000, false, "Meters at the outside"},
                {"turns", 3, .25f, 100, false, "Rounds on the way out"},
                {"seconds", 6, .1f, 3600, false, "For the way out"},
                {"rise", 0, -100, 100, false, "Meters that it goes up on the way"}},
               ComponentType::Needs::Still,
               makeBehaviour<Code>});
}
