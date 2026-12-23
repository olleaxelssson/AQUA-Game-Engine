#include <engine/component.hpp>
#include <engine/math.hpp>
using namespace engine;
namespace {
struct Code : Behaviour {
    float times, seconds;
    float left = 0;
    Vec3 full;
    explicit Code(const Component& c) : times(c.values.at("times")), seconds(c.values.at("seconds")) {}
    void sound() {
        if (!world->object(self).sound.file.empty())
            world->play(self);
    }
    void start() override { full = world->object(self).transform.scale; }
    void touch(size_t, bool begin) override {
        if (begin)
            left = 1, sound();
    }
    void update(float dt) override {
        if (left <= 0)
            return;
        left = std::max(0.f, left - dt / seconds);
        world->resize(self, full * mix(1.f, times, std::sin(left * pi)));
    }
};
Script script({"PopOnTouchComponent",
               "Gets larger for a moment when something touches it",
               {{"times", 1.3f, .1f, 10, false, "Times its size"},
                {"seconds", .3f, .02f, 60, false, "Until it has its size again"}},
               ComponentType::Needs::Still,
               makeBehaviour<Code>});
}
