#include <engine/component.hpp>
#include <engine/math.hpp>
using namespace engine;
namespace {
struct Code : Behaviour {
    float height, speed;
    explicit Code(const Component& c) : height(c.values.at("height")), speed(c.values.at("speed")) {}
    void start() override {
        if (world->object(self).parent >= 0)
            throw std::runtime_error("it must have no parent");
        if (world->plane() != Plane::None)
            throw std::runtime_error("it is for 3D levels");
    }
    void update(float dt) override {
        auto t = world->object(self).transform;
        const auto floor = world->physics().raycast(t.position + Vec3{0, 1, 0}, {0, -1, 0}, height + 100, 0xffff, self);
        if (!floor)
            return;
        t.position.y += std::clamp(floor->point.y + height - t.position.y, -speed * dt, speed * dt);
        world->move(self, t.position, t.rotation);
    }
};
Script script({"GroundHuggerComponent",
               "Stays at the same height over the ground below it, over hills and steps. Use it with another script that moves it",
               {{"height", .5f, 0, 1000, false, "Meters over the ground"},
                {"speed", 6, .1f, 1000, false, "Meters per second, up or down"}},
               ComponentType::Needs::Still,
               makeBehaviour<Code>});
}
