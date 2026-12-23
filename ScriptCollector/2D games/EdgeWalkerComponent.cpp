#include <engine/component.hpp>
#include <engine/math.hpp>
using namespace engine;
namespace {
struct Code : Behaviour {
    float speed, damage;
    float side = 1, wait = 0;
    explicit Code(const Component& c) : speed(c.values.at("speed")), damage(c.values.at("damage")) {}
    float away() const { return world->walker() ? length(world->middle() - world->position(self)) : 1e9f; }
    void sound() {
        if (!world->object(self).sound.file.empty())
            world->play(self);
    }
    void start() override {
        if (world->object(self).parent >= 0)
            throw std::runtime_error("it must have no parent");
        if (world->plane() != Plane::Side)
            throw std::runtime_error("it is for 2D levels from the side");
    }
    void update(float dt) override {
        auto t = world->object(self).transform;
        const float half = std::abs(t.scale.x) / 2, tall = t.scale.y / 2;
        wait -= dt;
        if (world->physics().raycast(t.position, {side, 0, 0}, half + .1f, 0xffff, self) || !world->physics().raycast(t.position + Vec3{side * half, 0, 0}, {0, -1, 0}, tall + .3f, 0xffff, self))
            side = -side;
        else
            t.position.x += side * speed * dt;
        world->move(self, t.position, t.rotation);
        if (damage > 0 && wait <= 0 && away() < half + .6f)
            wait = 1, world->hurt(player, damage, t.position), sound();
    }
    std::vector<float> save() const override { return {side}; }
    void load(const std::vector<float>& v) override { side = v.at(0); }
};
Script script({"EdgeWalkerComponent",
               "Walks on a platform and turns around at its edge and at walls. For 2D from the side",
               {{"speed", 1.5f, .01f, 50, false, "Meters per second"},
                {"damage", 0, 0, 100000, false, "Health that it takes from the player who touches it"}},
               ComponentType::Needs::Still,
               makeBehaviour<Code>});
}
