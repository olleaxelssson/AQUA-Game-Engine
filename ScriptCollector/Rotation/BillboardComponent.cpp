#include <engine/component.hpp>
#include <engine/math.hpp>
using namespace engine;
namespace {
struct Code : Behaviour {
    bool up;
    explicit Code(const Component& c) : up(c.values.at("up") > 0) {}
    void start() override {
        if (world->plane() != Plane::None)
            throw std::runtime_error("it is for 3D levels");
    }
    void update(float) override {
        if (!world->walker())
            return;
        const auto way = world->middle() - world->position(self);
        if (length(flat(way)) < .01f)
            return;
        auto t = world->object(self).transform;
        t.rotation.y = -yawOf(way);
        if (up)
            t.rotation.x = std::atan2(way.y, length(flat(way)));
        world->move(self, t.position, t.rotation);
    }
};
Script script({"BillboardComponent",
               "Always shows its front to the player: signs, trees made of a flat picture, and marks",
               {{"up", 0, 0, 1, true, "It also leans back when the player is higher"}},
               ComponentType::Needs::Still,
               makeBehaviour<Code>});
}
