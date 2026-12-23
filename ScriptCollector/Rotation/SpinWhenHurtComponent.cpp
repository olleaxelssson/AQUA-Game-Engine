#include <engine/component.hpp>
#include <engine/math.hpp>
using namespace engine;
namespace {
struct Code : Behaviour {
    float speed, seconds;
    float left = 0;
    explicit Code(const Component& c) : speed(c.values.at("speed")), seconds(c.values.at("seconds")) {}
    void hurt(size_t who, float amount, Vec3) override {
        if (who == self && amount > 0)
            left = 1;
    }
    void update(float dt) override {
        if (left <= 0)
            return;
        left -= dt / seconds;
        auto t = world->object(self).transform;
        t.rotation.y += speed * std::max(left, 0.f) * pi / 180 * dt;
        world->move(self, t.position, t.rotation);
    }
};
Script script({"SpinWhenHurtComponent",
               "Turns around quickly when something hits it, and slows down: a target, a dummy or a weather vane",
               {{"speed", 900, 0, 10000, false, "Degrees per second after a hit"},
                {"seconds", 1.5f, .05f, 60, false, "Until it stands still"}},
               ComponentType::Needs::Still,
               makeBehaviour<Code>});
}
