#include <engine/component.hpp>
#include <engine/math.hpp>
using namespace engine;
namespace {
struct Code : Behaviour {
    float damage, times, seconds;
    float sum = 0, left = 0;
    explicit Code(const Component& c) : damage(c.values.at("damage")), times(c.values.at("times")), seconds(c.values.at("seconds")) {}
    void sound() {
        if (!world->object(self).sound.file.empty())
            world->play(self);
    }
    void hurt(size_t who, float amount, Vec3) override {
        if (who == self && amount > 0 && left <= 0 && (sum += amount) >= damage)
            sum = 0, left = seconds, sound();
    }
    void update(float dt) override {
        if (left <= 0)
            return;
        left -= dt;
        world->pace(self, times), world->tint(self, {{1, .1f, .05f}, .5f, .6f});
    }
    std::vector<float> save() const override { return {sum, left}; }
    void load(const std::vector<float>& v) override { sum = v.at(0), left = v.at(1); }
};
Script script({"RageWhenHurtComponent",
               "Gets faster and red for some seconds after it lost enough health. For enemies",
               {{"damage", 30, .1f, 1000000, false, "Health that it loses first"},
                {"times", 1.8f, .1f, 10, false, "Times the speed of its other scripts"},
                {"seconds", 5, .1f, 600, false, "How long"}},
               ComponentType::Needs::Nothing,
               makeBehaviour<Code>});
}
