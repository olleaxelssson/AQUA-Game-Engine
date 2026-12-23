#include <engine/component.hpp>
#include <engine/math.hpp>
using namespace engine;
namespace {
struct Code : Behaviour {
    float speed, sees, angle, damage;
    float wait = 0;
    Legs legs;
    explicit Code(const Component& c) : speed(c.values.at("speed")), sees(c.values.at("sees")), angle(c.values.at("angle")), damage(c.values.at("damage")) {}
    float away() const { return world->walker() ? length(world->middle() - world->position(self)) : 1e9f; }
    void sound() {
        if (!world->object(self).sound.file.empty())
            world->play(self);
    }
    void start() override {
        if (world->object(self).parent >= 0)
            throw std::runtime_error("it must have no parent");
        if (world->plane() != Plane::None)
            throw std::runtime_error("it is for 3D levels");
        legs.start(*world, self);
    }
    void update(float dt) override {
        wait -= dt;
        const float far = away();
        if (far > sees)
            return;
        const auto way = world->position(self) - world->middle();
        if (dot(unit(way), world->aim()) > std::cos(angle * pi / 180) && (far < 1.1f || !world->physics().raycast(world->middle(), way, far - 1, 0xffff, self)))
            return;
        if (far > 1.3f)
            return void(legs.go(*world, self, world->walker()->feet() + Vec3{0, legs.above(), 0}, speed, dt));
        if (wait <= 0)
            wait = 1, world->hurt(player, damage, world->position(self)), sound();
    }
};
Script script({"WeepingStatueComponent",
               "Only moves while the player does not look at it. When it is near enough it hurts",
               {{"speed", 5, 0, 100, false, "Meters per second"},
                {"sees", 20, .1f, 1000, false, "Meters"},
                {"angle", 45, 1, 180, false, "Degrees from the middle of the picture that count as seen"},
                {"damage", 40, 0, 100000, false, "Health that it takes"}},
               ComponentType::Needs::Still,
               makeBehaviour<Code>});
}
