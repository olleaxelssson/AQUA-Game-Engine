#include <engine/component.hpp>
#include <engine/math.hpp>
using namespace engine;
namespace {
struct Code : Behaviour {
    float delay, away, time = -1; // Negative: nobody stood on it.
    bool gone = false;
    Vec3 home;
    explicit Code(const Component& c) : delay(c.values.at("delay")), away(c.values.at("away")) {}
    void start() override {
        if (world->object(self).parent >= 0)
            throw std::runtime_error("it must have no parent");
        if (world->object(self).body != Body::Fixed)
            throw std::runtime_error("its body must be Static");
        home = world->object(self).transform.position;
    }
    void touch(size_t other, bool begin) override {
        if (other == player && begin && time < 0)
            time = 0;
    }
    void update(float dt) override {
        if (time < 0)
            return;
        time += dt;
        const float fall = time - delay;
        auto at = home;
        if (fall < 0)
            at.x += std::sin(time * 60) * .02f; // It shakes first.
        else if (fall < away) {
            at.y -= 4.9f * fall * fall;
            if (fall > 2 && !gone)
                world->show(self, false), gone = true;
        } else if (!gone) // Go home out of sight, else it takes what is in the way along.
            world->show(self, false), gone = true;
        else if (fall > away + .05f)
            world->show(self, true), gone = false, time = -1;
        world->move(self, at, world->object(self).transform.rotation);
    }
    std::vector<float> save() const override { return {time, float(gone)}; }
    void load(const std::vector<float>& v) override { time = v.at(0), gone = v.at(1) > 0; }
};
Script script({"FallingPlatform",
               "Falls after the player stands on it, and comes back later",
               {{"delay", .6f, 0, 60, false, "Seconds until it falls"},
                {"away", 3, .1f, 600, false, "Seconds until it comes back"}},
               ComponentType::Needs::Solid,
               makeBehaviour<Code>});
} // namespace
