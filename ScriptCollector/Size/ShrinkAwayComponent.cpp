#include <engine/component.hpp>
#include <engine/math.hpp>
using namespace engine;
namespace {
struct Code : Behaviour {
    float seconds;
    int channel;
    float part = 1;
    bool goes = false;
    Vec3 full;
    bool was = false;
    explicit Code(const Component& c) : seconds(c.values.at("seconds")), channel(int(c.values.at("channel"))) {}
    void sound() {
        if (!world->object(self).sound.file.empty())
            world->play(self);
    }
    bool went() {
        const bool now = world->on(channel);
        return now != std::exchange(was, now) && now;
    }
    void start() override { full = world->object(self).transform.scale; }
    void update(float dt) override {
        if (went())
            goes = true, sound();
        if (!goes || part <= 0)
            return;
        part = std::max(0.f, part - dt / seconds);
        world->resize(self, full * std::max(.001f, part));
        if (part <= 0)
            world->show(self, false);
    }
    std::vector<float> save() const override { return {part, float(goes), float(was)}; }
    void load(const std::vector<float>& v) override { part = v.at(0), goes = v.at(1) > 0, was = v.at(2) > 0; }
};
Script script({"ShrinkAwayComponent",
               "Gets smaller and goes away when a channel goes on",
               {{"seconds", .5f, .02f, 600, false, "Until it is gone"},
                {"channel", 1, 1, 64, true, "When this channel goes on"}},
               ComponentType::Needs::Still,
               makeBehaviour<Code>});
}
