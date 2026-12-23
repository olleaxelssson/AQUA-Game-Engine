#include <engine/component.hpp>
#include <engine/math.hpp>
using namespace engine;
namespace {
struct Code : Behaviour {
    int first, times, channel;
    bool again;
    std::string name;
    int count = 0;
    bool before = false;
    bool sent = false;
    explicit Code(const Component& c)
        : first(int(c.values.at("first"))), times(int(c.values.at("times"))), channel(int(c.values.at("channel"))), again(c.values.at("again") > 0), name(c.text) {}
    void tell(bool now) {
        if (channel && now != sent)
            world->send(channel, sent = now);
    }
    void update(float) override {
        const bool now = world->on(first), more = now && !before;
        before = now;
        if (!more)
            return;
        if (again && count >= times)
            count = 0;
        count++;
        if (!name.empty())
            world->keep(name, float(count));
        tell(count >= times);
    }
    std::vector<float> save() const override { return {float(count), float(sent), float(before)}; }
    void load(const std::vector<float>& v) override { count = int(v.at(0)); tell(v.at(1) > 0); before = v.at(2) > 0; }
};
Script script({.name = "SignalCounterComponent",
               .help = "Goes on after another channel went on some times: three hits, five levers or ten laps. Text: the name of a number for the count, or nothing",
               .fields = {{"first", 1, 1, 64, true, "The other channel"},
                          {"times", 3, 1, 100000, true, "How often"},
                          {"again", 0, 0, 1, true, "It begins to count from 0 after that"},
                          {"channel", 2, 0, 64, true, "On after that many times"}},
               .make = makeBehaviour<Code>,
               .text = true});
}
