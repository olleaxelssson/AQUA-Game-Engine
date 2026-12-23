#include <engine/component.hpp>
#include <engine/flat.hpp>
#include <engine/math.hpp>
using namespace engine;
namespace {
struct Code : Behaviour {
    Stride how;
    float distance, height, foot = 0;
    bool moves = true;
    explicit Code(const Component& c)
        : how{c.values.at("speed"), c.values.at("run"), c.values.at("jump"), c.values.at("gravity")}, distance(c.values.at("distance")), height(c.values.at("height")) {}
    void start() override {
        if (world->plane() != Plane::None)
            throw std::runtime_error("it is for 3D levels. Use Player2D in a 2D level");
        world->stride(how);
        auto& o = world->object(self);
        moves = !findComponent(o, "Avatar"); // An Avatar does the rest itself.
        if (moves)
            world->follow(self, distance, height), foot = footOf(o);
    }
    void update(float dt) override {
        auto* walker = world->walkerOf(self);
        if (!moves || !walker || world->acts(self))
            return;
        auto t = world->object(self).transform;
        const auto to = walker->feet() + Vec3{0, foot, 0}, way = flat(to - t.position);
        if (length(way) > .2f * dt && length(way) < 100 * dt) // Not when it stands still or comes back to a checkpoint.
            t.rotation = {0, t.rotation.y + wrap(-std::atan2(way.x, way.z) - t.rotation.y) * std::min(1.f, dt * 10), 0};
        world->move(self, to, t.rotation);
    }
};
Script script({.name = "CharacterMovement",
               .help = "You move this object: W A S D, Shift runs, Space jumps. The camera follows it. Add Walk for the clips of a character",
               .fields = {{"speed", 3.2f, 0, 50, false, "Meters per second"},
                          {"run", 6.5f, 0, 50, false, "Meters per second with Shift"},
                          {"jump", 1, 0, 50, false, "Meters up"},
                          {"gravity", 18, 1, 200, false, "How fast it falls. Less is like on the moon"},
                          {"distance", 4, .5f, 50, false, "Meters from the camera. Less near a wall"},
                          {"height", 1.5f, 0, 20, false, "Meters above the feet where the camera looks"}},
               .make = makeBehaviour<Code>,
               .player = true});
} // namespace
