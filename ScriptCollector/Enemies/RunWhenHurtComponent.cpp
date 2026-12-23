#include <engine/component.hpp>
#include <engine/math.hpp>
using namespace engine;
namespace {
struct Code : Behaviour {
    float speed, seconds;
    float left = 0;
    Legs legs;
    explicit Code(const Component& c) : speed(c.values.at("speed")), seconds(c.values.at("seconds")) {}
    void sound() {
        if (!world->object(self).sound.file.empty())
            world->play(self);
    }
    void start() override {
        if (world->object(self).parent >= 0)
            throw std::runtime_error("it must have no parent");
        legs.start(*world, self);
    }
    void hurt(size_t who, float amount, Vec3) override {
        if (who == self && amount > 0)
            left = seconds, sound();
    }
    void update(float dt) override {
        if (left <= 0 || !world->walker())
            return;
        left -= dt;
        const auto at = world->object(self).transform.position;
        const auto way = unit(world->ground(at - world->middle()));
        for (float turn : {0.f, .9f, -.9f, 1.8f, -1.8f}) {
            const float c = std::cos(turn), s = std::sin(turn);
            const auto to = world->plane() == Plane::None ? Vec3{way.x * c + way.z * s, 0, way.z * c - way.x * s} : world->plane() == Plane::Above ? Vec3{way.x * c - way.y * s, way.y * c + way.x * s, 0} : way;
            if (legs.go(*world, self, at + to * 3, speed, dt))
                break;
        }
    }
    std::vector<float> save() const override { return {left}; }
    void load(const std::vector<float>& v) override { left = v.at(0); }
};
Script script({"RunWhenHurtComponent",
               "Runs away from the player for some seconds after a hit: animals, thieves and weak enemies",
               {{"speed", 6, 0, 50, false, "Meters per second"},
                {"seconds", 4, .1f, 600, false, "How long"}},
               ComponentType::Needs::Still,
               makeBehaviour<Code>});
}
