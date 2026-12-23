#include <engine/component.hpp>
#include <engine/math.hpp>
using namespace engine;
namespace {
struct Code : Behaviour {
    float each;
    bool damage;
    std::string name;
    explicit Code(const Component& c) : each(c.values.at("each")), damage(c.values.at("damage") > 0), name(c.text) {}
    void start() override {
        if (name.empty())
            throw std::runtime_error("write the name of the number");
    }
    void hurt(size_t who, float amount, Vec3 from) override {
        if (who != player && amount > 0 && world->walker() && length(from - world->middle()) < .6f)
            world->keep(name, world->kept(name) + (damage ? amount : each));
    }
};
Script script({.name = "HitCounterComponent",
               .help = "Counts the hits that the player gives. Text: the name of the number, such as hits. A Text with {hits} shows it",
               .fields = {{"each", 1, -1000, 1000, false, "For one hit"},
                          {"damage", 0, 0, 1, true, "It counts the damage and not the hits"}},
               .make = makeBehaviour<Code>,
               .text = true});
}
