#include <engine/component.hpp>
#include <engine/math.hpp>
using namespace engine;
namespace {
struct Code : Behaviour {
    float length;
    std::string name;
    size_t target = 0;
    explicit Code(const Component& c) : length(c.values.at("length")), name(c.text) {}
    void start() override {
        if (world->object(self).parent >= 0)
            throw std::runtime_error("it must have no parent");
        const auto all = world->find(name);
        if (all.empty())
            throw std::runtime_error(name.empty() ? "write the name of an object" : "no object is named " + name);
        target = all[0];
    }
    void update(float) override {
        auto t = world->object(self).transform;
        const auto way = world->position(target) - t.position;
        const float far = engine::length(way);
        if (far <= length)
            return;
        if (world->plane() == Plane::None && engine::length(flat(way)) > .01f)
            t.rotation.y = -yawOf(way);
        world->move(self, t.position + way * ((far - length) / far), t.rotation);
    }
};
Script script({.name = "LeashComponent",
               .help = "Another object cannot go farther away than its leash. This one is pulled along: a dog, a cart or a balloon on a string. Text: the name of the object that pulls",
               .fields = {{"length", 3, .1f, 1000, false, "Meters"}},
               .needs = ComponentType::Needs::Still,
               .make = makeBehaviour<Code>,
               .text = true, .names = true});
}
