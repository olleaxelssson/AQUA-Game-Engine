#include <engine/component.hpp>
#include <engine/math.hpp>
using namespace engine;
namespace {
struct Code : Behaviour {
    float radius;
    int count;
    bool night;
    Color color;
    float time = 0, part = 0;
    std::vector<Vec3> seeds;
    Particles dots;
    std::minstd_rand random{std::random_device{}()};
    explicit Code(const Component& c)
        : radius(c.values.at("radius")), count(int(c.values.at("count"))), night(c.values.at("night") > 0), color{c.values.at("red"), c.values.at("green"), c.values.at("blue")} {}
    float any(float low, float high) {
        return low + (high - low) * float(random() % 10001) / 10000;
    }
    void start() override {
        for (int i = 0; i < count; i++)
            seeds.push_back({any(0, 100), any(0, 100), any(0, 100)});
    }
    void update(float dt) override {
        time += dt;
        const float hour = world->air().hour;
        part = std::clamp(part + (!night || hour >= 19 || (hour >= 0 && hour < 5) ? dt : -dt) / 2, 0.f, 1.f);
        dots.glow = 5, dots.all.clear();
        const auto at = world->position(self);
        for (auto& s : seeds) {
            const Vec3 way{std::sin(time * .31f + s.x) + .5f * std::sin(time * .83f + s.y), .4f * std::sin(time * .47f + s.y), std::cos(time * .37f + s.z) + .5f * std::sin(time * .71f + s.x)};
            if (const float light = part * std::max(0.f, std::sin(time * 1.7f + s.y)); light > .02f)
                dots.all.push_back({at + way * (radius / 1.5f), {}, color, light, .06f, 0});
        }
    }
    const Particles* particles() override { return &dots; }
};
Script script({"FirefliesComponent",
               "Small lights that fly around and go on and off, in gardens and forests",
               {{"count", 12, 1, 500, true, "How many"},
                {"radius", 4, .1f, 200, false, "Meters around this object"},
                {"night", 0, 0, 1, true, "Only from 19 to 5 o'clock. The level needs a Day"},
                {"red", .8f, 0, 1, false, "Color"},
                {"green", 1, 0, 1, false, "Color"},
                {"blue", .35f, 0, 1, false, "Color"}},
               ComponentType::Needs::Nothing,
               makeBehaviour<Code>});
}
