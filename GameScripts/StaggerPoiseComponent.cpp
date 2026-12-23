#include <engine/component.hpp>
#include <engine/math.hpp>
using namespace engine;
namespace {
struct Code : Behaviour {
    float poise, seconds, back, sum = 0, left = 0;
    explicit Code(const Component& c) : poise(c.values.at("poise")), seconds(c.values.at("seconds")), back(c.values.at("back")) {}
    void hurt(size_t who, float amount, Vec3) override {
        if (who != self || amount <= 0 || left > 0)
            return;
        if ((sum += amount) >= poise)
            sum = 0, left = seconds;
    }
    void update(float dt) override {
        sum = std::max(0.f, sum - poise / back * dt);
        if (world->hidden().contains(self))
            left = sum = 0;
        if (left <= 0)
            return;
        left -= dt;
        world->pace(self, 0);
        world->label(world->position(self) + Vec3{0, world->object(self).transform.scale.y + .7f, 0}, "* * *", {1, .9f, .4f}, 28);
    }
};
Script script({"StaggerPoiseComponent",
               "Enough hits in a short time stop this object for some seconds: its other scripts stand still. For enemies with HealthComponent",
               {{"poise", 40, .1f, 100000, false, "Damage that it can take before it stops"},
                {"seconds", 1.5f, .1f, 60, false, "How long it stands still"},
                {"back", 3, .1f, 600, false, "Seconds until it has forgotten the hits"}},
               ComponentType::Needs::Nothing,
               makeBehaviour<Code>});
}
