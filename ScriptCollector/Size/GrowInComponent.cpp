#include <engine/component.hpp>
#include <engine/math.hpp>
using namespace engine;
namespace {
struct Code : Behaviour {
    float seconds, later, over;
    int channel;
    float time = 0;
    Vec3 full;
    explicit Code(const Component& c) : seconds(c.values.at("seconds")), later(c.values.at("later")), over(c.values.at("over")), channel(int(c.values.at("channel"))) {}
    void start() override {
        full = world->object(self).transform.scale;
        world->resize(self, full * .001f);
    }
    void update(float dt) override {
        if (time >= later + seconds || (channel && time <= 0 && !world->on(channel)))
            return;
        time += dt;
        const float part = std::clamp((time - later) / seconds, 0.f, 1.f);
        world->resize(self, full * std::max(.001f, ease(part) + over * std::sin(part * pi) * part));
    }
    std::vector<float> save() const override { return {time}; }
    void load(const std::vector<float>& v) override { time = v.at(0); }
};
Script script({"GrowInComponent",
               "Grows from nothing to its size when play starts, or when a channel goes on",
               {{"seconds", .6f, .02f, 600, false, "Until it has its size"},
                {"later", 0, 0, 600, false, "Seconds that it waits first"},
                {"over", .15f, 0, 1, false, "It gets this much larger for a moment, then its own size"},
                {"channel", 0, 0, 64, true, "When this channel goes on. 0: when play starts"}},
               ComponentType::Needs::Still,
               makeBehaviour<Code>});
}
