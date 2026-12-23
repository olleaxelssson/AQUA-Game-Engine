#include <engine/component.hpp>
#include <engine/math.hpp>
using namespace engine;
namespace {
struct Code : Behaviour {
    float speed, seconds;
    int axis, channel;
    float now = 0;
    explicit Code(const Component& c)
        : speed(c.values.at("speed")), seconds(c.values.at("seconds")), axis(int(c.values.at("axis"))), channel(int(c.values.at("channel"))) {}
    bool on() const { return !channel || world->on(channel); }
    void update(float dt) override {
        now = std::clamp(now + (on() ? dt : -dt) / seconds, 0.f, 1.f);
        if (now <= 0)
            return;
        auto t = world->object(self).transform;
        const float step = speed * now * pi / 180 * dt;
        t.rotation += Vec3{axis == 0 ? step : 0, axis == 1 ? step : 0, axis == 2 ? step : 0};
        world->move(self, t.position, t.rotation);
    }
    std::vector<float> save() const override { return {now}; }
    void load(const std::vector<float>& v) override { now = v.at(0); }
};
Script script({"SpinUpComponent",
               "Turns faster and faster while a channel is on, and slows down after: a fan, a saw or a wheel",
               {{"speed", 720, -10000, 10000, false, "Degrees per second at the most"},
                {"seconds", 2, .05f, 600, false, "Until it is that fast"},
                {"axis", 1, 0, 2, true, "The axis that it turns around", "X\0Y\0Z\0"},
                {"channel", 0, 0, 64, true, "Only while this channel is on. 0: always"}},
               ComponentType::Needs::Still,
               makeBehaviour<Code>});
}
