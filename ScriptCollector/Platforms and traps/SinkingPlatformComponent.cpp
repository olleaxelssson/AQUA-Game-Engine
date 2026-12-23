#include <engine/component.hpp>
#include <engine/math.hpp>
using namespace engine;
namespace {
struct Code : Behaviour {
    float speed, depth;
    float now = 0;
    bool stands = false;
    Vec3 home;
    explicit Code(const Component& c) : speed(c.values.at("speed")), depth(c.values.at("depth")) {}
    void start() override { home = world->object(self).transform.position; }
    void touch(size_t other, bool begin) override {
        if (other == player)
            stands = begin;
    }
    void update(float dt) override {
        const float before = now;
        now = std::clamp(now + (stands ? speed : -speed * .6f) * dt, 0.f, depth);
        if (now != before)
            world->move(self, home + Vec3{0, -now, 0}, world->object(self).transform.rotation);
    }
    std::vector<float> save() const override { return {now}; }
    void load(const std::vector<float>& v) override { now = v.at(0); }
};
Script script({"SinkingPlatformComponent",
               "Goes down under the weight of the player and comes up again: a leaf on water or a loose stone. Give it a Static body",
               {{"speed", .8f, .01f, 100, false, "Meters per second"},
                {"depth", 3, .1f, 1000, false, "Meters at the most"}},
               ComponentType::Needs::Still,
               makeBehaviour<Code>});
}
