#include <engine/component.hpp>
#include <engine/math.hpp>
using namespace engine;
namespace {
struct Code : Behaviour {
    float amount, calm, fast, most;
    float time = 0;
    Vec3 full;
    explicit Code(const Component& c) : amount(c.values.at("amount")), calm(c.values.at("calm")), fast(c.values.at("fast")), most(c.values.at("most")) {}
    void start() override { full = world->object(self).transform.scale; }
    void update(float dt) override {
        time += dt / mix(fast, calm, std::clamp(world->kept("health", most) / most, 0.f, 1.f));
        time -= std::floor(time);
        const auto beat = [&](float at) { return std::max(0.f, 1 - std::abs(time - at) / .08f); };
        world->resize(self, full * (1 + amount * ease(beat(.1f) + .7f * beat(.32f))));
    }
};
Script script({"HeartBeatComponent",
               "Beats twice and rests, like a heart. It beats faster when the player has less {health}",
               {{"amount", .15f, 0, 1, false, "How much larger it gets"},
                {"calm", 1, .1f, 60, false, "Seconds between two beats with full health"},
                {"fast", .4f, .05f, 60, false, "Seconds between two beats with no health"},
                {"most", 100, 1, 1000000, false, "The full health of the player"}},
               ComponentType::Needs::Still,
               makeBehaviour<Code>});
}
