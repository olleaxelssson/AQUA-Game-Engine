#include <engine/component.hpp>
#include <engine/math.hpp>
using namespace engine;
namespace {
struct Code : Behaviour {
    float times, seconds, now = 0;
    explicit Code(const Component& c) : times(c.values.at("times")), seconds(c.values.at("seconds")) {}
    void update(float dt) override {
        now = std::clamp(now + (world->walker() && world->held(Act::Aim) ? dt : -dt) / seconds, 0.f, 1.f);
        if (now > 0)
            world->zoom(1 + (times - 1) * now * now * (3 - 2 * now));
    }
};
Script script({"CameraZoomComponent",
               "The view comes nearer while the right mouse button is down",
               {{"times", 2, 1, 20, false, "2: twice as near"},
                {"seconds", .15f, .01f, 10, false, "Until it is there"}},
               ComponentType::Needs::Nothing,
               makeBehaviour<Code>});
}
