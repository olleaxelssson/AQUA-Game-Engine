#include <engine/component.hpp>
#include <engine/math.hpp>
using namespace engine;
namespace {
struct Code : Behaviour {
    float speed, wide, high, points;
    std::string name;
    bool passed = false;
    Vec3 home;
    explicit Code(const Component& c) : speed(c.values.at("speed")), wide(c.values.at("wide")), high(c.values.at("high")), points(c.values.at("points")), name(c.text) {}
    void start() override {
        if (world->plane() == Plane::None)
            throw std::runtime_error("it is for 2D levels");
        home = world->object(self).transform.position;
    }
    void update(float dt) override {
        auto t = world->object(self).transform;
        t.position.x -= speed * dt;
        if (t.position.x < (world->walker() ? world->middle().x : home.x - wide / 2) - wide / 2)
            t.position.x += wide, t.position.y = home.y + any(-high, high), passed = false;
        world->move(self, t.position, t.rotation);
        if (passed || !world->walker() || t.position.x > world->middle().x)
            return;
        passed = true;
        if (points != 0 && !name.empty())
            world->keep(name, world->kept(name) + points), sound();
    }
    std::vector<float> save() const override { return {float(passed)}; }
    void load(const std::vector<float>& v) override { passed = v.at(0) > 0; }
};
Script script({.name = "ScrollingPipeComponent",
               .help = "Goes to the left and comes back at the right side at another height: pipes, clouds and stars of an endless game",
               .fields = {{"speed", 3, .01f, 200, false, "Meters per second"},
                          {"wide", 24, .1f, 10000, false, "Meters that it jumps back, when it is half as far behind the player. For a row: the number of pipes times the way between two"},
                          {"high", 2, 0, 1000, false, "Meters up or down, by chance"},
                          {"points", 0, -100000, 100000, false, "Each time that it passes the player"}},
               .needs = ComponentType::Needs::Still,
               .make = makeBehaviour<Code>,
               .text = true});
}
