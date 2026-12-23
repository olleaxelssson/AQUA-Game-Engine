#include <engine/component.hpp>
#include <engine/math.hpp>
using namespace engine;
namespace {
struct Code : Behaviour {
    float speed;
    float time = 0;
    std::minstd_rand random{std::random_device{}()};
    explicit Code(const Component& c) : speed(c.values.at("speed")) {}
    float any(float low, float high) {
        return low + (high - low) * float(random() % 10001) / 10000;
    }
    void start() override { time = any(0, 100); }
    void update(float dt) override {
        time += dt;
        auto t = world->object(self).transform;
        const float step = speed * pi / 180 * dt;
        t.rotation += Vec3{std::sin(time * .31f), std::cos(time * .23f), std::sin(time * .17f + 1)} * step;
        world->move(self, t.position, t.rotation);
    }
};
Script script({"TumbleComponent",
               "Turns around in all directions without an order: a stone in space or a thing in water",
               {{"speed", 40, 0, 10000, false, "Degrees per second"}},
               ComponentType::Needs::Still,
               makeBehaviour<Code>});
}
