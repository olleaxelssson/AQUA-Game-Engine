#include <engine/component.hpp>
#include <engine/math.hpp>
using namespace engine;
namespace {
struct Code : Behaviour {
    float speed;
    std::string name;
    size_t target = 0;
    explicit Code(const Component& c) : speed(c.values.at("speed")), name(c.text) {}
    void start() override {
        if (world->plane() != Plane::None)
            throw std::runtime_error("it is for 3D levels");
        const auto all = world->find(name);
        if (all.empty())
            throw std::runtime_error(name.empty() ? "write the name of an object" : "no object is named " + name);
        target = all[0];
    }
    void update(float dt) override {
        auto t = world->object(self).transform;
        const auto way = flat(world->position(target) - world->position(self));
        if (length(way) < .01f)
            return;
        const float most = speed * pi / 180 * dt;
        t.rotation.y += std::clamp(wrap(-yawOf(way) - t.rotation.y), -most, most);
        world->move(self, t.position, t.rotation);
    }
};
Script script({.name = "FaceObjectComponent",
               .help = "Turns to another object and keeps looking at it. Text: the name of that object",
               .fields = {{"speed", 180, 1, 10000, false, "Degrees per second"}},
               .needs = ComponentType::Needs::Still,
               .make = makeBehaviour<Code>,
               .text = true, .names = true});
}
