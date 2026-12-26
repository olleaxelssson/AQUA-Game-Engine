#include <engine/component.hpp>
#include <engine/flat.hpp>
#include <engine/math.hpp>
using namespace engine;
namespace {
struct Code : Behaviour {
    float delay, reach, seconds, age = 0, left = -1;
    bool all, sent = false;
    int channel;
    explicit Code(const Component& c)
        : delay(c.values.at("delay")), reach(c.values.at("reach")), seconds(c.values.at("seconds")), all(c.values.at("all") > 0), channel(int(c.values.at("channel"))) {}
    void update(float dt) override {
        if (sent || world->hidden().contains(self)) {
            if (!sent)
                age = 0, left = -1;
            return;
        }
        if ((age += dt) < delay)
            return;
        const auto at = world->position(self);
        if (left < 0) {
            bool close = world->walker() && length(world->middle() - at) < reach + .6f;
            if (all && !close)
                for (auto& [i, far] : world->around(at, reach))
                    close |= i != self && (findComponent(world->object(i), "EnemyAIComponent") || (world->object(i).body == Body::Dynamic && length(world->physics().velocity(i)) > 1));
            if (!close)
                return world->tint(self, {{1, .2f, .1f}, .5f, std::fmod(age, 1.5f) < .15f ? 3.f : 0.f});
            left = seconds;
            if (!world->object(self).sound.file.empty())
                world->play(self);
        }
        left = std::max(0.f, left - dt);
        world->tint(self, {{1, .2f, .1f}, .8f, std::fmod(left, .16f) < .08f ? 5.f : 0.f});
        if (left <= 0)
            world->send(channel, sent = true);
    }
    std::vector<float> save() const override { return {float(sent)}; }
    void inspect(Values& v) override { v("sent", sent); }
    void load(const std::vector<float>& v) override {
        if (v.at(0) > 0)
            world->send(channel, sent = true);
    }
};
Script script({"TrapTriggerComponent",
               "Waits until somebody is near, blinks, and turns a channel on. Give ExplosionComponent the same channel",
               {{"delay", 1, 0, 600, false, "Seconds until it works"},
                {"reach", 2, .1f, 100, false, "Meters"},
                {"seconds", .5f, 0, 60, false, "Time to run away"},
                {"all", 1, 0, 1, true, "Also for enemies and moving dynamic objects. Off: only for the player"},
                {"channel", 1, 1, 64, true, "On from then"}},
               ComponentType::Needs::Nothing,
               makeBehaviour<Code>});
}
