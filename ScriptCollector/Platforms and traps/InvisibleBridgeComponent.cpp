#include <engine/component.hpp>
#include <engine/math.hpp>
using namespace engine;
namespace {
struct Code : Behaviour {
    float reach, seconds;
    float part = 0;
    Vec3 full;
    explicit Code(const Component& c) : reach(c.values.at("reach")), seconds(c.values.at("seconds")) {}
    float away() const { return world->walker() ? length(world->middle() - world->position(self)) : 1e9f; }
    void sound() {
        if (!world->object(self).sound.file.empty())
            world->play(self);
    }
    void start() override { full = world->object(self).transform.scale, world->show(self, false); }
    void update(float dt) override {
        const float before = part;
        part = std::clamp(part + (away() < reach ? dt : -dt) / seconds, 0.f, 1.f);
        if (part == before)
            return;
        if (before <= 0)
            sound();
        if (before <= 0 || part <= 0)
            world->show(self, part > 0);
        world->resize(self, full * std::max(ease(part), .01f));
    }
};
Script script({"InvisibleBridgeComponent",
               "Is only there when the player is near, and grows in: a secret way over a gap",
               {{"reach", 5, .1f, 1000, false, "Meters. Farther away it is gone, and nobody can stand on it"},
                {"seconds", .3f, .02f, 60, false, "To come and go"}},
               ComponentType::Needs::Still,
               makeBehaviour<Code>});
}
