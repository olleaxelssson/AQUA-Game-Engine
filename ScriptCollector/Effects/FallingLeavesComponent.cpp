#include <engine/component.hpp>
#include <engine/math.hpp>
using namespace engine;
namespace {
struct Code : Behaviour {
    float radius, height, amount, size;
    int channel;
    Color color;
    float owed = 0, time = 0;
    Particles leaves;
    std::minstd_rand random{std::random_device{}()};
    explicit Code(const Component& c)
        : radius(c.values.at("radius")), height(c.values.at("height")), amount(c.values.at("amount")), size(c.values.at("size")), channel(int(c.values.at("channel"))), color{c.values.at("red"), c.values.at("green"), c.values.at("blue")} {}
    float any(float low, float high) {
        return low + (high - low) * float(random() % 10001) / 10000;
    }
    bool on() const { return !channel || world->on(channel); }
    void update(float dt) override {
        time += dt;
        const auto at = world->position(self);
        for (auto& p : leaves.all) {
            const float a = time * 2 + p.size * 60;
            p.position += Vec3{std::sin(a) * .9f, -.7f - .4f * std::cos(a * 2), std::cos(a * .7f) * .9f} * dt;
            p.angle += std::sin(a) * 3 * dt;
        }
        std::erase_if(leaves.all, [&](auto& p) { return p.position.y < at.y - world->object(self).transform.scale.y / 2; });
        owed = on() ? std::min(owed + amount * dt, 20.f) : 0;
        for (; owed >= 1 && leaves.all.size() < 2000; owed--)
            leaves.all.push_back({at + Vec3{any(-radius, radius), height, any(-radius, radius)}, {}, color * any(.7f, 1.1f), 1, size * any(.7f, 1.3f), any(0, 6)});
    }
    const Particles* particles() override { return &leaves; }
};
Script script({"FallingLeavesComponent",
               "Leaves come loose and float down around this object: trees in autumn, petals or ash",
               {{"radius", 3, .1f, 200, false, "Meters around it"},
                {"height", 4, .1f, 200, false, "Meters over it where they begin"},
                {"amount", 3, 0, 500, false, "New ones each second"},
                {"size", .14f, .01f, 10, false, "Meters across"},
                {"red", .9f, 0, 1, false, "Color"},
                {"green", .55f, 0, 1, false, "Color"},
                {"blue", .15f, 0, 1, false, "Color"},
                {"channel", 0, 0, 64, true, "Only while this channel is on. 0: always"}},
               ComponentType::Needs::Nothing,
               makeBehaviour<Code>});
}
