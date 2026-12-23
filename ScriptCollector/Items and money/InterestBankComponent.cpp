#include <engine/component.hpp>
#include <engine/math.hpp>
using namespace engine;
namespace {
struct Code : Behaviour {
    float part, amount, reach;
    std::string name;
    float has = 0;
    explicit Code(const Component& c) : part(c.values.at("part")), amount(c.values.at("amount")), reach(c.values.at("reach")), name(c.text) {}
    float away() const { return world->walker() ? length(world->middle() - world->position(self)) : 1e9f; }
    void sound() {
        if (!world->object(self).sound.file.empty())
            world->play(self);
    }
    void start() override {
        if (name.empty())
            throw std::runtime_error("write the name of the number");
    }
    void update(float dt) override {
        has += has * part / 100 * dt / 60;
        const float far = away();
        if (far > reach)
            return;
        world->label(world->position(self) + Vec3{0, 1.3f, 0}, std::to_string(int(has)) + " " + name + " in the bank", {.8f, .95f, .8f}, 22);
        if (world->held(Act::Crouch) && has >= 1) {
            if (world->use(Act::Use, "Take all", far))
                world->keep(name, world->kept(name) + std::floor(has)), has = 0, sound();
        } else if (const float now = std::min(amount, world->kept(name)); now > 0 && world->use(Act::Use, "Put in " + std::to_string(int(now)) + (has >= 1 ? ". With C: take all" : ""), far))
            world->keep(name, world->kept(name) - now), has += now, sound();
    }
    std::vector<float> save() const override { return {has}; }
    void load(const std::vector<float>& v) override { has = v.at(0); }
};
Script script({.name = "InterestBankComponent",
               .help = "The player puts money in with E, and takes all of it back later with more. Text: the name of the number, such as coins",
               .fields = {{"part", 10, 0, 1000, false, "Percent more each minute"},
                          {"amount", 10, 1, 1000000, false, "How much goes in each time"},
                          {"reach", 2, .1f, 100, false, "Meters from the player"}},
               .make = makeBehaviour<Code>,
               .text = true});
}
