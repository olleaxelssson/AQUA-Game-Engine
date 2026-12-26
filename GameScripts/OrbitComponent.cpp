#include <engine/component.hpp>
#include <engine/math.hpp>
using namespace engine;
namespace {
struct Code : Behaviour {
    float radius, seconds, part = 0;
    int channel;
    Vec3 home;
    explicit Code(const Component& c)
        : radius(c.values.at("radius")), seconds(c.values.at("seconds")), channel(int(c.values.at("channel"))) {}
    void start() override { home = world->object(self).transform.position; }
    void update(float dt) override {
        if (!channel || world->on(channel))
            part = std::fmod(part + dt / seconds, 1.f);
        const float angle = part * 2 * pi;
        world->move(self, home + Vec3{std::cos(angle), 0, std::sin(angle)} * radius, world->object(self).transform.rotation);
    }
    std::vector<float> save() const override { return {part}; }
    void inspect(Values& v) override { v("part", part); }
    void load(const std::vector<float>& v) override { part = v.at(0); }
};
Script script({"OrbitComponent",
               "Goes around the place where it stands",
               {{"radius", 2, 0, 1000, false, "Meters"},
                {"seconds", 4, .1, 3600, false, "The time for one round"},
                {"channel", 0, 0, 64, true, "0: always. Else only while a Switch has this channel on."}},
               ComponentType::Needs::Still,
               makeBehaviour<Code>});
}
