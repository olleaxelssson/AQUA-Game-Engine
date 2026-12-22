#include <engine/component.hpp>
#include <engine/math.hpp>
using namespace engine;
namespace {
struct Code : Behaviour {
    float sees, speed;
    explicit Code(const Component& c)
        : sees(c.values.at("sees")), speed(c.values.at("speed") * pi / 180) {}
    void start() override {
        if (world->object(self).parent >= 0)
            throw std::runtime_error("it must have no parent");
    }
    void update(float dt) override {
        auto* walker = world->walker();
        if (!walker)
            return;
        auto t = world->object(self).transform;
        const bool deep = world->plane() == Plane::None;
        auto way = walker->feet() - t.position;
        way = deep ? flat(way) : Vec3{way.x, way.y, 0};
        if (length(way) > sees || length(way) < .01f)
            return;
        auto& angle = deep ? t.rotation.y : t.rotation.z; // In 2D its right side looks at the player.
        angle += std::clamp(wrap(-(deep ? std::atan2(way.x, way.z) : std::atan2(way.y, way.x)) - angle), -speed * dt, speed * dt);
        world->move(self, t.position, t.rotation);
    }
};
Script script({"LookAt",
               "Turns to the player who comes near",
               {{"sees", 20, .1, 10000, false, "Meters: farther away it does not turn"},
                {"speed", 180, 1, 3600, false, "Degrees per second"}},
               ComponentType::Needs::Still,
               makeBehaviour<Code>});
} // namespace
