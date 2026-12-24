#include <engine/component.hpp>
#include <engine/math.hpp>
using namespace engine;
namespace {
struct Code : Behaviour {
    float green, yellow, red, later;
    int go;
    float time = 0;
    bool sent = false;
    explicit Code(const Component& c)
        : green(c.values.at("green")), yellow(c.values.at("yellow")), red(c.values.at("red")), later(c.values.at("later")), go(int(c.values.at("go"))) {}
    void tell(bool now) {
        if (go && now != sent)
            world->send(go, sent = now);
    }
    void start() override { time = later; }
    void update(float dt) override {
        time = std::fmod(time + dt, green + yellow * 2 + red);
        const bool goes = time < green, stops = time >= green + yellow && time < green + yellow + red;
        world->tint(self, {goes ? Color{.15f, .9f, .3f} : stops ? Color{1, .12f, .1f} : Color{1, .75f, .1f}, .95f, 1.5f});
        tell(goes);
    }
    std::vector<float> save() const override { return {time, float(sent)}; }
    void load(const std::vector<float>& v) override { time = v.at(0); tell(v.at(1) > 0); }
};
Script script({"TrafficLightComponent",
               "Goes from green to yellow and red, and turns a channel on while it is green: a street, a race or a factory",
               {{"green", 5, .1f, 3600, false, "Seconds"},
                {"yellow", 1, .05f, 3600, false, "Seconds"},
                {"red", 5, .1f, 3600, false, "Seconds"},
                {"later", 0, 0, 3600, false, "Seconds that it is ahead of the others"},
                {"go", 0, 0, 64, true, "On while it is green. 0: none"}},
               ComponentType::Needs::Nothing,
               makeBehaviour<Code>});
}
