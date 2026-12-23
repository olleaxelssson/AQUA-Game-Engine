#include <engine/component.hpp>
#include <engine/math.hpp>
using namespace engine;
namespace {
struct Code : Behaviour {
    float speed, every;
    int whose;
    Color color;
    float way = 0;
    std::optional<Vec3> last;
    Particles dust;
    std::minstd_rand random{std::random_device{}()};
    explicit Code(const Component& c)
        : speed(c.values.at("speed")), every(c.values.at("every")), whose(int(c.values.at("whose"))), color{c.values.at("red"), c.values.at("green"), c.values.at("blue")} {}
    float any(float low, float high) {
        return low + (high - low) * float(random() % 10001) / 10000;
    }
    void update(float dt) override {
        for (auto& p : dust.all)
            p.position.y += dt * .3f, p.opacity -= dt * .7f, p.size += dt * .7f;
        std::erase_if(dust.all, [](auto& p) { return p.opacity <= 0; });
        if (whose == 0 && (!world->walker() || !world->walker()->grounded()))
            return void(last.reset());
        const auto at = whose == 0 ? world->walker()->feet() : world->position(self) - Vec3{0, world->object(self).transform.scale.y / 2, 0};
        const float far = last ? length(at - *last) : 0;
        last = at;
        if (far < speed * dt || far > 5)
            return;
        if ((way += far) > every && dust.all.size() < 1000)
            way = 0, dust.all.push_back({at + Vec3{any(-.1f, .1f), .1f, any(-.1f, .1f)}, {}, color, .45f, .25f, any(0, 6)});
    }
    const Particles* particles() override { return &dust; }
};
Script script({"RunningDustComponent",
               "Small clouds behind the player who runs, or behind this object while it moves on the ground",
               {{"whose", 0, 0, 1, true, "Behind whom", "Player\0This object\0"},
                {"speed", 4, .1f, 1000, false, "Meters per second from which they come"},
                {"every", .5f, .05f, 100, false, "Meters between two"},
                {"red", .75f, 0, 1, false, "Color"},
                {"green", .68f, 0, 1, false, "Color"},
                {"blue", .55f, 0, 1, false, "Color"}},
               ComponentType::Needs::Nothing,
               makeBehaviour<Code>});
}
