#include <engine/component.hpp>
#include <engine/math.hpp>
using namespace engine;
namespace {
struct Code : Behaviour {
    float speed, radius, damage, push, height;
    bool falls = false;
    bool down = true;
    explicit Code(const Component& c)
        : speed(c.values.at("speed")), radius(c.values.at("radius")), damage(c.values.at("damage")), push(c.values.at("push")), height(c.values.at("height")) {}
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
    void update(float) override {
        auto* walker = world->walker();
        if (!walker)
            return;
        const auto feet = walker->feet();
        if (pressed(Act::Crouch) && !walker->grounded() && !world->physics().raycast(feet + Vec3{0, .1f, 0}, {0, -1, 0}, height))
            falls = true;
        if (!falls)
            return;
        if (!walker->grounded())
            return world->carry({0, -speed, 0});
        falls = false, sound();
        world->shake(.15f), world->rumble(1, .4f), world->noise(feet, radius * 4);
        for (auto& [i, far] : world->around(feet, radius)) {
            world->hurt(i, damage, world->middle());
            if (auto& o = world->object(i); o.body == Body::Dynamic)
                world->physics().impulse(i, (unit(flat(world->position(i) - feet)) + Vec3{0, .8f, 0}) * (push * o.mass));
        }
    }
};
Script script({"GroundPoundComponent",
               "C in the air: the player falls fast and hits all around on landing",
               {{"speed", 18, 1, 200, false, "Meters per second down"},
                {"radius", 3, .1f, 100, false, "Meters that it reaches"},
                {"damage", 30, 0, 100000, false, "Health that it takes"},
                {"push", 6, 0, 200, false, "Meters per second for dynamic objects"},
                {"height", 1, 0, 100, false, "Meters over the ground that it needs"}},
               ComponentType::Needs::Nothing,
               makeBehaviour<Code>});
}
