#include <engine/component.hpp>
#include <engine/math.hpp>
using namespace engine;
namespace {
struct Code : Behaviour {
    float speed, stop;
    int channel, arrived;
    bool turns;
    std::string name;
    size_t target = 0;
    bool sent = false;
    explicit Code(const Component& c)
        : speed(c.values.at("speed")), stop(c.values.at("stop")), channel(int(c.values.at("channel"))), arrived(int(c.values.at("arrived"))), turns(c.values.at("turns") > 0), name(c.text) {}
    bool on() const { return !channel || world->on(channel); }
    void tell(bool now) {
        if (arrived && now != sent)
            world->send(arrived, sent = now);
    }
    void start() override {
        if (world->object(self).parent >= 0)
            throw std::runtime_error("it must have no parent");
        const auto all = world->find(name);
        if (all.empty())
            throw std::runtime_error(name.empty() ? "write the name of an object" : "no object is named " + name);
        target = all[0];
    }
    void update(float dt) override {
        if (!on())
            return;
        auto t = world->object(self).transform;
        const auto way = world->position(target) - t.position;
        const float far = length(way) - stop;
        tell(far <= .02f);
        if (far <= .02f)
            return;
        t.position += unit(way) * std::min(far, speed * dt);
        if (turns && world->plane() == Plane::None && length(flat(way)) > .01f)
            t.rotation.y = -yawOf(way);
        world->move(self, t.position, t.rotation);
    }
    std::vector<float> save() const override { return {float(sent)}; }
    void load(const std::vector<float>& v) override { tell(v.at(0) > 0); }
};
Script script({.name = "MoveToObjectComponent",
               .help = "Goes to another object in a straight line and stops there. Text: the name of that object",
               .fields = {{"speed", 2, .01f, 1000, false, "Meters per second"},
                          {"stop", .1f, 0, 1000, false, "Meters from it"},
                          {"turns", 1, 0, 1, true, "It looks where it goes"},
                          {"channel", 0, 0, 64, true, "Only while this channel is on. 0: always"},
                          {"arrived", 0, 0, 64, true, "On when it is there. 0: none"}},
               .needs = ComponentType::Needs::Still,
               .make = makeBehaviour<Code>,
               .text = true, .names = true});
}
