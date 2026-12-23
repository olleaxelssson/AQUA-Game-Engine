#include <engine/component.hpp>
#include <engine/math.hpp>
using namespace engine;
namespace {
struct Code : Behaviour {
    float height, speed, wait;
    float now = 0, left = 0;
    bool stands = false;
    Vec3 home;
    explicit Code(const Component& c) : height(c.values.at("height")), speed(c.values.at("speed")), wait(c.values.at("wait")) {}
    void start() override { home = world->object(self).transform.position; }
    void touch(size_t other, bool begin) override {
        if (other == player)
            stands = begin;
    }
    void update(float dt) override {
        left = stands ? wait : left - dt;
        const float before = now, most = std::abs(height);
        now = std::clamp(now + (stands ? speed : left > 0 ? 0 : -speed) * dt, 0.f, most);
        if (now != before)
            world->move(self, home + Vec3{0, height < 0 ? -now : now, 0}, world->object(self).transform.rotation);
    }
    std::vector<float> save() const override { return {now}; }
    void load(const std::vector<float>& v) override { now = v.at(0); }
};
Script script({"StepLiftComponent",
               "Goes up while the player stands on it, and comes down after. Give it a Static body",
               {{"height", 4, -1000, 1000, false, "Meters. Below 0 it goes down"},
                {"speed", 2, .01f, 100, false, "Meters per second"},
                {"wait", 1, 0, 600, false, "Seconds that it waits before it goes back"}},
               ComponentType::Needs::Still,
               makeBehaviour<Code>});
}
