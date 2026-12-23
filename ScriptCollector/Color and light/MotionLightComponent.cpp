#include <engine/component.hpp>
#include <engine/flat.hpp>
#include <engine/math.hpp>
using namespace engine;
namespace {
struct Code : Behaviour {
    float reach, stays, fade;
    float full = 0, now = 0, left = 0;
    explicit Code(const Component& c) : reach(c.values.at("reach")), stays(c.values.at("stays")), fade(c.values.at("fade")) {}
    float away() const { return world->walker() ? length(world->middle() - world->position(self)) : 1e9f; }
    void sound() {
        if (!world->object(self).sound.file.empty())
            world->play(self);
    }
    void start() override {
        if (!findComponent(world->object(self), "Lamp"))
            throw std::runtime_error("give the object a Lamp");
        full = valueOf(*findComponent(world->object(self), "Lamp"), "intensity", 20), world->set(self, "Lamp", "intensity", 0);
    }
    void update(float dt) override {
        left -= dt;
        if (away() < reach) {
            if (left <= 0 && now <= 0)
                sound();
            left = std::max(stays, dt);
        }
        now = std::clamp(now + (left > 0 ? dt : -dt) / fade, 0.f, 1.f);
        world->set(self, "Lamp", "intensity", full * ease(now));
    }
};
Script script({"MotionLightComponent",
               "The Lamp of this object goes on when the player comes near, and off some time later: a street, a hall or a garden",
               {{"reach", 5, .1f, 1000, false, "Meters"},
                {"stays", 2, 0, 3600, false, "Seconds that it stays on after that"},
                {"fade", .3f, .01f, 60, false, "Seconds to go on or off"}},
               ComponentType::Needs::Nothing,
               makeBehaviour<Code>});
}
