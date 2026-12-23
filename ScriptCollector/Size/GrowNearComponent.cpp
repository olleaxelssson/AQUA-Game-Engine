#include <engine/component.hpp>
#include <engine/math.hpp>
using namespace engine;
namespace {
struct Code : Behaviour {
    float times, reach;
    Vec3 full;
    explicit Code(const Component& c) : times(c.values.at("times")), reach(c.values.at("reach")) {}
    float away() const { return world->walker() ? length(world->middle() - world->position(self)) : 1e9f; }
    void start() override { full = world->object(self).transform.scale; }
    void update(float) override {
        const float part = ease(1 - away() / reach);
        world->resize(self, full * mix(1.f, times, part));
    }
};
Script script({"GrowNearComponent",
               "Gets larger when the player comes near, or smaller",
               {{"times", 1.6f, .01f, 100, false, "Times its size when the player is there. Below 1: smaller"},
                {"reach", 6, .1f, 1000, false, "Meters where it begins"}},
               ComponentType::Needs::Still,
               makeBehaviour<Code>});
}
