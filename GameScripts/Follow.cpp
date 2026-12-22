#include <engine/component.hpp>
#include <engine/math.hpp>
using namespace engine;
namespace {
struct Code : Behaviour {
    float speed, sees, stop;
    explicit Code(const Component& c)
        : speed(c.values.at("speed")), sees(c.values.at("sees")), stop(c.values.at("stop")) {}
    void start() override {
        if (world->object(self).parent >= 0)
            throw std::runtime_error("it must have no parent");
    }
    void update(float dt) override {
        auto* walker = world->walker();
        if (!walker)
            return;
        auto t = world->object(self).transform;
        auto way = world->ground(walker->feet() - t.position); // It keeps its height.
        const float far = length(way);
        if (far > sees || far < .01f)
            return;
        if (world->plane() == Plane::None) // In 2D the Sprite can mirror itself: face.
            t.rotation.y = -std::atan2(way.x, way.z);
        world->move(self, t.position + unit(way) * std::clamp(far - stop, 0.f, speed * dt), t.rotation);
    }
};
Script script({"Follow",
               "Goes to the player who comes near, and turns to them",
               {{"speed", 2, 0, 50, false, "Meters per second"},
                {"sees", 12, .1, 10000, false, "Meters: farther away it stands still"},
                {"stop", 1.5, 0, 1000, false, "Meters to keep from the player"}},
               ComponentType::Needs::Still,
               makeBehaviour<Code>});
} // namespace
