#include <engine/component.hpp>
#include <engine/math.hpp>
using namespace engine;
namespace {
struct Code : Behaviour {
    float height, speed, reach;
    int floors;
    int floor = 0;
    float now = 0;
    Vec3 home;
    explicit Code(const Component& c) : height(c.values.at("height")), speed(c.values.at("speed")), reach(c.values.at("reach")), floors(int(c.values.at("floors"))) {}
    float away() const { return world->walker() ? length(world->middle() - world->position(self)) : 1e9f; }
    void sound() {
        if (!world->object(self).sound.file.empty())
            world->play(self);
    }
    void start() override { home = world->object(self).transform.position; }
    void update(float dt) override {
        const float goal = float(floor) * height;
        if (now == goal && away() < reach + 1 && world->use(Act::Use, "Floor " + std::to_string((floor + 1) % floors + 1), away()))
            floor = (floor + 1) % floors, sound();
        now += std::clamp(float(floor) * height - now, -speed * dt, speed * dt);
        world->move(self, home + Vec3{0, now, 0}, world->object(self).transform.rotation);
    }
    std::vector<float> save() const override { return {float(floor), now}; }
    void load(const std::vector<float>& v) override { floor = int(v.at(0)), now = v.at(1); }
};
Script script({"ElevatorFloorsComponent",
               "A lift with more than two floors. The player stands near it and presses E to go to the next one",
               {{"floors", 3, 2, 100, true, "How many"},
                {"height", 3, .1f, 100, false, "Meters between two floors"},
                {"speed", 2, .1f, 100, false, "Meters per second"},
                {"reach", 1.5f, .1f, 100, false, "Meters from the player"}},
               ComponentType::Needs::Still,
               makeBehaviour<Code>});
}
