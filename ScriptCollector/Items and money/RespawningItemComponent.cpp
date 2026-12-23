#include <engine/component.hpp>
#include <engine/math.hpp>
using namespace engine;
namespace {
struct Code : Behaviour {
    float seconds;
    float gone = 0, grow = 1;
    Vec3 full;
    explicit Code(const Component& c) : seconds(c.values.at("seconds")) {}
    void sound() {
        if (!world->object(self).sound.file.empty())
            world->play(self);
    }
    void start() override { full = world->object(self).transform.scale; }
    void update(float dt) override {
        if (world->hidden().contains(self)) {
            if ((gone += dt) < seconds)
                return;
            gone = grow = 0, world->show(self, true), sound();
        }
        if (grow >= 1 || world->object(self).body == Body::Dynamic)
            return;
        grow = std::min(1.f, grow + dt / .3f);
        world->resize(self, full * std::max(.05f, ease(grow)));
    }
    std::vector<float> save() const override { return {gone}; }
    void load(const std::vector<float>& v) override { gone = v.at(0); }
};
Script script({"RespawningItemComponent",
               "Comes back some seconds after somebody took it, and gets large: health, coins and weapons. Use it with a script that hides it",
               {{"seconds", 15, .1f, 3600, false, "Until it is there again"}},
               ComponentType::Needs::Nothing,
               makeBehaviour<Code>});
}
