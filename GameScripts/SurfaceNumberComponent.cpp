#include <engine/component.hpp>
#include <engine/math.hpp>
using namespace engine;
namespace {
struct Code : Behaviour {
    float from, to, seconds, now = 0, way = 1;
    int number, channel;
    bool back;
    explicit Code(const Component& c)
        : from(c.values.at("from")), to(c.values.at("to")), seconds(c.values.at("seconds")), number(int(c.values.at("number"))),
          channel(int(c.values.at("channel"))), back(c.values.at("back") != 0) {}
    void update(float dt) override {
        const float step = dt / seconds;
        if (!back)
            now = std::clamp(now + (!channel || world->on(channel) ? step : -step), 0.f, 1.f);
        else if (!channel || world->on(channel)) {
            now += way * step;
            if (now >= 1 || now <= 0)
                now = std::clamp(now, 0.f, 1.f), way = now > 0 ? -1.f : 1.f;
        }
        world->dial(self, number, from + (to - from) * now);
    }
    std::vector<float> save() const override { return {now, way}; }
    void inspect(Values& v) override { v("now", now), v("way", way); }
    void load(const std::vector<float>& v) override { now = v.at(0), way = v.at(1); }
};
Script script({"SurfaceNumberComponent",
               "Changes a number of the object's own surface: things that dissolve, shields that light up, lava that wakes",
               {{"number", 1, 1, 4, true, "Which Changing number of the surface"},
                {"from", 0, -10000, 10000, false, "Its value at first"},
                {"to", 1, -10000, 10000, false, "Its value at the end"},
                {"seconds", 1, .01f, 600, false, "From the one to the other"},
                {"back", 0, 0, 1, true, "1: back and forth, again and again"},
                {"channel", 0, 0, 64, true, "0: from the start. Else while a Switch has it on, and back when it is off"}},
               ComponentType::Needs::Nothing,
               makeBehaviour<Code>});
}
