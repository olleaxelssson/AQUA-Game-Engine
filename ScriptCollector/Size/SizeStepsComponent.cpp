#include <engine/component.hpp>
#include <engine/math.hpp>
using namespace engine;
namespace {
struct Code : Behaviour {
    float times, reach;
    int steps, last;
    int step = 0;
    Vec3 full;
    bool sent = false;
    explicit Code(const Component& c) : times(c.values.at("times")), reach(c.values.at("reach")), steps(int(c.values.at("steps"))), last(int(c.values.at("last"))) {}
    float away() const { return world->walker() ? length(world->middle() - world->position(self)) : 1e9f; }
    void sound() {
        if (!world->object(self).sound.file.empty())
            world->play(self);
    }
    void tell(bool now) {
        if (last && now != sent)
            world->send(last, sent = now);
    }
    void start() override { full = world->object(self).transform.scale; }
    void update(float) override {
        if (away() < reach && world->use(Act::Use, "Change the size", away())) {
            step = (step + 1) % steps, sound();
            world->resize(self, full * std::pow(times, float(step)));
        }
        tell(step == steps - 1);
    }
    std::vector<float> save() const override { return {float(step), float(sent)}; }
    void load(const std::vector<float>& v) override { step = int(v.at(0)); tell(v.at(1) > 0); }
};
Script script({"SizeStepsComponent",
               "The player presses E to make it one size larger. After the last it is small again: a puzzle or a toy",
               {{"steps", 3, 2, 20, true, "How many sizes"},
                {"times", 1.5f, 1.01f, 10, false, "Times the size before"},
                {"reach", 2.5f, .1f, 100, false, "Meters from the player"},
                {"last", 0, 0, 64, true, "On while it has the largest size. 0: none"}},
               ComponentType::Needs::Still,
               makeBehaviour<Code>});
}
