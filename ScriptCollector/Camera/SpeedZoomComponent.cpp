#include <engine/component.hpp>
#include <engine/math.hpp>
using namespace engine;
namespace {
struct Code : Behaviour {
    float wide, speed, smooth;
    float part = 0;
    std::optional<Vec3> last;
    explicit Code(const Component& c) : wide(c.values.at("wide")), speed(c.values.at("speed")), smooth(c.values.at("smooth")) {}
    void start() override {
        if (world->plane() != Plane::None)
            throw std::runtime_error("it is for 3D levels");
    }
    void update(float dt) override {
        if (!world->walker())
            return;
        const auto at = world->middle();
        const float now = last ? std::min(1.f, length(at - *last) / dt / speed) : 0;
        last = at;
        part += (now - part) * approach(1 / smooth, dt);
        world->zoom(mix(1.f, wide, part));
    }
};
Script script({"SpeedZoomComponent",
               "The view gets wider when the player moves fast: running, falling and driving",
               {{"wide", .8f, .1f, 2, false, "Times the zoom at full speed. Below 1: wider"},
                {"speed", 12, .1f, 1000, false, "Meters per second for all of it"},
                {"smooth", .3f, .01f, 60, false, "Seconds that it comes behind"}},
               ComponentType::Needs::Nothing,
               makeBehaviour<Code>});
}
