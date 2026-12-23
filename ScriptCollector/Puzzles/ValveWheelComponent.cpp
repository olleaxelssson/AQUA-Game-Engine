#include <engine/component.hpp>
#include <engine/math.hpp>
using namespace engine;
namespace {
struct Code : Behaviour {
    float seconds, turns, back, reach;
    int axis, channel;
    std::string name;
    float part = 0;
    Vec3 home;
    bool sent = false;
    explicit Code(const Component& c)
        : seconds(c.values.at("seconds")), turns(c.values.at("turns")), back(c.values.at("back")), reach(c.values.at("reach")), axis(int(c.values.at("axis"))), channel(int(c.values.at("channel"))), name(c.text) {}
    float away() const { return world->walker() ? length(world->middle() - world->position(self)) : 1e9f; }
    void tell(bool now) {
        if (channel && now != sent)
            world->send(channel, sent = now);
    }
    void start() override { home = world->object(self).transform.rotation; }
    void update(float dt) override {
        const float far = away(), before = part;
        const bool near = far < reach && part < 1;
        if (near)
            world->hint(Act::Use, "Hold to turn", far);
        part = std::clamp(part + (near && world->held(Act::Use) ? dt : -dt * back) / seconds, 0.f, 1.f);
        if (!name.empty())
            world->keep(name, std::round(part * 100));
        tell(part >= 1);
        if (part == before)
            return;
        const float a = part * turns * 2 * pi;
        world->move(self, world->object(self).transform.position, home + Vec3{axis == 0 ? a : 0, axis == 1 ? a : 0, axis == 2 ? a : 0});
    }
    std::vector<float> save() const override { return {part, float(sent)}; }
    void load(const std::vector<float>& v) override { part = v.at(0); tell(v.at(1) > 0); }
};
Script script({.name = "ValveWheelComponent",
               .help = "The player holds E to turn it until it is open: water, gas or a heavy gate. Text: a number that goes from 0 to 100 with it, or nothing",
               .fields = {{"seconds", 3, .1f, 600, false, "Until it is open"},
                          {"turns", 2, .1f, 100, false, "Whole turns"},
                          {"back", 0, 0, 10, false, "How fast it closes by itself. 1: as fast as it opened"},
                          {"reach", 2, .1f, 100, false, "Meters from the player"},
                          {"axis", 2, 0, 2, true, "The axis that it turns around", "X\0Y\0Z\0"},
                          {"channel", 1, 0, 64, true, "On while it is open"}},
               .needs = ComponentType::Needs::Still,
               .make = makeBehaviour<Code>,
               .text = true});
}
