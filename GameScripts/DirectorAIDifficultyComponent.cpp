#include <engine/component.hpp>
#include <engine/math.hpp>
using namespace engine;
namespace {
struct Code : Behaviour {
    float calm, fight, low, left;
    int channel;
    bool on = false;
    float stress = 0;
    explicit Code(const Component& c) : calm(c.values.at("calm")), fight(c.values.at("fight")), low(c.values.at("low")), left(calm), channel(int(c.values.at("channel"))) {}
    void hurt(size_t who, float amount, Vec3) override {
        if (who == player && amount > 0)
            stress += amount;
    }
    void update(float dt) override {
        if (!world->walker())
            return;
        stress = std::max(0.f, stress - 3 * dt);
        const bool weak = world->kept("health", 1000) < low;
        left -= dt * (on ? 1 + stress / 25 : weak || stress > 10 ? .4f : 1);
        if (left > 0 && !(on && weak))
            return;
        on = !on, left = on ? fight : calm;
        world->send(channel, on);
    }
};
Script script({"DirectorAIDifficultyComponent",
               "Makes a fight and a rest take turns. When the player is hurt, the fight ends sooner and the rest is longer. Give SpawnerComponent the same channel",
               {{"calm", 20, .1f, 3600, false, "Seconds of rest"},
                {"fight", 30, .1f, 3600, false, "Seconds of fight, at the most"},
                {"low", 35, 0, 100000, false, "Below this health the fight ends at once"},
                {"channel", 1, 1, 64, true, "On during the fight"}},
               ComponentType::Needs::Nothing,
               makeBehaviour<Code>});
}
