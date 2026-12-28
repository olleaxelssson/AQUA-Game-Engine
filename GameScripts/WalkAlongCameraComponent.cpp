#include <engine/component.hpp>
#include <engine/math.hpp>
using namespace engine;
namespace {
struct Code : Behaviour {
    explicit Code(const Component&) {}
    void update(float) override {
        const auto eye = world->eye();
        if (!eye || !world->walker())
            return;
        const auto way = eye->target - eye->eye, aim = world->aim();
        if (length(flat(way)) > .01f) // A camera that looks straight down has no way ahead.
            world->turn(wrap(yawOf(way) - yawOf(aim)), -std::asin(std::clamp(aim.y, -1.f, 1.f)));
    }
};
Script script({"WalkAlongCameraComponent",
               "The player goes along the view of the Camera component: W is away from it, and the mouse does not turn. For a fixed camera or one from above",
               {},
               ComponentType::Needs::Nothing,
               makeBehaviour<Code>});
}
