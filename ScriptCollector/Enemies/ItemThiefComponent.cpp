#include <engine/component.hpp>
#include <engine/math.hpp>
using namespace engine;
namespace {
struct Code : Behaviour {
    float amount, speed, sees;
    std::string name;
    float has = 0;
    Legs legs;
    explicit Code(const Component& c) : amount(c.values.at("amount")), speed(c.values.at("speed")), sees(c.values.at("sees")), name(c.text) {}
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
        legs.start(*world, self);
    }
    void update(float dt) override {
        if (world->hidden().contains(self)) {
            if (has > 0)
                world->keep(name, world->kept(name) + std::exchange(has, 0.f));
            return;
        }
        const float far = away();
        if (far > sees * (has > 0 ? 3 : 1) || (has <= 0 && world->kept(name) <= 0))
            return;
        const auto at = world->object(self).transform.position;
        if (has > 0) {
            legs.go(*world, self, at + unit(world->ground(at - world->middle())) * 3, speed, dt);
            return world->label(at + Vec3{0, 1.4f, 0}, std::to_string(int(has)) + " " + name, {1, .85f, .35f}, 20);
        }
        if (far > 1.3f)
            return void(legs.go(*world, self, world->walker()->feet() + Vec3{0, legs.above(), 0}, speed, dt));
        has = std::min(amount, world->kept(name));
        world->keep(name, world->kept(name) - has), sound();
    }
    std::vector<float> save() const override { return {has}; }
    void load(const std::vector<float>& v) override { has = v.at(0); }
};
Script script({.name = "ItemThiefComponent",
               .help = "Runs to the player, takes some of a kept number and runs away with it. When it is gone the player gets it back. Text: the name of the number, such as coins",
               .fields = {{"amount", 5, 1, 1000000, false, "How many it takes"},
                          {"speed", 5, 0, 50, false, "Meters per second"},
                          {"sees", 10, .1f, 1000, false, "Meters"}},
               .needs = ComponentType::Needs::Still,
               .make = makeBehaviour<Code>,
               .text = true});
}
