#include <engine/component.hpp>
#include <engine/math.hpp>
using namespace engine;
namespace {
struct Code : Behaviour {
    float size, seconds, time = 0;
    int channel;
    Vec3 home;
    explicit Code(const Component& c)
        : size(c.values.at("size")), seconds(c.values.at("seconds")), channel(int(c.values.at("channel"))) {}
    void start() override { home = world->object(self).transform.scale; }
    void update(float dt) override {
        time = !channel || world->on(channel) ? std::fmod(time + dt, seconds) : 0;
        world->resize(self, home * mix(1.f, size, .5f - .5f * std::cos(time / seconds * 2 * pi)));
    }
};
Script script({"Pulse",
               "Grows and shrinks, like a heart",
               {{"size", 1.2, .05, 20, false, "The largest size. 1: as it is"},
                {"seconds", 1, .05, 600, false, "The time for one beat"},
                {"channel", 0, 0, 64, true, "0: always. Else only while a Switch has this channel on."}},
               ComponentType::Needs::Still,
               makeBehaviour<Code>});
} // namespace
