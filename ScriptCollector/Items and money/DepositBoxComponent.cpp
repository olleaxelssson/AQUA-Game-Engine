#include <engine/component.hpp>
#include <engine/math.hpp>
using namespace engine;
namespace {
struct Code : Behaviour {
    float most, reach;
    std::string name;
    float has = 0;
    explicit Code(const Component& c) : most(c.values.at("most")), reach(c.values.at("reach")), name(c.text) {}
    float away() const { return world->walker() ? length(world->middle() - world->position(self)) : 1e9f; }
    void sound() {
        if (!world->object(self).sound.file.empty())
            world->play(self);
    }
    void start() override {
        if (name.empty())
            throw std::runtime_error("write the name of the number");
    }
    void update(float) override {
        const float far = away(), carried = world->kept(name);
        if (far > reach)
            return;
        if (has > 0 && (carried <= 0 || has >= most)) {
            if (world->use(Act::Use, "Take " + std::to_string(int(has)) + " " + name, far))
                world->keep(name, carried + std::exchange(has, 0.f)), sound();
        } else if (carried > 0 && world->use(Act::Use, "Put in " + name + " (" + std::to_string(int(has)) + " of " + std::to_string(int(most)) + ")", far)) {
            const float now = std::min(carried, most - has);
            world->keep(name, carried - now), has += now, sound();
        }
    }
    std::vector<float> save() const override { return {has}; }
    void load(const std::vector<float>& v) override { has = v.at(0); }
};
Script script({.name = "DepositBoxComponent",
               .help = "Keeps things for the player: E puts all in, and E takes all out. Text: the name of the number, such as wood",
               .fields = {{"most", 100, 1, 1000000, false, "The box has room for this many"},
                          {"reach", 2, .1f, 100, false, "Meters from the player"}},
               .make = makeBehaviour<Code>,
               .text = true});
}
