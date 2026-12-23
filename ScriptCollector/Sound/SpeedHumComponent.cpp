#include <engine/component.hpp>
#include <engine/math.hpp>
using namespace engine;
namespace {
struct Code : Behaviour {
    float speed, quiet;
    float now = -1;
    Vec3 last;
    explicit Code(const Component& c) : speed(c.values.at("speed")), quiet(c.values.at("quiet")) {}
    void start() override {
        if (auto& s = world->object(self).sound; s.file.empty() || !s.loop)
            throw std::runtime_error("give the object a Sound with Loop");
        last = world->position(self);
    }
    void update(float dt) override {
        const auto at = world->position(self);
        const float to = std::max(quiet, std::min(1.f, length(at - std::exchange(last, at)) / dt / speed));
        if (now < 0)
            world->play(self, now = quiet);
        now += (to - now) * approach(5, dt);
        world->loudness(self, now);
    }
};
Script script({"SpeedHumComponent",
               "A sound that gets louder the faster this object moves: a motor, a wheel or a wind. The Sound has Loop",
               {{"speed", 10, .1f, 1000, false, "Meters per second for the full volume"},
                {"quiet", .1f, 0, 1, false, "The volume while it stands still"}},
               ComponentType::Needs::Nothing,
               makeBehaviour<Code>});
}
