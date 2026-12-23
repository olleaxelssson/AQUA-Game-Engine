#include <engine/component.hpp>
#include <engine/math.hpp>
using namespace engine;
namespace {
struct Code : Behaviour {
    float wide, high, speed;
    Vec3 home, goal, way;
    std::minstd_rand random{std::random_device{}()};
    explicit Code(const Component& c) : wide(c.values.at("wide")), high(c.values.at("high")), speed(c.values.at("speed")) {}
    float any(float low, float high) {
        return low + (high - low) * float(random() % 10001) / 10000;
    }
    void start() override {
        if (world->object(self).parent >= 0)
            throw std::runtime_error("it must have no parent");
        if (world->plane() != Plane::None)
            throw std::runtime_error("it is for 3D levels");
        home = goal = world->object(self).transform.position, way = {0, 0, .01f};
    }
    void update(float dt) override {
        auto t = world->object(self).transform;
        if (length(goal - t.position) < .6f)
            goal = home + Vec3{any(-wide, wide) / 2, any(-high, high) / 2, any(-wide, wide) / 2};
        way = mix(way, unit(goal - t.position) * speed, approach(1.5f, dt));
        if (length(way) < .001f)
            return;
        t.position += way * dt;
        t.rotation.y += wrap(-yawOf(way) - t.rotation.y) * approach(5, dt);
        t.rotation.x = std::asin(std::clamp(way.y / length(way), -1.f, 1.f)) * .7f;
        world->move(self, t.position, t.rotation);
    }
};
Script script({"FishSwimComponent",
               "Swims or flies around in a box of space, in soft curves: fish, insects and lanterns",
               {{"wide", 6, .1f, 1000, false, "Meters of the box along x and z"},
                {"high", 2, 0, 1000, false, "Meters"},
                {"speed", 1.2f, .01f, 100, false, "Meters per second"}},
               ComponentType::Needs::Still,
               makeBehaviour<Code>});
}
