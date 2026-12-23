#include <engine/component.hpp>
#include <engine/math.hpp>
using namespace engine;
namespace {
struct Code : Behaviour {
    float seconds, reach;
    int channel;
    float time = 0;
    Vec3 last;
    bool sent = false;
    explicit Code(const Component& c) : seconds(c.values.at("seconds")), reach(c.values.at("reach")), channel(int(c.values.at("channel"))) {}
    float away() const { return world->walker() ? length(world->middle() - world->position(self)) : 1e9f; }
    void tell(bool now) {
        if (channel && now != sent)
            world->send(channel, sent = now);
    }
    void update(float dt) override {
        const bool near = away() < reach;
        if (near) {
            const auto at = world->middle();
            time = length(at - std::exchange(last, at)) < .1f * dt ? time + dt : 0;
        }
        tell(near && time >= seconds);
    }
};
Script script({"StandStillTriggerComponent",
               "On when the player stands still near it for some time: a meditation, a hiding place or a secret",
               {{"seconds", 2, .1f, 3600, false, "How long"},
                {"reach", 2, .1f, 1000, false, "Meters"},
                {"channel", 1, 0, 64, true, "On while the player stands still long enough"}},
               ComponentType::Needs::Nothing,
               makeBehaviour<Code>});
}
