#include <engine/component.hpp>
#include <engine/interface.hpp>
#include <engine/math.hpp>
using namespace engine;
namespace {
struct Code : Behaviour {
    float size;
    int place;
    float time = 0;
    std::vector<Control> parts;
    explicit Code(const Component& c) : size(c.values.at("size")), place(int(c.values.at("place"))) {}
    void start() override {
        const float x = float(place % 2), y = place >= 2 ? 1.f : 0.f;
        parts.push_back(part("Canvas", "", {{"order", 3}}));
        parts.push_back(part("Text", "", {{"anchor_x", x}, {"anchor_y", y}, {"x", (.5f - x) * 48}, {"y", (.5f - y) * 40}, {"width", 400}, {"height", size * 1.4f}, {"size", size}, {"align", x * 2}}));
    }
    void update(float dt) override {
        time += dt;
        const float hour = world->air().hour;
        const int all = hour < 0 ? int(time) : int(hour * 60), low = all % 60;
        parts[1].settings.text = std::to_string(all / 60) + (low < 10 ? ":0" : ":") + std::to_string(low);
    }
    std::vector<Control*> screen() override { return pointers(parts); }
    std::vector<float> save() const override { return {time}; }
    void load(const std::vector<float>& v) override { time = v.at(0); }
};
Script script({"ClockDisplayComponent",
               "Shows the time of the Day in the picture, such as 14:30. Without a Day it is the time since the start",
               {{"place", 1, 0, 3, true, "Where it is", "Upper left\0Upper right\0Lower left\0Lower right\0"},
                {"size", 28, 4, 200, false, "Of the letters"}},
               ComponentType::Needs::Nothing,
               makeBehaviour<Code>});
}
