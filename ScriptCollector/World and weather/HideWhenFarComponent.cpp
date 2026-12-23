#include <engine/component.hpp>
#include <engine/math.hpp>
using namespace engine;
namespace {
struct Code : Behaviour {
    float reach;
    bool shows = true;
    explicit Code(const Component& c) : reach(c.values.at("reach")) {}
    float away() const { return world->walker() ? length(world->middle() - world->position(self)) : 1e9f; }
    void update(float) override {
        const float far = away();
        if (const bool now = far < reach * (shows ? 1.1f : 1.f); now != shows)
            world->show(self, shows = now);
    }
};
Script script({"HideWhenFarComponent",
               "Is only there while the player is near, to have less to draw and to move: grass, crates and animals",
               {{"reach", 40, 1, 100000, false, "Meters"}},
               ComponentType::Needs::Nothing,
               makeBehaviour<Code>});
}
