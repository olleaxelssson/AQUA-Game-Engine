#include <engine/component.hpp>
#include <engine/math.hpp>
using namespace engine;
namespace {
struct Code : Behaviour {
    float reach, glow, now = 0;
    bool looks;
    Color color{1, 1, 1};
    explicit Code(const Component& c) : reach(c.values.at("reach")), glow(c.values.at("glow")), looks(c.values.at("looks") > 0) {
        color.r = c.values.at("red"), color.g = c.values.at("green"), color.b = c.values.at("blue");
    }
    void update(float dt) override {
        bool on = world->walker() && !world->hidden().contains(self);
        if (on) {
            const auto way = world->position(self) - world->middle();
            on = length(way) < reach && (!looks || world->plane() != Plane::None || dot(unit(way), world->aim()) > .8f);
        }
        now = std::clamp(now + (on ? dt : -dt) * 6, 0.f, 1.f);
        if (now > 0)
            world->tint(self, {color, now * .25f, now * glow});
    }
};
Script script({"HighlightComponent",
               "Shines while the player is near and looks at it: things to take, doors and levers",
               {{"reach", 4, .1f, 1000, false, "Meters from the player"},
                {"looks", 1, 0, 1, true, "Only when the player looks at it"},
                {"glow", .35f, 0, 20, false, "How bright"},
                {"red", 1, 0, 1, false, ""}, {"green", .85f, 0, 1, false, ""}, {"blue", .35f, 0, 1, false, ""}},
               ComponentType::Needs::Nothing,
               makeBehaviour<Code>});
}
