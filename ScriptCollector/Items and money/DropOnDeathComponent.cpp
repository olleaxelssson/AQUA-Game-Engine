#include <engine/component.hpp>
#include <engine/math.hpp>
using namespace engine;
namespace {
struct Code : Behaviour {
    float part, reach;
    std::string name;
    float has = 0, seen = 0;
    Vec3 last;
    explicit Code(const Component& c) : part(c.values.at("part")), reach(c.values.at("reach")), name(c.text) {}
    float away() const { return world->walker() ? length(world->middle() - world->position(self)) : 1e9f; }
    void sound() {
        if (!world->object(self).sound.file.empty())
            world->play(self);
    }
    void start() override {
        if (world->object(self).parent >= 0)
            throw std::runtime_error("it must have no parent");
        if (name.empty())
            throw std::runtime_error("write the name of the number");
        seen = world->kept("deaths"), world->show(self, false);
    }
    void update(float) override {
        if (const float deaths = world->kept("deaths"); deaths > std::exchange(seen, deaths)) {
            has = std::floor(world->kept(name) * part / 100);
            world->keep(name, world->kept(name) - has);
            if (has > 0)
                world->bring(self, last);
            return;
        }
        if (!world->walker())
            return;
        if (has <= 0 || world->hidden().contains(self) || away() > reach)
            return void(last = world->middle());
        if (world->use(Act::Use, "Take back " + std::to_string(int(has)) + " " + name, away()))
            world->keep(name, world->kept(name) + std::exchange(has, 0.f)), world->show(self, false), sound();
    }
    std::vector<float> save() const override { return {has}; }
    void load(const std::vector<float>& v) override { has = v.at(0); }
};
Script script({.name = "DropOnDeathComponent",
               .help = "When {health} is 0 the player loses a part of a number. This object lies at that place, and gives it back. Text: the name of the number",
               .fields = {{"part", 100, 0, 100, false, "Percent that the player loses"},
                          {"reach", 1.5f, .1f, 100, false, "Meters from the player"}},
               .needs = ComponentType::Needs::Still,
               .make = makeBehaviour<Code>,
               .text = true});
}
