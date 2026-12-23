#include <engine/component.hpp>
#include <engine/flat.hpp>
#include <engine/math.hpp>
using namespace engine;
namespace {
struct Code : Behaviour {
    float reach, force;
    bool holds = false;
    explicit Code(const Component& c) : reach(c.values.at("reach")), force(c.values.at("throw")) {}
    void start() override {
        if (world->object(self).body != Body::Dynamic)
            throw std::runtime_error("its body must be Dynamic");
    }
    bool busy() const {
        for (size_t i = 0; i < world->size(); i++)
            if (auto* c = findComponent(world->object(i), "GrabbableComponent"); c && c->values.contains("held") && c->values.at("held") > 0)
                return true;
        return false;
    }
    void hold(bool on) { world->set(self, "GrabbableComponent", "held", on), holds = on; }
    void update(float dt) override {
        if (!world->walker() || world->hidden().contains(self)) {
            if (holds)
                hold(false);
            return;
        }
        auto& sim = world->physics();
        const float mass = world->object(self).mass;
        const auto from = world->middle() + Vec3{0, .3f, 0}, at = world->position(self);
        if (holds) {
            const auto way = from + world->aim() * 1.6f - at;
            const auto speed = way * std::min(12.f, 15 / std::max(length(way), .01f));
            if (length(way) > 4)
                return hold(false);
            const bool drop = world->use(Act::Use, "", -1);
            sim.impulse(self, (speed - sim.velocity(self) + Vec3{0, world->plane() == Plane::Above ? 0 : 9.81f * dt, 0}) * mass);
            if (world->held(Act::Attack))
                sim.impulse(self, world->aim() * (force * mass)), hold(false);
            else if (drop)
                hold(false);
            return;
        }
        const auto way = at - from;
        if (length(way) > reach || dot(flat(way), flat(world->aim())) < 0 || busy())
            return;
        if (world->use(Act::Use, "Pick up", length(way)))
            hold(true);
    }
};
Script script({"GrabbableComponent",
               "The player picks it up with the Use key, puts it down with the same key, and throws it with the left mouse button",
               {{"reach", 2.2f, .1f, 100, false, "Meters from the player"},
                {"throw", 9, 0, 100, false, "Meters per second"}},
               ComponentType::Needs::Solid,
               makeBehaviour<Code>});
}
