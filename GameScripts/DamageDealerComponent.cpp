#include <engine/component.hpp>
#include <engine/math.hpp>
using namespace engine;
namespace {
struct Code : Behaviour {
    float amount, every, left = 0;
    std::set<size_t> in;
    explicit Code(const Component& c) : amount(c.values.at("amount")), every(c.values.at("every")) {}
    void touch(size_t other, bool begin) override {
        begin ? void(in.insert(other)) : void(in.erase(other));
    }
    void update(float dt) override {
        left -= dt;
        if (in.empty() || left > 0)
            return;
        left = every;
        for (auto i : in)
            world->hurt(i, amount, world->position(self));
        if (in.contains(player) && !world->object(self).sound.file.empty())
            world->play(self);
    }
};
Script script({"DamageDealerComponent",
               "Takes health from the player and the objects that touch it. They need HealthComponent",
               {{"amount", 25, -100000, 100000, false, "Less than 0 heals"},
                {"every", 1, .05f, 600, false, "Seconds until it does it again"}},
               ComponentType::Needs::Solid,
               makeBehaviour<Code>});
}
