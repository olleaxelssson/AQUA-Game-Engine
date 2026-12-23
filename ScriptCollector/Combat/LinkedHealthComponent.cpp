#include <engine/component.hpp>
#include <engine/math.hpp>
using namespace engine;
namespace {
struct Code : Behaviour {
    float times;
    std::vector<std::string> names;
    float quiet = 0;
    std::vector<size_t> all;
    explicit Code(const Component& c) : times(c.values.at("times")), names(splitNames(c.text)) {}
    void start() override {
        if (names.empty())
            throw std::runtime_error("write the names of the objects");
        for (auto& name : names)
            for (auto i : world->find(name))
                if (i != self)
                    all.push_back(i);
        if (all.empty())
            throw std::runtime_error("no other object has this name");
    }
    void hurt(size_t who, float amount, Vec3 from) override {
        if (who != self || amount <= 0 || quiet > 0)
            return;
        quiet = .05f;
        for (auto i : all)
            world->hurt(i, amount * times, from);
    }
    void update(float dt) override { quiet -= dt; }
};
Script script({.name = "LinkedHealthComponent",
               .help = "A hit on this object also hurts the objects with the names in the text: a weak point, twins or an arm of a boss",
               .fields = {{"times", 1, 0, 100, false, "Times the damage"}},
               .make = makeBehaviour<Code>,
               .text = true});
}
