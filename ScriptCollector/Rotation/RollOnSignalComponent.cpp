#include <engine/component.hpp>
#include <engine/math.hpp>
using namespace engine;
namespace {
struct Code : Behaviour {
    float seconds;
    int turns, axis, channel;
    float part = 1;
    Vec3 home;
    bool was = false;
    explicit Code(const Component& c)
        : seconds(c.values.at("seconds")), turns(int(c.values.at("turns"))), axis(int(c.values.at("axis"))), channel(int(c.values.at("channel"))) {}
    bool went() {
        const bool now = world->on(channel);
        return now != std::exchange(was, now) && now;
    }
    void start() override { home = world->object(self).transform.rotation; }
    void update(float dt) override {
        if (went() && part >= 1)
            part = 0, home = world->object(self).transform.rotation, sound();
        if (part >= 1)
            return;
        part = std::min(1.f, part + dt / seconds);
        const float a = part < 1 ? ease(part) * float(turns) * 2 * pi : 0;
        world->move(self, world->object(self).transform.position, home + Vec3{axis == 0 ? a : 0, axis == 1 ? a : 0, axis == 2 ? a : 0});
    }
    std::vector<float> save() const override { return {float(was), part, home.x, home.y, home.z}; }
    void load(const std::vector<float>& v) override { was = v.at(0) > 0, part = v.at(1), home = {v.at(2), v.at(3), v.at(4)}; }
};
Script script({"RollOnSignalComponent",
               "Turns around once, quickly, when a channel goes on: a trick, a flip or a prize",
               {{"turns", 1, 1, 100, true, "Whole turns"},
                {"seconds", .6f, .05f, 60, false, "For all of them"},
                {"axis", 2, 0, 2, true, "The axis that it turns around", "X\0Y\0Z\0"},
                {"channel", 1, 1, 64, true, "When this channel goes on"}},
               ComponentType::Needs::Still,
               makeBehaviour<Code>});
}
