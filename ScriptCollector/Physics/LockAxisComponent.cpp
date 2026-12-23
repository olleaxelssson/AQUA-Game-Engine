#include <engine/component.hpp>
#include <engine/math.hpp>
using namespace engine;
namespace {
struct Code : Behaviour {
    bool x, y, z, turns;
    Vec3 home;
    explicit Code(const Component& c) : x(c.values.at("x") > 0), y(c.values.at("y") > 0), z(c.values.at("z") > 0), turns(c.values.at("turns") > 0) {}
    void start() override {
        if (world->object(self).body != Body::Dynamic)
            throw std::runtime_error("give the object a Dynamic body");
        home = world->position(self);
    }
    void update(float) override {
        auto now = world->physics().pose(self);
        if (x)
            now.position.x = home.x, now.velocity.x = 0;
        if (y)
            now.position.y = home.y, now.velocity.y = 0;
        if (z)
            now.position.z = home.z, now.velocity.z = 0;
        if (turns)
            now.spin = {};
        world->physics().pose(self, now);
    }
};
Script script({"LockAxisComponent",
               "This dynamic object cannot move along an axis: a bead on a wire, a puck or a game that is flat",
               {{"x", 0, 0, 1, true, "It does not move along x"},
                {"y", 0, 0, 1, true, "It does not move up or down"},
                {"z", 1, 0, 1, true, "It does not move along z"},
                {"turns", 0, 0, 1, true, "It does not turn"}},
               ComponentType::Needs::Solid,
               makeBehaviour<Code>});
}
