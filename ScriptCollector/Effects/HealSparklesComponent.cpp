#include <engine/component.hpp>
#include <engine/math.hpp>
using namespace engine;
namespace {
struct Code : Behaviour {
    int count;
    Color color;
    float last = 0, wait = 0;
    Particles dots;
    std::minstd_rand random{std::random_device{}()};
    explicit Code(const Component& c) : count(int(c.values.at("count"))), color{c.values.at("red"), c.values.at("green"), c.values.at("blue")} {}
    float any(float low, float high) {
        return low + (high - low) * float(random() % 10001) / 10000;
    }
    void start() override { last = world->kept("health"); }
    void update(float dt) override {
        for (auto& p : dots.all)
            p.position.y += dt * 1.1f, p.opacity -= dt * .9f;
        std::erase_if(dots.all, [](auto& p) { return p.opacity <= 0; });
        wait -= dt, dots.glow = 3;
        const float now = world->kept("health");
        if (now <= std::exchange(last, now) || wait > 0 || !world->walker())
            return;
        wait = .3f;
        for (int i = 0; i < count; i++)
            dots.all.push_back({world->walker()->feet() + heading(any(0, 2 * pi)) * any(.3f, .7f) + Vec3{0, any(0, 1.3f), 0}, {}, color, 1, any(.04f, .1f), 0});
    }
    const Particles* particles() override { return &dots; }
};
Script script({"HealSparklesComponent",
               "Lights go up around the player when {health} gets higher",
               {{"count", 16, 1, 500, true, "How many for one time"},
                {"red", .4f, 0, 1, false, "Color"},
                {"green", 1, 0, 1, false, "Color"},
                {"blue", .55f, 0, 1, false, "Color"}},
               ComponentType::Needs::Nothing,
               makeBehaviour<Code>});
}
