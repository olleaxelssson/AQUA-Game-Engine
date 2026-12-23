#include <engine/component.hpp>
#include <engine/math.hpp>
using namespace engine;
namespace {
struct Code : Behaviour {
    float each, reach;
    bool hits;
    std::vector<std::string> names;
    float left = 0, got = 0;
    bool struck = false;
    explicit Code(const Component& c) : each(c.values.at("each")), reach(c.values.at("reach")), hits(c.values.at("hits") > 0), names(splitNames(c.text)) {}
    float away() const { return world->walker() ? length(world->middle() - world->position(self)) : 1e9f; }
    void sound() {
        if (!world->object(self).sound.file.empty())
            world->play(self);
    }
    void start() override {
        if (names.empty())
            throw std::runtime_error("write the names of the objects");
    }
    void hurt(size_t who, float amount, Vec3) override {
        if (hits && who == self && amount > 0)
            struck = true;
    }
    void update(float dt) override {
        const float far = away();
        const bool used = far < reach && world->use(Act::Use, "Press", far);
        if (std::exchange(struck, false) || used) {
            got = each * (1 + (names.size() > 1 ? world->kept(names[1]) : 0)), left = .5f, sound();
            world->keep(names[0], world->kept(names[0]) + got);
        }
        if (left > 0)
            left -= dt, world->label(world->position(self) + Vec3{0, 1.4f - left, 0}, "+" + std::to_string(int(got)), {1, .9f, .5f}, 26);
    }
};
Script script({.name = "ClickerButtonComponent",
               .help = "Each press of E, or each hit, gives a number, as in a clicker game. Text: the number and one that makes it more, such as: coins, power",
               .fields = {{"each", 1, -1000000, 1000000, false, "For one press"},
                          {"reach", 2.5f, .1f, 100, false, "Meters from the player"},
                          {"hits", 1, 0, 1, true, "Hits also count"}},
               .make = makeBehaviour<Code>,
               .text = true});
}
