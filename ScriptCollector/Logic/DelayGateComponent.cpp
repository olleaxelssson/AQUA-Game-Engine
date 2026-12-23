#include <engine/component.hpp>
#include <engine/math.hpp>
#include <deque>
using namespace engine;
namespace {
struct Code : Behaviour {
    float seconds;
    int first, channel;
    float time = 0;
    bool last = false;
    std::deque<std::pair<float, bool>> all;
    bool sent = false;
    explicit Code(const Component& c) : seconds(c.values.at("seconds")), first(int(c.values.at("first"))), channel(int(c.values.at("channel"))) {}
    void tell(bool now) {
        if (channel && now != sent)
            world->send(channel, sent = now);
    }
    void update(float dt) override {
        time += dt;
        if (const bool now = world->on(first); now != std::exchange(last, now))
            all.push_back({time + seconds, now});
        while (!all.empty() && all.front().first <= time)
            tell(all.front().second), all.pop_front();
    }
};
Script script({"DelayGateComponent",
               "Goes on and off as another channel does, but some seconds later: lights one after another",
               {{"first", 1, 1, 64, true, "The other channel"},
                {"seconds", 1, .02f, 3600, false, "How much later"},
                {"channel", 2, 0, 64, true, "On that much later"}},
               ComponentType::Needs::Nothing,
               makeBehaviour<Code>});
}
