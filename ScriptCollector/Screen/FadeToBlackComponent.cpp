#include <engine/component.hpp>
#include <engine/interface.hpp>
#include <engine/math.hpp>
using namespace engine;
namespace {
struct Code : Behaviour {
    float seconds;
    int channel;
    bool begins;
    Color color;
    float now = 0;
    std::vector<Control> parts;
    explicit Code(const Component& c)
        : seconds(c.values.at("seconds")), channel(int(c.values.at("channel"))), begins(c.values.at("begins") > 0), color{c.values.at("red"), c.values.at("green"), c.values.at("blue")} {}
    void start() override {
        now = begins ? 1.f : 0.f;
        parts.push_back(part("Canvas", "", {{"order", 50}}));
        parts.push_back(part("Image", "", {{"width", 0}, {"height", 0}, {"fill_x", 1}, {"fill_y", 1}, {"red", color.r}, {"green", color.g}, {"blue", color.b}, {"opacity", now}}));
    }
    void update(float dt) override {
        now = std::clamp(now + (world->on(channel) ? dt : -dt) / seconds, 0.f, 1.f);
        parts[1].settings.values["opacity"] = now;
    }
    std::vector<Control*> screen() override { return pointers(parts); }
};
Script script({"FadeToBlackComponent",
               "The picture gets black when a channel goes on, and comes back when it goes off. It can also begin black",
               {{"seconds", 1, .02f, 600, false, "To get black or clear"},
                {"begins", 1, 0, 1, true, "The level begins black and gets clear"},
                {"red", 0, 0, 1, false, "Color"},
                {"green", 0, 0, 1, false, "Color"},
                {"blue", 0, 0, 1, false, "Color"},
                {"channel", 1, 1, 64, true, "While this channel is on"}},
               ComponentType::Needs::Nothing,
               makeBehaviour<Code>});
}
