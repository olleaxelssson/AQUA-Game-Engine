#include <engine/component.hpp>
#include <engine/math.hpp>
using namespace engine;
namespace {
struct Code : Behaviour {
    float speed, sees;
    explicit Code(const Component& c) : speed(c.values.at("speed")), sees(c.values.at("sees")) {}
    void start() override {
        if (world->object(self).parent >= 0)
            throw std::runtime_error("it must have no parent");
    }
    void update(float dt) override {
        if (!world->walker())
            return;
        auto t = world->object(self).transform;
        const auto away = world->ground(t.position - world->walker()->feet());
        if (length(away) > sees || length(away) < .01f)
            return;
        const auto straight = unit(away);
        for (float turn : {0.f, .7f, -.7f, 1.4f, -1.4f}) {
            const float c = std::cos(turn), s = std::sin(turn);
            const auto way = world->plane() == Plane::None ? Vec3{straight.x * c + straight.z * s, 0, straight.z * c - straight.x * s}
                             : world->plane() == Plane::Above ? Vec3{straight.x * c - straight.y * s, straight.y * c + straight.x * s, 0} : straight;
            if (world->physics().raycast(t.position, way, .8f, 0xffff, self))
                continue;
            t.position = t.position + way * (speed * dt);
            if (world->plane() == Plane::None)
                t.rotation.y += wrap(-std::atan2(way.x, way.z) - t.rotation.y) * std::min(1.f, dt * 10);
            break;
        }
        world->move(self, t.position, t.rotation);
    }
};
Script script({"FleeComponent",
               "Runs away from the player who comes near: animals and thieves",
               {{"speed", 4, 0, 50, false, "Meters per second. The player runs 6.5"},
                {"sees", 7, .1f, 1000, false, "Meters"}},
               ComponentType::Needs::Still,
               makeBehaviour<Code>});
}
