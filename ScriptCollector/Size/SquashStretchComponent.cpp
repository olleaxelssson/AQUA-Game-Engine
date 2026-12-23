#include <engine/component.hpp>
#include <engine/math.hpp>
using namespace engine;
namespace {
struct Code : Behaviour {
    float amount;
    float now = 0;
    Vec3 full, last;
    explicit Code(const Component& c) : amount(c.values.at("amount")) {}
    void start() override { full = world->object(self).transform.scale, last = world->position(self); }
    void update(float dt) override {
        const auto at = world->position(self);
        const float speed = std::abs(at.y - std::exchange(last, at).y) / dt;
        now += (std::min(speed / 5, 1.f) * amount - now) * approach(12, dt);
        const float tall = 1 + now;
        world->resize(self, {full.x / std::sqrt(tall), full.y * tall, full.z / std::sqrt(tall)});
    }
};
Script script({"SquashStretchComponent",
               "Gets long and thin when it moves up or down quickly, as in a cartoon. Use it with a script that moves it",
               {{"amount", .25f, 0, .9f, false, "How much, at 5 meters per second"}},
               ComponentType::Needs::Still,
               makeBehaviour<Code>});
}
