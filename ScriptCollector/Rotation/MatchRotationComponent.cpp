#include <engine/component.hpp>
#include <engine/math.hpp>
using namespace engine;
namespace {
struct Code : Behaviour {
    float smooth;
    std::string name;
    size_t target = 0;
    explicit Code(const Component& c) : smooth(c.values.at("smooth")), name(c.text) {}
    void start() override {
        const auto all = world->find(name);
        if (all.empty())
            throw std::runtime_error(name.empty() ? "write the name of an object" : "no object is named " + name);
        target = all[0];
    }
    void update(float dt) override {
        auto t = world->object(self).transform;
        const auto way = world->object(target).transform.rotation - t.rotation;
        t.rotation += Vec3{wrap(way.x), wrap(way.y), wrap(way.z)} * approach(1 / smooth, dt);
        world->move(self, t.position, t.rotation);
    }
};
Script script({.name = "MatchRotationComponent",
               .help = "Has the same turn as another object, a little later. Text: the name of that object",
               .fields = {{"smooth", .3f, .001f, 60, false, "Seconds that it comes behind"}},
               .needs = ComponentType::Needs::Still,
               .make = makeBehaviour<Code>,
               .text = true, .names = true});
}
