#include <engine/component.hpp>
#include <engine/math.hpp>
using namespace engine;
namespace {
struct Code : Behaviour {
    float most, heals;
    explicit Code(const Component& c) : most(c.values.at("most")), heals(c.values.at("heals")) {}
    void start() override {
        if (world->kept("health") <= 0) // Else it comes from the level before.
            world->keep("health", most);
    }
    void update(float dt) override {
        float now = world->kept("health");
        if (now <= 0)
            world->sendBack(), now = most;
        world->keep("health", std::min(most, now + heals * dt));
    }
};
Script script({"Health",
               "The health of the player. At 0 the player goes back to the last Checkpoint. A Text with {health} shows it",
               {{"most", 100, 1, 100000, false, "The health at the start"},
                {"heals", 0, 0, 100000, false, "Comes back each second"}},
               ComponentType::Needs::Nothing,
               makeBehaviour<Code>});
} // namespace
