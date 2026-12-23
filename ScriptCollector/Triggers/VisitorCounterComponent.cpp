#include <engine/component.hpp>
#include <engine/math.hpp>
using namespace engine;
namespace {
struct Code : Behaviour {
    int times, channel;
    bool again;
    std::string name;
    int count = 0, more = 0;
    bool sent = false;
    explicit Code(const Component& c) : times(int(c.values.at("times"))), channel(int(c.values.at("channel"))), again(c.values.at("again") > 0), name(c.text) {}
    void tell(bool now) {
        if (channel && now != sent)
            world->send(channel, sent = now);
    }
    void touch(size_t other, bool begin) override {
        if (begin && other == player)
            more++;
    }
    void update(float) override {
        if (more == 0)
            return;
        if (again && count >= times)
            count = 0;
        count += std::exchange(more, 0);
        if (!name.empty())
            world->keep(name, float(count));
        tell(count >= times);
    }
    std::vector<float> save() const override { return {float(count), float(sent)}; }
    void load(const std::vector<float>& v) override { count = int(v.at(0)); tell(v.at(1) > 0); }
};
Script script({.name = "VisitorCounterComponent",
               .help = "Counts how often the player came to it, and turns a channel on after some times: a secret, a joke or a lap. Text: the name of a number for the count, or nothing",
               .fields = {{"times", 3, 1, 100000, true, "How often"},
                          {"again", 0, 0, 1, true, "After that it counts from 0 again"},
                          {"channel", 1, 0, 64, true, "On after that many times"}},
               .needs = ComponentType::Needs::Solid,
               .make = makeBehaviour<Code>,
               .text = true});
}
