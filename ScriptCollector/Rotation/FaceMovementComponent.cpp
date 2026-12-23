#include <engine/component.hpp>
#include <engine/math.hpp>
using namespace engine;
namespace {
struct Code : Behaviour {
    float smooth;
    Vec3 last;
    explicit Code(const Component& c) : smooth(c.values.at("smooth")) {}
    void start() override {
        if (world->plane() != Plane::None)
            throw std::runtime_error("it is for 3D levels");
        last = world->position(self);
    }
    void update(float dt) override {
        const auto now = world->position(self), way = flat(now - std::exchange(last, now));
        if (length(way) < .0005f)
            return;
        auto t = world->object(self).transform;
        t.rotation.y += wrap(-yawOf(way) - t.rotation.y) * approach(1 / smooth, dt);
        world->move(self, t.position, t.rotation);
    }
};
Script script({"FaceMovementComponent",
               "Turns to where it goes. Use it with a script that moves the object",
               {{"smooth", .1f, .001f, 10, false, "Seconds that the turn takes"}},
               ComponentType::Needs::Still,
               makeBehaviour<Code>});
}
