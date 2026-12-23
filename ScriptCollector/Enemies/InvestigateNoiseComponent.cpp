#include <engine/component.hpp>
#include <engine/math.hpp>
using namespace engine;
namespace {
struct Code : Behaviour {
    float speed, wait;
    int heard;
    float left = 0;
    int step = 0;
    Vec3 home, goal;
    Legs legs;
    bool sent = false;
    explicit Code(const Component& c) : speed(c.values.at("speed")), wait(c.values.at("wait")), heard(int(c.values.at("heard"))) {}
    void tell(bool now) {
        if (heard && now != sent)
            world->send(heard, sent = now);
    }
    void start() override {
        if (world->object(self).parent >= 0)
            throw std::runtime_error("it must have no parent");
        legs.start(*world, self), home = world->object(self).transform.position;
    }
    void hear(Vec3 at, float) override { goal = at, step = 1, left = wait; }
    void update(float dt) override {
        tell(step == 1);
        if (step == 0)
            return;
        auto t = world->object(self).transform;
        if (step == 2) {
            if (!legs.go(*world, self, home, speed, dt) && length(flat(home - t.position)) < .5f)
                step = 0;
            return;
        }
        if (length(world->ground(goal - t.position)) > 1 && legs.go(*world, self, {goal.x, world->plane() == Plane::Above ? goal.y : t.position.y, goal.z}, speed, dt))
            return;
        legs.rest(*world, self);
        t.rotation.y += std::sin(left * 3) * dt * 2;
        world->move(self, t.position, t.rotation);
        if ((left -= dt) <= 0)
            step = 2;
    }
};
Script script({"InvestigateNoiseComponent",
               "Goes to where it hears a noise, looks around, and goes back to its place: guards and dogs. NoiseEmitterComponent makes noises",
               {{"speed", 2.5f, 0, 50, false, "Meters per second"},
                {"wait", 3, 0, 600, false, "Seconds that it looks around"},
                {"heard", 0, 0, 64, true, "On while it looks for the noise. 0: none"}},
               ComponentType::Needs::Still,
               makeBehaviour<Code>});
}
