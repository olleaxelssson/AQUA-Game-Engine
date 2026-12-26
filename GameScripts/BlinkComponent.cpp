#include <engine/component.hpp>
#include <engine/math.hpp>
using namespace engine;
namespace {
struct Code : Behaviour {
    float shown, away, time;
    bool here = true;
    explicit Code(const Component& c)
        : shown(c.values.at("shown")), away(c.values.at("away")), time(-c.values.at("later")) {}
    void update(float dt) override {
        time += dt;
        if (time >= shown + away)
            time = std::fmod(time, shown + away);
        if (bool now = time < shown; now != here)
            world->show(self, here = now);
    }
    std::vector<float> save() const override { return {time}; }
    void inspect(Values& v) override { v("time", time); }
    void load(const std::vector<float>& v) override { time = v.at(0); }
};
Script script({"BlinkComponent",
               "Comes and goes: lights, warnings and platforms that vanish",
               {{"shown", 1, .02, 600, false, "Seconds that it is there"},
                {"away", 1, .02, 600, false, "Seconds that it is gone"},
                {"later", 0, 0, 600, false, "Seconds to wait before it begins"}},
               ComponentType::Needs::Nothing,
               makeBehaviour<Code>});
}
