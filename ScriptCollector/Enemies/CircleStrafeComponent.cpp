#include <engine/component.hpp>
#include <engine/math.hpp>
using namespace engine;
namespace {
struct Code : Behaviour {
    float speed, distance, sees, change;
    float wait = 0, side = 1;
    Legs legs;
    std::minstd_rand random{std::random_device{}()};
    explicit Code(const Component& c) : speed(c.values.at("speed")), distance(c.values.at("distance")), sees(c.values.at("sees")), change(c.values.at("change")) {}
    float any(float low, float high) {
        return low + (high - low) * float(random() % 10001) / 10000;
    }
    float away() const { return world->walker() ? length(world->middle() - world->position(self)) : 1e9f; }
    void start() override {
        if (world->object(self).parent >= 0)
            throw std::runtime_error("it must have no parent");
        if (world->plane() != Plane::None)
            throw std::runtime_error("it is for 3D levels");
        legs.start(*world, self);
    }
    void update(float dt) override {
        const float far = away();
        if (far > sees)
            return;
        if ((wait -= dt) <= 0)
            wait = change * any(.6f, 1.4f), side = any(0, 1) > .5f ? 1.f : -1.f;
        const auto feet = world->walker()->feet();
        const float a = yawOf(world->position(self) - feet) + side * .5f;
        if (!legs.go(*world, self, feet + heading(a) * distance + Vec3{0, legs.above(), 0}, speed, dt))
            side = -side;
        auto t = world->object(self).transform;
        t.rotation.y = -yawOf(feet - t.position);
        world->move(self, t.position, t.rotation);
    }
};
Script script({"CircleStrafeComponent",
               "Goes around the player at a distance and looks at the player: a wolf, a boxer or a gunman. Add WeaponComponent for shots",
               {{"speed", 3, 0, 50, false, "Meters per second"},
                {"distance", 5, .5f, 1000, false, "Meters from the player"},
                {"sees", 15, .1f, 1000, false, "Meters"},
                {"change", 3, .1f, 600, false, "Seconds until it can go the other way round"}},
               ComponentType::Needs::Still,
               makeBehaviour<Code>});
}
