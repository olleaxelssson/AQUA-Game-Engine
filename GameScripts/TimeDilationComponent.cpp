#include <engine/component.hpp>
#include <engine/math.hpp>
using namespace engine;
namespace {
struct Code : Behaviour {
    enum When { Channel, Dash, Aim } when;
    float times, seconds, again, now = 1, left = 0, wait = 0;
    int channel;
    bool was = false;
    explicit Code(const Component& c)
        : when(When(int(c.values.at("when")))), times(c.values.at("times")), seconds(c.values.at("seconds")), again(c.values.at("again")), channel(int(c.values.at("channel"))) {}
    void start() override {
        if (when == Channel && !channel)
            throw std::runtime_error("choose a channel or a key");
    }
    void update(float dt) override {
        const float real = dt / world->slowed();
        const bool on = when == Channel ? world->on(channel) : world->held(when == Dash ? Act::Dash : Act::Aim), press = !std::exchange(was, on) && on;
        wait -= real, left -= real;
        if (press && wait <= 0)
            left = seconds, wait = seconds + again;
        if (!on)
            left = 0;
        now += std::clamp((left > 0 ? times : 1) - now, -4 * real, 4 * real);
        if (now != 1)
            world->slow(now);
    }
};
Script script({"TimeDilationComponent",
               "The whole game runs slowly for some seconds, while a channel is on or a key is down",
               {{"when", 0, 0, 2, true, "What starts it", "A channel\0The dash key, Q\0The right mouse button\0"},
                {"times", .3f, .05f, 1, false, "Times the usual speed"},
                {"seconds", 3, .1f, 600, false, "The longest time, on a real clock"},
                {"again", 5, 0, 600, false, "Seconds until the next one"},
                {"channel", 0, 0, 64, true, "Starts it, when that is chosen"}},
               ComponentType::Needs::Nothing,
               makeBehaviour<Code>});
}
