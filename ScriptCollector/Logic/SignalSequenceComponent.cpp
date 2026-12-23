#include <engine/component.hpp>
#include <engine/math.hpp>
using namespace engine;
namespace {
struct Code : Behaviour {
    float seconds;
    int from, count, channel;
    bool loop;
    float time = 0;
    int now = 0;
    explicit Code(const Component& c)
        : seconds(c.values.at("seconds")), from(int(c.values.at("from"))), count(int(c.values.at("count"))), channel(int(c.values.at("channel"))), loop(c.values.at("loop") > 0) {}
    void light(int next) {
        if (now)
            world->send(now, false);
        if ((now = next))
            world->send(now, true);
    }
    void update(float dt) override {
        if (!world->on(channel)) {
            time = 0;
            return light(0);
        }
        const int step = int(time / seconds) % (loop ? count : 1000000);
        time += dt;
        if (const int next = step < count && from + step <= 64 ? from + step : 0; next != now)
            light(next);
    }
};
Script script({"SignalSequenceComponent",
               "Turns channels on one after another, such as 5, 6, 7 and 8: running lights, a show or a line of traps",
               {{"from", 5, 1, 64, true, "The first channel"},
                {"count", 4, 1, 64, true, "How many"},
                {"seconds", .5f, .02f, 3600, false, "How long each is on"},
                {"loop", 1, 0, 1, true, "It begins again after the last"},
                {"channel", 1, 1, 64, true, "While this channel is on. When it goes off it begins anew"}},
               ComponentType::Needs::Nothing,
               makeBehaviour<Code>});
}
