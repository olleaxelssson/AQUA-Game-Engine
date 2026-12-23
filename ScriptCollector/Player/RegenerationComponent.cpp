#include <engine/component.hpp>
#include <engine/math.hpp>
using namespace engine;
namespace {
struct Code : Behaviour {
    float after, speed, most;
    float calm = 0;
    explicit Code(const Component& c) : after(c.values.at("after")), speed(c.values.at("speed")), most(c.values.at("most")) {}
    void hurt(size_t who, float amount, Vec3) override {
        if (who == player && amount > 0)
            calm = 0;
    }
    void update(float dt) override {
        calm += dt;
        if (const float now = world->kept("health"); calm > after && now > 0 && now < most)
            world->keep("health", std::min(most, now + speed * dt));
    }
};
Script script({"RegenerationComponent",
               "{health} of the player comes back after some seconds without a hit",
               {{"after", 4, 0, 600, false, "Seconds without a hit"},
                {"speed", 10, .01f, 100000, false, "Health each second"},
                {"most", 100, 1, 1000000, false, "It stops here"}},
               ComponentType::Needs::Nothing,
               makeBehaviour<Code>});
}
