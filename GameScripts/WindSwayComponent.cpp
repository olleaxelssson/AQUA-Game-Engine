#include <engine/component.hpp>
#include <engine/math.hpp>
using namespace engine;
namespace {
struct Wind : Behaviour {
    float angle, frequency, phase, time = 0;
    Vec3 rest;
    explicit Wind(const Component& c)
        : angle(c.values.at("degrees") * pi / 180), frequency(2 * pi / c.values.at("seconds")), phase(c.values.at("phase")) {}
    void start() override { rest = world->object(self).transform.rotation; }
    void update(float dt) override {
        time += dt;
        float wave = frequency * time + phase;
        float bend = angle * (.75f * std::sin(wave) + .25f * std::sin(2.3f * wave + phase));
        Vec3 rotation = rest;
        rotation.z += bend;
        rotation.x += angle * .27f * std::sin(wave * .73f);
        world->move(self, world->object(self).transform.position, rotation);
    }
};
Script script({"WindSwayComponent", "Sway around the object origin",
               {{"degrees", 1.5f, 0, 20, false, "Maximum sideways tilt in degrees"},
                {"seconds", 4, .2f, 60, false, "Main cycle in seconds"},
                {"phase", 0, -100, 100, false, "Wave offset in radians"}},
               ComponentType::Needs::Still, makeBehaviour<Wind>});
}
