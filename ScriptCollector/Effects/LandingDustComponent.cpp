#include <engine/component.hpp>
#include <engine/math.hpp>
using namespace engine;
namespace {
struct Code : Behaviour {
    float speed;
    int count;
    Color color;
    float air = 0;
    Particles dust;
    std::minstd_rand random{std::random_device{}()};
    explicit Code(const Component& c)
        : speed(c.values.at("speed")), count(int(c.values.at("count"))), color{c.values.at("red"), c.values.at("green"), c.values.at("blue")} {}
    float any(float low, float high) {
        return low + (high - low) * float(random() % 10001) / 10000;
    }
    void start() override {
        if (world->plane() != Plane::None)
            throw std::runtime_error("it is for 3D levels");
    }
    void update(float dt) override {
        for (auto& p : dust.all)
            p.velocity = p.velocity * (1 - approach(4, dt)), p.position += p.velocity * dt, p.opacity -= dt * .8f, p.size += dt * .6f;
        std::erase_if(dust.all, [](auto& p) { return p.opacity <= 0; });
        auto* walker = world->walker();
        if (!walker)
            return;
        if (!walker->grounded())
            air += dt;
        else if (std::exchange(air, 0.f) > .3f && dust.all.size() < 2000)
            for (int i = 0; i < count; i++)
                dust.all.push_back({walker->feet() + Vec3{0, .1f, 0}, heading(float(i) * 2 * pi / float(count)) * (speed * any(.6f, 1.2f)) + Vec3{0, .4f, 0}, color, .5f, .25f, any(0, 6)});
    }
    const Particles* particles() override { return &dust; }
};
Script script({"LandingDustComponent",
               "Dust flies up around the feet of the player after a jump",
               {{"count", 24, 1, 1000, true, "How many clouds"},
                {"speed", 1.8f, .1f, 50, false, "Meters per second"},
                {"red", .75f, 0, 1, false, "Color"},
                {"green", .68f, 0, 1, false, "Color"},
                {"blue", .55f, 0, 1, false, "Color"}},
               ComponentType::Needs::Nothing,
               makeBehaviour<Code>});
}
