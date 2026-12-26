#include <engine/component.hpp>
#include <engine/math.hpp>
using namespace engine;
namespace {
struct Code : Behaviour {
    float stiff, damping;
    std::string name;
    float speed = 0;
    std::optional<size_t> target;
    explicit Code(const Component& c) : stiff(c.values.at("stiff")), damping(c.values.at("damping")), name(c.text) {}
    void start() override {
        if (world->plane() != Plane::None)
            throw std::runtime_error("it is for 3D levels");
        if (name.empty())
            return;
        const auto all = world->find(name);
        if (all.empty())
            throw std::runtime_error("no object is named " + name);
        target = all[0];
    }
    void update(float dt) override {
        auto t = world->object(self).transform;
        const float goal = target ? -yawOf(world->position(*target) - world->position(self)) : 0;
        speed += (wrap(goal - t.rotation.y) * stiff - speed * damping) * dt;
        t.rotation.y += speed * dt;
        world->move(self, t.position, t.rotation);
    }
};
Script script({.name = "CompassNeedleComponent",
               .help = "Always points to north, or to another object, and swings a little first. Text: the name of that object, or nothing",
               .fields = {{"stiff", 12, .1f, 1000, false, "How strongly it goes there"},
                          {"damping", 1.5f, .01f, 100, false, "How soon it stops swinging"}},
               .needs = ComponentType::Needs::Still,
               .make = makeBehaviour<Code>,
               .text = true, .names = true});
}
