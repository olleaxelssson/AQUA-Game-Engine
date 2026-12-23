#include <engine/component.hpp>
#include <engine/math.hpp>
using namespace engine;
namespace {
struct Code : Behaviour {
    float most, back, part;
    Color color;
    float sum = 0;
    explicit Code(const Component& c)
        : most(c.values.at("most")), back(c.values.at("back")), part(c.values.at("part")), color{c.values.at("red"), c.values.at("green"), c.values.at("blue")} {}
    void hurt(size_t who, float amount, Vec3) override {
        if (who == self)
            sum = std::clamp(sum + amount, 0.f, most);
    }
    void update(float dt) override {
        sum = std::max(0.f, sum - back * dt);
        if (sum > 0)
            world->tint(self, {color, part * sum / most, .5f * sum / most});
    }
    std::vector<float> save() const override { return {sum}; }
    void load(const std::vector<float>& v) override { sum = v.at(0); }
};
Script script({"ColorWhenHurtComponent",
               "Changes its color more and more with the damage that it took: a hot machine, a boss or a broken wall",
               {{"most", 100, .1f, 1000000, false, "The damage at which it has all of the color"},
                {"back", 0, 0, 100000, false, "Damage that it forgets each second"},
                {"red", .9f, 0, 1, false, "Color"},
                {"green", .15f, 0, 1, false, "Color"},
                {"blue", .1f, 0, 1, false, "Color"},
                {"part", .8f, 0, 1, false, "How much of its own color it covers"}},
               ComponentType::Needs::Nothing,
               makeBehaviour<Code>});
}
