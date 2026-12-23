#include <engine/component.hpp>
#include <engine/math.hpp>
using namespace engine;
namespace {
struct Code : Behaviour {
    float fall, speed, last = 0;
    bool on = false, known = false;
    explicit Code(const Component& c) : fall(c.values.at("fall")), speed(c.values.at("speed")) {}
    void start() override {
        if (world->plane() != Plane::None)
            throw std::runtime_error("it is for 3D levels");
    }
    void update(float dt) override {
        auto* walker = world->walker();
        if (!walker || world->riding()) {
            on = known = false;
            return;
        }
        const float y = walker->feet().y, sinks = known ? (last - y) / dt : 0;
        last = y, known = true;
        if (walker->grounded() || !world->held(Act::Jump))
            on = false;
        else if (sinks > fall)
            on = true;
        if (!on)
            return;
        const float dive = std::max(0.f, -world->aim().y);
        world->launch(world->stride().gravity * dt * dt / 2);
        world->carry(unit(flat(world->aim())) * (speed * (1 + dive * 2)) + Vec3{0, -fall * (1 + dive * 4), 0});
    }
};
Script script({"GlidingComponent",
               "The player glides while the jump key is down in the air. Looking down goes faster",
               {{"fall", 1.5f, .05f, 50, false, "Meters per second down"},
                {"speed", 6, 0, 100, false, "Meters per second ahead"}},
               ComponentType::Needs::Nothing,
               makeBehaviour<Code>});
}
