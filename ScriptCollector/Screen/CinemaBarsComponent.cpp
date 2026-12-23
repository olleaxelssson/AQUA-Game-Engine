#include <engine/component.hpp>
#include <engine/interface.hpp>
#include <engine/math.hpp>
using namespace engine;
namespace {
struct Code : Behaviour {
    float high, seconds;
    int channel;
    float now = 0;
    std::vector<Control> parts;
    explicit Code(const Component& c) : high(c.values.at("high")), seconds(c.values.at("seconds")), channel(int(c.values.at("channel"))) {}
    void start() override {
        parts.push_back(part("Canvas", "", {{"order", 2}}));
        for (float y : {0.f, 1.f})
            parts.push_back(part("Image", "", {{"anchor_y", y}, {"width", 0}, {"fill_x", 1}, {"height", 0}, {"red", 0}, {"green", 0}, {"blue", 0}}));
    }
    void update(float dt) override {
        now = std::clamp(now + (world->on(channel) ? dt : -dt) / seconds, 0.f, 1.f);
        for (int i : {1, 2})
            parts[size_t(i)].settings.values["height"] = high * ease(now);
    }
    std::vector<Control*> screen() override { return pointers(parts); }
};
Script script({"CinemaBarsComponent",
               "Black bars above and below the picture while a channel is on, as in a film",
               {{"high", 80, 1, 360, false, "Units of each bar"},
                {"seconds", .6f, .02f, 60, false, "To come and go"},
                {"channel", 1, 1, 64, true, "While this channel is on"}},
               ComponentType::Needs::Nothing,
               makeBehaviour<Code>});
}
