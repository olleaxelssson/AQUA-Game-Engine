#include <engine/component.hpp>
#include <engine/math.hpp>
using namespace engine;
namespace {
struct Code : Behaviour {
    float speed, sees, damage, again;
    float time = 0, wait = 0;
    Legs legs;
    std::minstd_rand random{std::random_device{}()};
    explicit Code(const Component& c) : speed(c.values.at("speed")), sees(c.values.at("sees")), damage(c.values.at("damage")), again(c.values.at("again")) {}
    float any(float low, float high) {
        return low + (high - low) * float(random() % 10001) / 10000;
    }
    float away() const { return world->walker() ? length(world->middle() - world->position(self)) : 1e9f; }
    void sound() {
        if (!world->object(self).sound.file.empty())
            world->play(self);
    }
    void start() override {
        if (world->object(self).parent >= 0)
            throw std::runtime_error("it must have no parent");
        legs.start(*world, self), time = any(0, 10);
    }
    void update(float dt) override {
        wait -= dt, time += dt;
        const float far = away();
        if (far > sees)
            return;
        if (far > 1.4f)
            return void(legs.go(*world, self, world->walker()->feet() + Vec3{0, legs.above(), 0}, speed * std::max(.05f, .55f + .45f * std::sin(time * 2.6f) + .3f * std::sin(time * 1.1f)), dt));
        legs.rest(*world, self);
        if (wait <= 0)
            wait = again, world->hurt(player, damage, world->position(self)), sound();
    }
};
Script script({"ZombieShambleComponent",
               "Goes slowly to the player with stops and lurches, and hits when it is near",
               {{"speed", 1.6f, 0, 50, false, "Meters per second at the most"},
                {"sees", 12, .1f, 1000, false, "Meters"},
                {"damage", 12, 0, 100000, false, "Health that it takes"},
                {"again", 1.5f, .1f, 60, false, "Seconds between two hits"}},
               ComponentType::Needs::Still,
               makeBehaviour<Code>});
}
