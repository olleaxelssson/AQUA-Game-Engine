#include <engine/component.hpp>
#include <engine/math.hpp>
using namespace engine;
namespace {
struct Code : Behaviour {
    float reach;
    bool open = false;
    explicit Code(const Component& c) : reach(c.values.at("reach")) {}
    void start() override {
        if (world->plane() != Plane::None)
            throw std::runtime_error("it is for 3D levels");
    }
    void update(float) override {
        if (!world->walker())
            return;
        const auto m = world->pose(self);
        const auto ahead = unit(Vec3{m.m[8], m.m[9], m.m[10]});
        const auto way = world->middle() - world->position(self);
        const float side = dot(way, ahead);
        const bool now = side < 0 ? length(way) < reach + world->object(self).transform.scale.x / 2 : open && side < .6f + world->object(self).transform.scale.z / 2;
        if (now != open)
            world->physics().enable(self, !(open = now));
    }
};
Script script({"OneWayBarrierComponent",
               "A door that the player can only go through along its blue axis. From the other side it is a wall",
               {{"reach", 3, .5f, 100, false, "Meters where it opens"}},
               ComponentType::Needs::Solid,
               makeBehaviour<Code>});
}
