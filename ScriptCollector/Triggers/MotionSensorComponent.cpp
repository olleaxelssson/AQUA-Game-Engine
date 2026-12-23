#include <engine/component.hpp>
#include <engine/math.hpp>
using namespace engine;
namespace {
struct Code : Behaviour {
    float reach, speed, seconds;
    int channel;
    float left = 0;
    std::optional<Vec3> last;
    bool sent = false;
    explicit Code(const Component& c) : reach(c.values.at("reach")), speed(c.values.at("speed")), seconds(c.values.at("seconds")), channel(int(c.values.at("channel"))) {}
    float away() const { return world->walker() ? length(world->middle() - world->position(self)) : 1e9f; }
    void tell(bool now) {
        if (channel && now != sent)
            world->send(channel, sent = now);
    }
    void update(float dt) override {
        left -= dt;
        if (away() < reach) {
            const auto at = world->middle();
            if (last && length(at - *last) > speed * dt)
                left = std::max(seconds, dt);
            last = at;
        } else
            last.reset();
        tell(left > 0);
    }
};
Script script({"MotionSensorComponent",
               "On while the player moves near it. Who stands still is not noticed: an alarm or a lamp",
               {{"reach", 6, .1f, 1000, false, "Meters"},
                {"speed", .5f, .01f, 100, false, "Meters per second that it notices"},
                {"seconds", 1, 0, 600, false, "It stays on this long after that"},
                {"channel", 1, 0, 64, true, "On while somebody moves"}},
               ComponentType::Needs::Nothing,
               makeBehaviour<Code>});
}
