#include <engine/component.hpp>
#include <engine/math.hpp>
using namespace engine;
namespace {
struct Code : Behaviour {
    float stiff, damping, length;
    std::string name;
    std::optional<size_t> target;
    Vec3 home;
    explicit Code(const Component& c) : stiff(c.values.at("stiff")), damping(c.values.at("damping")), length(c.values.at("length")), name(c.text) {}
    void start() override {
        if (world->object(self).body != Body::Dynamic)
            throw std::runtime_error("give the object a Dynamic body");
        home = world->position(self);
        if (name.empty())
            return;
        const auto all = world->find(name);
        if (all.empty())
            throw std::runtime_error("no object is named " + name);
        target = all[0];
    }
    void update(float dt) override {
        const auto way = (target ? world->position(*target) : home) - world->position(self);
        const float far = engine::length(way);
        if (far <= length || far < .001f)
            return;
        const auto along = way * (1 / far);
        world->physics().impulse(self, (along * ((far - length) * stiff) - world->physics().velocity(self) * damping) * (world->object(self).mass * dt));
    }
};
Script script({.name = "SpringToObjectComponent",
               .help = "A rubber band pulls this dynamic object to another one. Text: the name of that object. Without text it is its own start",
               .fields = {{"stiff", 20, .01f, 10000, false, "How strong it pulls"},
                          {"damping", 1.5f, 0, 100, false, "How soon it stops swinging"},
                          {"length", 0, 0, 1000, false, "Meters at which it does not pull yet"}},
               .needs = ComponentType::Needs::Solid,
               .make = makeBehaviour<Code>,
               .text = true, .names = true});
}
