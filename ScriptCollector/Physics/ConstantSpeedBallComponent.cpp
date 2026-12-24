#include <engine/component.hpp>
#include <engine/math.hpp>
using namespace engine;
namespace {
struct Code : Behaviour {
    float speed, x, y, z;
    bool floats;
    Vec3 last;
    explicit Code(const Component& c) : speed(c.values.at("speed")), x(c.values.at("x")), y(c.values.at("y")), z(c.values.at("z")), floats(c.values.at("floats") > 0) {}
    void start() override {
        if (world->object(self).body != Body::Dynamic)
            throw std::runtime_error("give the object a Dynamic body");
        last = unit(world->plane() == Plane::None ? Vec3{x, y, z} : Vec3{x, z, 0});
    }
    void update(float dt) override {
        auto v = world->physics().velocity(self);
        if (floats && world->plane() == Plane::None && y == 0)
            v.y = 0;
        if (length(v) > .2f)
            last = unit(v);
        world->physics().impulse(self, (last * speed - world->physics().velocity(self) + Vec3{0, floats && world->plane() != Plane::Above ? 9.81f * dt : 0, 0}) * world->object(self).mass);
    }
};
Script script({"ConstantSpeedBallComponent",
               "This dynamic object always has the same speed and only changes its direction: a ball for a brick game or for ping-pong",
               {{"speed", 6, .1f, 200, false, "Meters per second"},
                {"x", 1, -1, 1, false, "The direction at the start"},
                {"y", 0, -1, 1, false, "The direction at the start"},
                {"z", 1, -1, 1, false, "The direction at the start"},
                {"floats", 1, 0, 1, true, "It has no gravity"}},
               ComponentType::Needs::Solid,
               makeBehaviour<Code>});
}
