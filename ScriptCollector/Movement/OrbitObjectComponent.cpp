#include <engine/component.hpp>
#include <engine/math.hpp>
using namespace engine;
namespace {
struct Code : Behaviour {
    float radius, height, seconds;
    std::string name;
    float time = 0;
    std::optional<size_t> target;
    explicit Code(const Component& c) : radius(c.values.at("radius")), height(c.values.at("height")), seconds(c.values.at("seconds")), name(c.text) {}
    void start() override {
        if (world->object(self).parent >= 0)
            throw std::runtime_error("it must have no parent");
        if (name.empty())
            return;
        const auto all = world->find(name);
        if (all.empty())
            throw std::runtime_error("no object is named " + name);
        target = all[0];
    }
    void update(float dt) override {
        if (!target && !world->walker())
            return;
        time += dt;
        const float a = time / seconds * 2 * pi;
        const auto way = world->plane() == Plane::None ? heading(a) * radius + Vec3{0, height, 0} : Vec3{std::sin(a), std::cos(a), 0} * radius;
        world->move(self, (target ? world->position(*target) : world->middle()) + way, world->object(self).transform.rotation);
    }
    std::vector<float> save() const override { return {time}; }
    void load(const std::vector<float>& v) override { time = v.at(0); }
};
Script script({.name = "OrbitObjectComponent",
               .help = "Goes around another object that can move, such as a moon or a shield. Text: the name of that object. Without text it is the player",
               .fields = {{"radius", 2, .1f, 1000, false, "Meters"},
                          {"height", .5f, -100, 100, false, "Meters over the middle"},
                          {"seconds", 3, .1f, 3600, false, "For one round"}},
               .needs = ComponentType::Needs::Still,
               .make = makeBehaviour<Code>,
               .text = true, .names = true});
}
