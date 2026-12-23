#include <engine/component.hpp>
#include <engine/math.hpp>
using namespace engine;
namespace {
struct Code : Behaviour {
    float step, down, every, faster;
    int steps;
    float wait = 0, pause = 0;
    int now = 0, side = 1;
    explicit Code(const Component& c)
        : step(c.values.at("step")), down(c.values.at("down")), every(c.values.at("every")), faster(c.values.at("faster")), steps(int(c.values.at("steps"))) {}
    void sound() {
        if (!world->object(self).sound.file.empty())
            world->play(self);
    }
    void start() override {
        if (world->plane() == Plane::None)
            throw std::runtime_error("it is for 2D levels");
        wait = pause = every;
    }
    void update(float dt) override {
        if ((wait -= dt) > 0)
            return;
        auto t = world->object(self).transform;
        if (now >= steps)
            now = 0, side = -side, pause = std::max(.02f, pause * faster), t.position.y -= down;
        else
            now++, t.position.x += step * float(side);
        wait = pause;
        world->move(self, t.position, t.rotation), sound();
    }
    std::vector<float> save() const override { return {wait, pause, float(now), float(side)}; }
    void load(const std::vector<float>& v) override { wait = v.at(0), pause = v.at(1), now = int(v.at(2)), side = int(v.at(3)); }
};
Script script({"InvaderMarchComponent",
               "Marches to the side in steps, goes down one, and marches back, faster and faster. For a group of enemies from above",
               {{"step", .5f, .01f, 100, false, "Meters of one step"},
                {"steps", 8, 1, 1000, true, "Steps to a side"},
                {"down", .5f, 0, 100, false, "Meters down after that"},
                {"every", .6f, .02f, 60, false, "Seconds between two steps"},
                {"faster", .92f, .1f, 1, false, "Times that pause after each row"}},
               ComponentType::Needs::Still,
               makeBehaviour<Code>});
}
