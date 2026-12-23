#include <engine/component.hpp>
#include <engine/math.hpp>
using namespace engine;
namespace {
struct Code : Behaviour {
    float fall;
    Physics::Pose home;
    explicit Code(const Component& c) : fall(c.values.at("fall")) {}
    void start() override {
        if (world->object(self).body != Body::Dynamic)
            throw std::runtime_error("its body must be Dynamic");
        home = world->physics().pose(self);
        home.velocity = home.spin = {};
    }
    void update(float) override {
        if (world->position(self).y < home.position.y - fall)
            world->physics().pose(self, home);
    }
};
Script script({"Respawn",
               "A dynamic object that falls out of the level comes back to its start",
               {{"fall", 15, .5f, 10000, false, "Meters below its start"}},
               ComponentType::Needs::Solid,
               makeBehaviour<Code>});
} // namespace
