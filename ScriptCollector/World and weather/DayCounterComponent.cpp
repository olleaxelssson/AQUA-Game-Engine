#include <engine/component.hpp>
#include <engine/interface.hpp>
#include <engine/math.hpp>
using namespace engine;
namespace {
struct Code : Behaviour {
    int channel;
    bool shows;
    float last = -1, left = 0;
    std::vector<Control> parts;
    bool sent = false;
    explicit Code(const Component& c) : channel(int(c.values.at("channel"))), shows(c.values.at("shows") > 0) {}
    void sound() {
        if (!world->object(self).sound.file.empty())
            world->play(self);
    }
    void tell(bool now) {
        if (channel && now != sent)
            world->send(channel, sent = now);
    }
    void start() override {
        world->keep("day", world->kept("day", 1));
        parts.push_back(part("Canvas", "", {{"order", 6}}));
        parts.push_back(part("Text", "Day {day}", {{"anchor_y", .3f}, {"width", 800}, {"height", 90}, {"size", 56}, {"align", 1}, {"opacity", 0}}));
    }
    void update(float dt) override {
        const float hour = world->air().hour, before = std::exchange(last, hour);
        left -= dt;
        if (before > hour + 12)
            world->keep("day", world->kept("day") + 1), left = 3, sound();
        parts[1].settings.values["opacity"] = shows ? std::clamp(std::min(left, 3 - left) * 2, 0.f, 1.f) : 0.f;
        tell(left > 2.8f);
    }
    std::vector<Control*> screen() override { return pointers(parts); }
};
Script script({"DayCounterComponent",
               "Counts the days and shows a new one for a moment. {day} has the number. The level needs a Day",
               {{"shows", 1, 0, 1, true, "It shows the new day in the picture"},
                {"channel", 0, 0, 64, true, "On for a moment when a new day begins. 0: none"}},
               ComponentType::Needs::Nothing,
               makeBehaviour<Code>});
}
