#include <engine/component.hpp>
#include <engine/interface.hpp>
#include <engine/math.hpp>
using namespace engine;
namespace {
struct Code : Behaviour {
    float size;
    int unit, place;
    float now = 0;
    std::optional<Vec3> last;
    std::vector<Control> parts;
    explicit Code(const Component& c) : size(c.values.at("size")), unit(int(c.values.at("unit"))), place(int(c.values.at("place"))) {}
    void start() override {
        const float x = float(place % 2), y = place >= 2 ? 1.f : 0.f;
        parts.push_back(part("Canvas", "", {{"order", 3}}));
        parts.push_back(part("Text", "", {{"anchor_x", x}, {"anchor_y", y}, {"x", (.5f - x) * 48}, {"y", (.5f - y) * 40}, {"width", 400}, {"height", size * 1.4f}, {"size", size}, {"align", x * 2}}));
    }
    void update(float dt) override {
        if (!world->walker())
            return;
        const auto at = world->middle();
        if (const float speed = last ? length(at - *last) / dt : 0; speed < 1000)
            now += (speed - now) * approach(6, dt);
        last = at;
        parts[1].settings.text = std::to_string(int(std::round(now * (unit == 0 ? 3.6f : unit == 1 ? 1 : 2.237f)))) + (unit == 0 ? " km/h" : unit == 1 ? " m/s" : " mph");
    }
    std::vector<Control*> screen() override { return pointers(parts); }
};
Script script({"SpeedDisplayComponent",
               "Shows how fast the player moves, also in a car or a plane",
               {{"unit", 0, 0, 2, true, "What it counts", "km/h\0m/s\0mph\0"},
                {"place", 3, 0, 3, true, "Where it is", "Upper left\0Upper right\0Lower left\0Lower right\0"},
                {"size", 34, 4, 200, false, "Of the letters"}},
               ComponentType::Needs::Nothing,
               makeBehaviour<Code>});
}
