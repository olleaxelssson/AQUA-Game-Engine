#include <engine/component.hpp>
#include <engine/math.hpp>
using namespace engine;
namespace {
struct Code : Behaviour {
    float seconds, reach, age = 0;
    int amount;
    std::string name;
    Vec3 full, foot;
    explicit Code(const Component& c) : seconds(c.values.at("seconds")), reach(c.values.at("reach")), amount(int(c.values.at("amount"))), name(c.text) {}
    void start() override {
        if (name.empty() || world->object(self).parent >= 0)
            throw std::runtime_error("write what it gives, such as wheat. It must have no parent");
        full = world->object(self).transform.scale, foot = world->object(self).transform.position - Vec3{0, world->plane() == Plane::Above ? 0 : full.y / 2, 0};
        world->keep(name, world->kept(name));
        grow();
    }
    void grow() {
        const float part = .15f + .85f * std::floor(age / seconds * 5) / 5;
        world->resize(self, full * part);
        world->move(self, foot + Vec3{0, world->plane() == Plane::Above ? 0 : full.y * part / 2, 0}, world->object(self).transform.rotation);
    }
    void update(float dt) override {
        const float before = age;
        age = std::min(seconds, age + dt * (1 + std::max(world->air().rain, world->air().lastRain)));
        if (int(age / seconds * 5) != int(before / seconds * 5))
            grow();
        if (age < seconds || !world->walker())
            return;
        const float far = length(foot - world->walker()->feet());
        if (far > reach)
            return;
        if (!world->use(Act::Use, "Harvest " + name, far))
            return;
        age = 0, grow(), world->keep(name, world->kept(name) + float(amount));
        if (!world->object(self).sound.file.empty())
            world->play(self);
    }
    std::vector<float> save() const override { return {age}; }
    void inspect(Values& v) override { v("age", age); }
    void load(const std::vector<float>& v) override { age = std::min(seconds, v.at(0)), grow(); }
};
Script script({.name = "CropGrowthComponent",
               .help = "A plant that grows in five steps. The player harvests it with E, and it grows again. Rain makes it faster. Text: what it gives, such as wheat",
               .fields = {{"seconds", 60, 1, 100000, false, "Until it is ready"},
                          {"amount", 3, 1, 100000, true, "What it gives"},
                          {"reach", 2, .1f, 100, false, "Meters"}},
               .needs = ComponentType::Needs::Still,
               .make = makeBehaviour<Code>,
               .text = true});
}
