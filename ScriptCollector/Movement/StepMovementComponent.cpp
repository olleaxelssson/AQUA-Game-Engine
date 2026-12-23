#include <engine/component.hpp>
#include <engine/math.hpp>
using namespace engine;
namespace {
struct Code : Behaviour {
    float x, y, z, every, move;
    int steps;
    float time = 0;
    Vec3 home;
    explicit Code(const Component& c)
        : x(c.values.at("x")), y(c.values.at("y")), z(c.values.at("z")), every(c.values.at("every")), move(c.values.at("move")), steps(int(c.values.at("steps"))) {}
    void start() override { home = world->object(self).transform.position; }
    void update(float dt) override {
        time = std::fmod(time + dt, every * float(steps + 1));
        const float step = std::floor(time / every), part = ease((time - step * every) / std::min(move, every));
        const bool back = int(step) >= steps;
        world->move(self, home + Vec3{x, y, z} * (back ? float(steps) * (1 - part) : step + part), world->object(self).transform.rotation);
    }
    std::vector<float> save() const override { return {time}; }
    void load(const std::vector<float>& v) override { time = v.at(0); }
};
Script script({"StepMovementComponent",
               "Moves in steps with a pause after each: a chess piece, a clock or a machine",
               {{"x", 1, -100, 100, false, "Meters of one step"},
                {"y", 0, -100, 100, false, "Meters of one step"},
                {"z", 0, -100, 100, false, "Meters of one step"},
                {"every", 1, .05f, 600, false, "Seconds between two steps"},
                {"move", .2f, .01f, 600, false, "Seconds that a step takes"},
                {"steps", 4, 1, 1000, true, "Then it goes back to the start"}},
               ComponentType::Needs::Still,
               makeBehaviour<Code>});
}
