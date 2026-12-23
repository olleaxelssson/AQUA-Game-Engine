#include <engine/component.hpp>
#include <engine/math.hpp>
using namespace engine;
namespace {
struct Code : Behaviour {
    float distance, speed, slack;
    explicit Code(const Component& c) : distance(c.values.at("distance")), speed(c.values.at("speed")), slack(c.values.at("slack")) {}
    void start() override {
        if (world->object(self).parent >= 0)
            throw std::runtime_error("it must have no parent");
    }
    void update(float dt) override {
        if (!world->walker())
            return;
        auto t = world->object(self).transform;
        const auto way = world->ground(world->middle() - t.position);
        const float wrong = length(way) - distance;
        if (std::abs(wrong) < slack || length(way) < .01f)
            return;
        const auto step = unit(way) * (wrong > 0 ? 1.f : -1.f);
        if (!world->physics().raycast(t.position, step, .8f, 0xffff, self))
            world->move(self, t.position + step * (speed * dt), t.rotation);
    }
};
Script script({"KeepDistanceComponent",
               "Stays at the same distance from the player: comes nearer when the player goes, and goes back when the player comes",
               {{"distance", 5, .1f, 1000, false, "Meters"},
                {"speed", 3, .01f, 1000, false, "Meters per second"},
                {"slack", .5f, .01f, 100, false, "Meters in which it stands still"}},
               ComponentType::Needs::Still,
               makeBehaviour<Code>});
}
