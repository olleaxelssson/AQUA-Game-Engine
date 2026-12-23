#include <engine/component.hpp>
#include <engine/math.hpp>
using namespace engine;
namespace {
struct Code : Behaviour {
    float width, depth, seconds;
    float time = 0;
    Vec3 home;
    explicit Code(const Component& c) : width(c.values.at("width")), depth(c.values.at("depth")), seconds(c.values.at("seconds")) {}
    void start() override { home = world->object(self).transform.position; }
    void update(float dt) override {
        time += dt;
        const float a = time / seconds * 2 * pi;
        world->move(self, home + Vec3{width / 2 * std::sin(a), 0, depth / 2 * std::sin(2 * a)}, world->object(self).transform.rotation);
    }
    std::vector<float> save() const override { return {time}; }
    void load(const std::vector<float>& v) override { time = v.at(0); }
};
Script script({"FigureEightComponent",
               "Flies in the shape of an eight",
               {{"width", 6, .1f, 1000, false, "Meters"},
                {"depth", 3, .1f, 1000, false, "Meters"},
                {"seconds", 6, .1f, 3600, false, "For one round"}},
               ComponentType::Needs::Still,
               makeBehaviour<Code>});
}
