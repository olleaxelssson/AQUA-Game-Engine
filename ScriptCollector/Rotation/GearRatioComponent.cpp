#include <engine/component.hpp>
#include <engine/math.hpp>
using namespace engine;
namespace {
struct Code : Behaviour {
    float ratio;
    int axis;
    std::string name;
    size_t target = 0;
    Vec3 last;
    explicit Code(const Component& c) : ratio(c.values.at("ratio")), axis(int(c.values.at("axis"))), name(c.text) {}
    void start() override {
        const auto all = world->find(name);
        if (all.empty())
            throw std::runtime_error(name.empty() ? "write the name of an object" : "no object is named " + name);
        target = all[0];
        last = world->object(target).transform.rotation;
    }
    void update(float) override {
        const auto now = world->object(target).transform.rotation, way = now - std::exchange(last, now);
        const float step = wrap(axis == 0 ? way.x : axis == 1 ? way.y : way.z) * ratio;
        auto t = world->object(self).transform;
        t.rotation += Vec3{axis == 0 ? step : 0, axis == 1 ? step : 0, axis == 2 ? step : 0};
        world->move(self, t.position, t.rotation);
    }
};
Script script({.name = "GearRatioComponent",
               .help = "Turns together with another object, as gears do. Text: the name of that object",
               .fields = {{"ratio", -1, -100, 100, false, "Turns for one turn of the other. Below 0: the other way"},
                          {"axis", 1, 0, 2, true, "The axis that it turns around", "X\0Y\0Z\0"}},
               .needs = ComponentType::Needs::Still,
               .make = makeBehaviour<Code>,
               .text = true, .names = true});
}
