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
        auto way = flat(walker->feet() - t.position);
        if (length(way) > sees || length(way) < .01f)
            return;
        t.rotation.y += std::clamp(wrap(-std::atan2(way.x, way.z) - t.rotation.y), -speed * dt, speed * dt);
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
