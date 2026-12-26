#include <engine/component.hpp>
#include <engine/math.hpp>
using namespace engine;
namespace {
struct Code : Behaviour {
    float seconds, left;
    int channel, done;
    bool sent = false;
    explicit Code(const Component& c) : seconds(c.values.at("seconds")), left(seconds), channel(int(c.values.at("channel"))), done(int(c.values.at("done"))) {}
    void update(float dt) override {
        if (!sent && (!channel || world->on(channel)))
            left = std::max(0.f, left - dt);
        world->keep("time", std::ceil(left));
        if (left > 0 || sent)
            return;
        if (done)
            world->send(done, sent = true);
        else
            world->sendBack(), left = seconds;
    }
    std::vector<float> save() const override { return {left, float(sent)}; }
    void inspect(Values& v) override { v("left", left), v("sent", sent); }
    void load(const std::vector<float>& v) override {
        left = v.at(0);
        if (v.at(1) > 0 && done)
            world->send(done, sent = true);
    }
};
Script script({"CountdownTimerComponent",
               "A time limit. A Text with {time} shows the seconds that are left",
               {{"seconds", 60, 1, 36000, false, "The time"},
                {"channel", 0, 0, 64, true, "Runs while this channel is on. 0: always"},
                {"done", 0, 0, 64, true, "On when the time is over. 0: the player goes back to the last Checkpoint, and the time begins again"}},
               ComponentType::Needs::Nothing,
               makeBehaviour<Code>});
}
