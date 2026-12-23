#include <engine/component.hpp>
#include <engine/math.hpp>
using namespace engine;
namespace {
struct Code : Behaviour {
    float amount, speed, seconds;
    float time = 1e9f;
    Vec3 full;
    explicit Code(const Component& c) : amount(c.values.at("amount")), speed(c.values.at("speed")), seconds(c.values.at("seconds")) {}
    void start() override { full = world->object(self).transform.scale; }
    void touch(size_t, bool begin) override {
        if (begin)
            time = 0;
    }
    void hurt(size_t who, float amount, Vec3) override {
        if (who == self && amount > 0)
            time = 0;
    }
    void update(float dt) override {
        if (time > seconds)
            return;
        time += dt;
        const float now = time > seconds ? 0 : this->amount * (1 - time / seconds) * std::sin(time * speed * 2 * pi);
        world->resize(self, {full.x * (1 - now / 2), full.y * (1 + now), full.z * (1 - now / 2)});
    }
};
Script script({"JellyWobbleComponent",
               "Shakes like jelly when something touches or hits it",
               {{"amount", .3f, 0, .9f, false, "How much at the start"},
                {"speed", 4, .1f, 60, false, "Times each second"},
                {"seconds", 1.5f, .05f, 60, false, "Until it is quiet"}},
               ComponentType::Needs::Still,
               makeBehaviour<Code>});
}
