#include <engine/component.hpp>
#include <engine/math.hpp>
using namespace engine;
namespace {
struct Code : Behaviour {
    float seconds;
    int times;
    float gone = 0;
    int done = 0;
    Vec3 home;
    explicit Code(const Component& c) : seconds(c.values.at("seconds")), times(int(c.values.at("times"))) {}
    void sound() {
        if (!world->object(self).sound.file.empty())
            world->play(self);
    }
    void start() override {
        if (world->object(self).parent >= 0)
            throw std::runtime_error("it must have no parent");
        home = world->object(self).transform.position;
    }
    void update(float dt) override {
        if (!world->hidden().contains(self) || (times && done >= times))
            return void(gone = 0);
        if ((gone += dt) < seconds)
            return;
        gone = 0, done++;
        world->bring(self, home), sound();
    }
    std::vector<float> save() const override { return {gone, float(done)}; }
    void load(const std::vector<float>& v) override { gone = v.at(0), done = int(v.at(1)); }
};
Script script({"ReviveAfterTimeComponent",
               "Comes back some seconds after it went away, at its start: enemies, targets and crates",
               {{"seconds", 10, .1f, 3600, false, "Seconds"},
                {"times", 0, 0, 100000, true, "How often. 0: without an end"}},
               ComponentType::Needs::Nothing,
               makeBehaviour<Code>});
}
