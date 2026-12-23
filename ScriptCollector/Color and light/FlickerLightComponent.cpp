#include <engine/component.hpp>
#include <engine/flat.hpp>
#include <engine/math.hpp>
using namespace engine;
namespace {
struct Code : Behaviour {
    float amount, speed, breaks;
    float time = 0, full = 0, out = 0;
    std::minstd_rand random{std::random_device{}()};
    explicit Code(const Component& c) : amount(c.values.at("amount")), speed(c.values.at("speed")), breaks(c.values.at("breaks")) {}
    float any(float low, float high) {
        return low + (high - low) * float(random() % 10001) / 10000;
    }
    void start() override {
        if (!findComponent(world->object(self), "Lamp"))
            throw std::runtime_error("give the object a Lamp");
        full = valueOf(*findComponent(world->object(self), "Lamp"), "intensity", 20), time = any(0, 100);
    }
    void update(float dt) override {
        time += dt * speed, out -= dt;
        if (out <= 0 && any(0, 100) < breaks * dt * 5)
            out = any(.05f, .35f);
        const float wave = .5f + .25f * std::sin(time) + .15f * std::sin(time * 2.3f + 1) + .1f * std::sin(time * 5.1f);
        world->set(self, "Lamp", "intensity", out > 0 ? 0 : full * (1 - amount * wave));
    }
};
Script script({"FlickerLightComponent",
               "The Lamp of this object flickers: a candle, a fire or a broken light",
               {{"amount", .4f, 0, 1, false, "How much darker it gets"},
                {"speed", 9, .1f, 100, false, "How fast"},
                {"breaks", 0, 0, 100, false, "Percent of the time that it is out, for a broken light"}},
               ComponentType::Needs::Nothing,
               makeBehaviour<Code>});
}
