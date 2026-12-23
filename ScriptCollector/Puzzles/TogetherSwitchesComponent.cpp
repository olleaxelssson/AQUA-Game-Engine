#include <engine/component.hpp>
#include <engine/math.hpp>
using namespace engine;
namespace {
struct Code : Behaviour {
    float seconds;
    int from, count, channel;
    float time = 0;
    std::map<int, float> when;
    bool sent = false;
    explicit Code(const Component& c)
        : seconds(c.values.at("seconds")), from(int(c.values.at("from"))), count(int(c.values.at("count"))), channel(int(c.values.at("channel"))) {}
    void sound() {
        if (!world->object(self).sound.file.empty())
            world->play(self);
    }
    void tell(bool now) {
        if (channel && now != sent)
            world->send(channel, sent = now);
    }
    void update(float dt) override {
        time += dt;
        for (int i = from; i < from + count && i <= 64; i++)
            if (world->on(i))
                when[i] = time;
        if (sent || int(when.size()) < std::min(count, 65 - from))
            return;
        float first = time;
        for (auto& [i, at] : when)
            first = std::min(first, at);
        if (time - first <= seconds)
            tell(true), sound();
    }
    std::vector<float> save() const override { return {float(sent)}; }
    void load(const std::vector<float>& v) override { tell(v.at(0) > 0); }
};
Script script({"TogetherSwitchesComponent",
               "Some channels must all go on within a short time: levers for friends, or a run from one to the next",
               {{"from", 1, 1, 64, true, "The first channel"},
                {"count", 2, 2, 64, true, "How many, one after the other"},
                {"seconds", 4, .05f, 3600, false, "From the first until the last"},
                {"channel", 10, 0, 64, true, "On when all came in time"}},
               ComponentType::Needs::Nothing,
               makeBehaviour<Code>});
}
