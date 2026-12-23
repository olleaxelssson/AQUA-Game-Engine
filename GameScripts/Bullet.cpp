#include <engine/component.hpp>
#include <engine/math.hpp>
using namespace engine;
namespace {
struct Code : Behaviour {
    float seconds, drop, damage, age = 0;
    bool hit = false;
    explicit Code(const Component& c) : seconds(c.values.at("seconds")), drop(c.values.at("drop")), damage(c.values.at("damage")) {}
    void start() override {
        if (world->object(self).body != Body::Dynamic)
            throw std::runtime_error("its body must be Dynamic");
        world->show(self, false); // Until a Shoot fires it.
    }
    void touch(size_t, bool begin) override { hit |= begin; }
    void update(float dt) override {
        if (world->hidden().contains(self)) {
            age = 0, hit = false;
            return;
        }
        age += dt;
        if (world->plane() != Plane::Above)
            world->physics().impulse(self, {0, 9.81f * dt * (1 - drop) * world->object(self).mass, 0});
        if (auto* walker = world->walker(); walker && damage > 0) { // Physics does not tell when a body hits the player from the side.
            auto way = world->position(self) - walker->feet();
            const float tall = world->plane() == Plane::None ? 1.75f : world->plane() == Plane::Side ? 1.f : 0.f;
            way.y -= std::clamp(way.y, 0.f, tall);
            if (length(way) < .45f) {
                hit = true;
                if (world->kept().contains("health"))
                    world->keep("health", world->kept("health") - damage);
            }
        }
        if (hit || age > seconds)
            world->show(self, false);
    }
};
Script script({"Bullet",
               "Something that Shoot fires. It hides until then, and goes away when it hits. Breakable things and the player feel it",
               {{"seconds", 3, .1f, 600, false, "Then it goes away"},
                {"drop", 0, 0, 1, false, "0: it flies straight. 1: it falls like a ball"},
                {"damage", 20, 0, 100000, false, "Health that it takes from the player"}},
               ComponentType::Needs::Solid,
               makeBehaviour<Code>});
} // namespace
