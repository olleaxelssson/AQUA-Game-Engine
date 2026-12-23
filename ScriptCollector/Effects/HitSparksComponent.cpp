#include <engine/component.hpp>
#include <engine/math.hpp>
using namespace engine;
namespace {
struct Code : Behaviour {
    float speed;
    int count;
    Color color;
    std::vector<float> left;
    Particles sparks;
    std::minstd_rand random{std::random_device{}()};
    explicit Code(const Component& c)
        : speed(c.values.at("speed")), count(int(c.values.at("count"))), color{c.values.at("red"), c.values.at("green"), c.values.at("blue")} {}
    float any(float low, float high) {
        return low + (high - low) * float(random() % 10001) / 10000;
    }
    void hurt(size_t who, float amount, Vec3 from) override {
        if (who != self || amount <= 0 || sparks.all.size() > 1000)
            return;
        const auto at = world->position(self), way = unit(from - at);
        const auto on = at + way * (std::max({world->object(self).transform.scale.x, world->object(self).transform.scale.z}) / 2);
        for (int i = 0; i < count; i++)
            sparks.all.push_back({on, (way + Vec3{any(-.8f, .8f), any(-.2f, 1), any(-.8f, .8f)}) * any(speed * .3f, speed), color, 1, .05f, 0});
    }
    void update(float dt) override {
        for (auto& p : sparks.all)
            p.velocity.y -= 12 * dt, p.position += p.velocity * dt, p.opacity -= dt * 2;
        std::erase_if(sparks.all, [](auto& p) { return p.opacity <= 0; });
        sparks.glow = 5, sparks.stretch = .03f;
    }
    const Particles* particles() override { return &sparks; }
};
Script script({"HitSparksComponent",
               "Sparks fly off this object when something hurts it. Use it with HealthComponent or a weapon",
               {{"count", 18, 1, 1000, true, "How many"},
                {"speed", 5, .1f, 100, false, "Meters per second"},
                {"red", 1, 0, 1, false, "Color"},
                {"green", .8f, 0, 1, false, "Color"},
                {"blue", .4f, 0, 1, false, "Color"}},
               ComponentType::Needs::Nothing,
               makeBehaviour<Code>});
}
