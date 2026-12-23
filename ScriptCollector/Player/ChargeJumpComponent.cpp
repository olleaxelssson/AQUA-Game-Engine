#include <engine/component.hpp>
#include <engine/math.hpp>
using namespace engine;
namespace {
struct Code : Behaviour {
    float height, seconds;
    float charge = 0;
    bool down = true;
    explicit Code(const Component& c) : height(c.values.at("height")), seconds(c.values.at("seconds")) {}
    void sound() {
        if (!world->object(self).sound.file.empty())
            world->play(self);
    }
    bool pressed(Act act) {
        const bool now = world->held(act);
        return !std::exchange(down, now) && now;
    }
    void start() override {
        if (world->plane() != Plane::None)
            throw std::runtime_error("it is for 3D levels");
    }
    void update(float dt) override {
        auto* walker = world->walker();
        if (!walker)
            return;
        const bool jump = pressed(Act::Jump);
        if (walker->grounded() && world->held(Act::Crouch))
            charge = std::min(1.f, charge + dt / seconds);
        else if (!jump)
            charge = std::max(0.f, charge - dt * 4);
        if (charge > .2f)
            world->bar(world->middle() + world->aim() * 2 + Vec3{0, -.4f, 0}, charge, {1, .8f, .3f});
        if (jump && charge > .2f)
            world->launch(height * charge), charge = 0, sound();
    }
};
Script script({"ChargeJumpComponent",
               "Hold C on the ground to gather strength. A jump then goes much higher",
               {{"height", 5, .1f, 100, false, "Meters with full strength"},
                {"seconds", 1, .05f, 60, false, "Until it is full"}},
               ComponentType::Needs::Nothing,
               makeBehaviour<Code>});
}
