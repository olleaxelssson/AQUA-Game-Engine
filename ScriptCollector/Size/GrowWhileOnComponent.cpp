#include <engine/component.hpp>
#include <engine/math.hpp>
using namespace engine;
namespace {
struct Code : Behaviour {
    float x, y, z, seconds;
    int channel;
    float part = 0;
    Vec3 full;
    explicit Code(const Component& c)
        : x(c.values.at("x")), y(c.values.at("y")), z(c.values.at("z")), seconds(c.values.at("seconds")), channel(int(c.values.at("channel"))) {}
    void start() override { full = world->object(self).transform.scale; }
    void update(float dt) override {
        const float before = part;
        part = std::clamp(part + (world->on(channel) ? dt : -dt) / seconds, 0.f, 1.f);
        const float now = ease(part);
        if (part != before)
            world->resize(self, {full.x * mix(1.f, x, now), full.y * mix(1.f, y, now), full.z * mix(1.f, z, now)});
    }
    std::vector<float> save() const override { return {part}; }
    void load(const std::vector<float>& v) override { part = v.at(0); }
};
Script script({"GrowWhileOnComponent",
               "Gets larger while a channel is on, and goes back after",
               {{"x", 1, .01f, 1000, false, "Times its size"},
                {"y", 2, .01f, 1000, false, "Times its size"},
                {"z", 1, .01f, 1000, false, "Times its size"},
                {"seconds", .5f, .02f, 600, false, "For the way"},
                {"channel", 1, 1, 64, true, "While this channel is on"}},
               ComponentType::Needs::Still,
               makeBehaviour<Code>});
}
