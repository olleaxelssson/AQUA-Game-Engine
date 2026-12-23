#include <engine/component.hpp>
#include <engine/math.hpp>
using namespace engine;
namespace {
struct Code : Behaviour {
    float angle, gain;
    float lean = 0;
    Vec3 last, before;
    explicit Code(const Component& c) : angle(c.values.at("angle")), gain(c.values.at("gain")) {}
    void start() override {
        if (world->plane() != Plane::None)
            throw std::runtime_error("it is for 3D levels");
        last = world->position(self);
    }
    void update(float dt) override {
        const auto now = world->position(self), way = flat(now - std::exchange(last, now)) * (1 / dt), old = std::exchange(before, way);
        float goal = 0;
        if (length(way) > .05f && length(old) > .05f)
            goal = std::clamp(wrap(yawOf(way) - yawOf(old)) / dt * gain, -angle, angle) * pi / 180;
        lean += (goal - lean) * approach(4, dt);
        auto t = world->object(self).transform;
        t.rotation.z = lean;
        world->move(self, t.position, t.rotation);
    }
};
Script script({"BankOnTurnComponent",
               "Leans to the side when it goes around a curve: a plane, a bird or a motorcycle. Use it with a script that moves it",
               {{"angle", 35, 0, 90, false, "Degrees at the most"},
                {"gain", 20, 0, 1000, false, "How soon it leans"}},
               ComponentType::Needs::Still,
               makeBehaviour<Code>});
}
