#include <engine/component.hpp>
#include <engine/math.hpp>
using namespace engine;
namespace {
struct Code : Behaviour {
    float x, y, z;
    std::string name;
    size_t target = 0;
    Vec3 home, first;
    explicit Code(const Component& c) : x(c.values.at("x")), y(c.values.at("y")), z(c.values.at("z")), name(c.text) {}
    void start() override {
        const auto all = world->find(name);
        if (all.empty())
            throw std::runtime_error(name.empty() ? "write the name of an object" : "no object is named " + name);
        target = all[0];
        home = world->object(self).transform.position, first = world->position(target);
    }
    void update(float) override {
        const auto way = world->position(target) - first;
        world->move(self, home + Vec3{way.x * x, way.y * y, way.z * z}, world->object(self).transform.rotation);
    }
};
Script script({.name = "MirrorMovementComponent",
               .help = "Moves the other way round as another object: a mirror picture or a puzzle. Text: the name of that object",
               .fields = {{"x", -1, -10, 10, false, "Times its way along x. 1: the same way"},
                          {"y", 1, -10, 10, false, "Times its way along y"},
                          {"z", -1, -10, 10, false, "Times its way along z"}},
               .needs = ComponentType::Needs::Still,
               .make = makeBehaviour<Code>,
               .text = true, .names = true});
}
