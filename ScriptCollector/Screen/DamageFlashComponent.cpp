#include <engine/component.hpp>
#include <engine/interface.hpp>
#include <engine/math.hpp>
using namespace engine;
namespace {
struct Code : Behaviour {
    float seconds, low, strong;
    Color color;
    float left = 0;
    std::vector<Control> parts;
    explicit Code(const Component& c)
        : seconds(c.values.at("seconds")), low(c.values.at("low")), strong(c.values.at("strong")), color{c.values.at("red"), c.values.at("green"), c.values.at("blue")} {}
    void start() override {
        parts.push_back(part("Canvas", "", {{"order", 1}}));
        parts.push_back(part("Image", "", {{"width", 0}, {"height", 0}, {"fill_x", 1}, {"fill_y", 1}, {"red", color.r}, {"green", color.g}, {"blue", color.b}, {"opacity", 0}}));
    }
    void hurt(size_t who, float amount, Vec3) override {
        if (who == player && amount > 0)
            left = 1;
    }
    void update(float dt) override {
        left = std::max(0.f, left - dt / seconds);
        const float health = world->kept("health", low);
        parts[1].settings.values["opacity"] = strong * std::max(left, low > 0 && health > 0 ? .4f * std::clamp(1 - health / low, 0.f, 1.f) : 0.f);
    }
    std::vector<Control*> screen() override { return pointers(parts); }
};
Script script({"DamageFlashComponent",
               "The picture gets red for a moment when the player is hurt, and stays a little red with low {health}",
               {{"seconds", .4f, .02f, 60, false, "Until it is clear again"},
                {"low", 30, 0, 1000000, false, "Below this health it stays red"},
                {"strong", .45f, 0, 1, false, "How red it gets"},
                {"red", .8f, 0, 1, false, "Color"},
                {"green", .05f, 0, 1, false, "Color"},
                {"blue", .05f, 0, 1, false, "Color"}},
               ComponentType::Needs::Nothing,
               makeBehaviour<Code>});
}
