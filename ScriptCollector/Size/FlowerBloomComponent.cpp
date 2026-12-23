#include <engine/component.hpp>
#include <engine/math.hpp>
using namespace engine;
namespace {
struct Code : Behaviour {
    float opens, closes, closed, seconds;
    float part = 0;
    Vec3 full;
    explicit Code(const Component& c) : opens(c.values.at("opens")), closes(c.values.at("closes")), closed(c.values.at("closed")), seconds(c.values.at("seconds")) {}
    void start() override { full = world->object(self).transform.scale; }
    void update(float dt) override {
        const float hour = world->air().hour;
        const bool open = hour < 0 || (opens < closes ? hour >= opens && hour < closes : hour >= opens || hour < closes);
        part = std::clamp(part + (open ? dt : -dt) / seconds, 0.f, 1.f);
        world->resize(self, full * mix(closed, 1.f, ease(part)));
    }
    std::vector<float> save() const override { return {part}; }
    void load(const std::vector<float>& v) override { part = v.at(0); }
};
Script script({"FlowerBloomComponent",
               "Opens in the morning and closes in the evening. The level needs a Day",
               {{"opens", 6, 0, 24, false, "The hour"},
                {"closes", 19, 0, 24, false, "The hour"},
                {"closed", .3f, .01f, 1, false, "The part of its size in the night"},
                {"seconds", 5, .05f, 600, false, "For opening"}},
               ComponentType::Needs::Still,
               makeBehaviour<Code>});
}
