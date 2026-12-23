#include <engine/component.hpp>
#include <engine/math.hpp>
using namespace engine;
namespace {
struct Code : Behaviour {
    float amount, every, left = 0;
    bool in = false;
    explicit Code(const Component& c) : amount(c.values.at("amount")), every(c.values.at("every")) {}
    void touch(size_t other, bool begin) override {
        if (other == player)
            in = begin;
    }
    void update(float dt) override {
        left -= dt;
        if (!in || left > 0)
            return;
        if (!world->kept().contains("health"))
            throw std::runtime_error("no object in the level has Health");
        left = every;
        world->keep("health", world->kept("health") - amount);
        if (!world->object(self).sound.file.empty())
            world->play(self);
    }
};
Script script({"Damage",
               "Takes health from the player who touches it. One object of the level needs Health",
               {{"amount", 25, -100000, 100000, false, "Less than 0 heals"},
                {"every", 1, .05f, 600, false, "Seconds until it does it again"}},
               ComponentType::Needs::Solid,
               makeBehaviour<Code>});
} // namespace
