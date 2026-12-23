#include <engine/component.hpp>
#include <engine/math.hpp>
using namespace engine;
namespace {
struct Code : Behaviour {
    float angle, smooth;
    bool stands = false;
    Vec3 home;
    explicit Code(const Component& c) : angle(c.values.at("angle")), smooth(c.values.at("smooth")) {}
    void start() override {
        if (world->plane() != Plane::None)
            throw std::runtime_error("it is for 3D levels");
        home = world->object(self).transform.rotation;
    }
    void touch(size_t other, bool begin) override {
        if (other == player)
            stands = begin;
    }
    void update(float dt) override {
        Vec3 goal = home;
        auto t = world->object(self).transform;
        if (stands && world->walker()) {
            const auto way = world->walker()->feet() - world->position(self), ahead = heading(-home.y);
            const float most = angle * pi / 180;
            goal += Vec3{std::clamp(-dot(way, ahead) / t.scale.z * 2, -1.f, 1.f) * most, 0, std::clamp(dot(way, {ahead.z, 0, -ahead.x}) / t.scale.x * 2, -1.f, 1.f) * most};
        }
        world->move(self, t.position, mix(t.rotation, goal, approach(1 / smooth, dt)));
    }
};
Script script({"TiltingPlatformComponent",
               "Leans to the side where the player stands. Give it a Static body",
               {{"angle", 18, 0, 80, false, "Degrees at the edge"},
                {"smooth", .6f, .01f, 60, false, "Seconds that it comes behind"}},
               ComponentType::Needs::Still,
               makeBehaviour<Code>});
}
