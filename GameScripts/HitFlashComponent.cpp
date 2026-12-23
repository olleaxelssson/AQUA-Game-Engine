#include <engine/component.hpp>
#include <engine/math.hpp>
using namespace engine;
namespace {
struct Code : Behaviour {
    float seconds, left = 0;
    Color color{1, 1, 1};
    explicit Code(const Component& c) : seconds(c.values.at("seconds")) { color.r = c.values.at("red"), color.g = c.values.at("green"), color.b = c.values.at("blue"); }
    void hurt(size_t who, float amount, Vec3) override {
        if (amount > 0 && (who == self || (who == player && isPlayer(world->object(self)))))
            left = seconds;
    }
    void update(float dt) override {
        if (left > 0)
            world->tint(self, {color, left / seconds, left / seconds}), left -= dt;
    }
};
Script script({"HitFlashComponent",
               "This object lights up for a moment when something hurts it",
               {{"red", 1, 0, 1, false, ""}, {"green", .25f, 0, 1, false, ""}, {"blue", .2f, 0, 1, false, ""},
                {"seconds", .2f, .02f, 10, false, "It fades away in this time"}},
               ComponentType::Needs::Nothing,
               makeBehaviour<Code>});
}
