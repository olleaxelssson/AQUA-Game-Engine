#include <engine/component.hpp>
#include <engine/math.hpp>
using namespace engine;
namespace {
struct Code : Behaviour {
    float seconds, lasts, time = 0;
    bool again, sent = false;
    int channel;
    explicit Code(const Component& c)
        : seconds(c.values.at("seconds")), lasts(c.values.at("lasts")), again(c.values.at("again") > 0), channel(int(c.values.at("channel"))) {}
    void update(float dt) override {
        time += dt;
        if (again && lasts > 0 && time >= seconds + lasts)
            time = 0;
        if (bool on = time >= seconds && (lasts <= 0 || time < seconds + lasts); on != sent)
            world->send(channel, sent = on);
    }
    std::vector<float> save() const override { return {time}; }
    void inspect(Values& v) override { v("time", time); }
    void load(const std::vector<float>& v) override { time = v.at(0); }
};
Script script({"TimerComponent",
               "Turns a channel on after some time",
               {{"seconds", 5, 0, 3600, false, "Until it goes on"},
                {"lasts", 0, 0, 3600, false, "Seconds that it stays on. 0: always"},
                {"again", 0, 0, 1, true, "Start over after it went off"},
                {"channel", 1, 1, 64, true, "Components with the same number react"}},
               ComponentType::Needs::Nothing,
               makeBehaviour<Code>});
}
