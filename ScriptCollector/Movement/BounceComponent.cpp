#include <engine/component.hpp>
#include <engine/math.hpp>
using namespace engine;
namespace {
struct Code : Behaviour {
    float height, seconds;
    int channel;
    float time = 0, floor = 0;
    explicit Code(const Component& c) : height(c.values.at("height")), seconds(c.values.at("seconds")), channel(int(c.values.at("channel"))) {}
    bool on() const { return !channel || world->on(channel); }
    void start() override { floor = world->object(self).transform.position.y; }
    void update(float dt) override {
        if (!on() && time <= 0)
            return;
        if ((time += dt) >= seconds)
            time = on() ? std::fmod(time, seconds) : 0;
        auto t = world->object(self).transform;
        const float part = time / seconds;
        t.position.y = floor + height * 4 * part * (1 - part);
        world->move(self, t.position, t.rotation);
    }
    std::vector<float> save() const override { return {time}; }
    void load(const std::vector<float>& v) override { time = v.at(0); }
};
Script script({"BounceComponent",
               "Hops up and down like a ball",
               {{"height", 1, .05f, 100, false, "Meters up"},
                {"seconds", .8f, .05f, 60, false, "For one hop"},
                {"channel", 0, 0, 64, true, "Only while this channel is on. 0: always"}},
               ComponentType::Needs::Still,
               makeBehaviour<Code>});
}
