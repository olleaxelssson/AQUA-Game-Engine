#include <engine/component.hpp>
#include <engine/math.hpp>
using namespace engine;
namespace {
struct Code : Behaviour {
    float most, smooth;
    int axis;
    std::string name;
    float now = 1;
    Vec3 full;
    explicit Code(const Component& c) : most(c.values.at("most")), smooth(c.values.at("smooth")), axis(int(c.values.at("axis"))), name(c.text) {}
    void start() override {
        if (name.empty())
            throw std::runtime_error("write the name of the number");
        full = world->object(self).transform.scale;
        now = std::clamp(world->kept(name) / most, 0.f, 1.f);
    }
    void update(float dt) override {
        now += (std::clamp(world->kept(name) / most, 0.f, 1.f) - now) * (smooth > 0 ? approach(1 / smooth, dt) : 1);
        const float part = std::max(now, .001f);
        world->resize(self, {full.x * (axis == 0 ? part : 1), full.y * (axis == 1 ? part : 1), full.z * (axis == 2 ? part : 1)});
    }
};
Script script({.name = "NumberBarComponent",
               .help = "Is as long as a kept number is large: a bar for health, fuel or a score in the level. Text: the name of the number",
               .fields = {{"most", 100, .001f, 1000000, false, "The number at which it has its size"},
                          {"axis", 0, 0, 2, true, "The side that gets longer", "X\0Y\0Z\0"},
                          {"smooth", .15f, 0, 60, false, "Seconds that it comes behind"}},
               .needs = ComponentType::Needs::Still,
               .make = makeBehaviour<Code>,
               .text = true});
}
