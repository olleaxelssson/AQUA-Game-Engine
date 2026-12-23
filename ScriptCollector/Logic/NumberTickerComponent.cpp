#include <engine/component.hpp>
#include <engine/math.hpp>
using namespace engine;
namespace {
struct Code : Behaviour {
    float speed, least, most, first;
    int channel;
    std::string name;
    explicit Code(const Component& c)
        : speed(c.values.at("speed")), least(c.values.at("least")), most(c.values.at("most")), first(c.values.at("first")), channel(int(c.values.at("channel"))), name(c.text) {}
    bool on() const { return !channel || world->on(channel); }
    void start() override {
        if (name.empty())
            throw std::runtime_error("write the name of the number");
        world->keep(name, world->kept(name, first));
    }
    void update(float dt) override {
        if (on())
            world->keep(name, std::clamp(world->kept(name) + speed * dt, std::min(least, most), std::max(least, most)));
    }
};
Script script({.name = "NumberTickerComponent",
               .help = "Changes a kept number a little all the time: hunger, a timer or warmth. Text: the name of the number",
               .fields = {{"speed", -1, -100000, 100000, false, "How much each second"},
                          {"least", 0, -1000000, 1000000, false, "It does not go below this"},
                          {"most", 100, -1000000, 1000000, false, "It does not go above this"},
                          {"first", 100, -1000000, 1000000, false, "At the start, when the number is new"},
                          {"channel", 0, 0, 64, true, "Only while this channel is on. 0: always"}},
               .make = makeBehaviour<Code>,
               .text = true});
}
