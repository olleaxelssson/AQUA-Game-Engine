#include <engine/component.hpp>
#include <engine/math.hpp>
using namespace engine;
namespace {
struct Code : Behaviour {
    float x, y, z, seconds, spin, damage, reach;
    float time = 0, wait = 0;
    Vec3 home;
    explicit Code(const Component& c)
        : x(c.values.at("x")), y(c.values.at("y")), z(c.values.at("z")), seconds(c.values.at("seconds")), spin(c.values.at("spin")), damage(c.values.at("damage")), reach(c.values.at("reach")) {}
    float away() const { return world->walker() ? length(world->middle() - world->position(self)) : 1e9f; }
    void sound() {
        if (!world->object(self).sound.file.empty())
            world->play(self);
    }
    void start() override { home = world->object(self).transform.position; }
    void update(float dt) override {
        time = std::fmod(time + dt, seconds * 2), wait -= dt;
        auto t = world->object(self).transform;
        t.rotation.x += spin * pi / 180 * dt;
        world->move(self, home + Vec3{x, y, z} * ease(1 - std::abs(time / seconds - 1)), t.rotation);
        if (wait <= 0 && away() < reach)
            wait = .8f, world->hurt(player, damage, world->position(self)), sound();
    }
    std::vector<float> save() const override { return {time}; }
    void load(const std::vector<float>& v) override { time = v.at(0); }
};
Script script({"SawBladeComponent",
               "A round blade that turns and moves to and fro. It hurts the player",
               {{"x", 3, -1000, 1000, false, "Meters that it moves"},
                {"y", 0, -1000, 1000, false, "Meters that it moves"},
                {"z", 0, -1000, 1000, false, "Meters that it moves"},
                {"seconds", 2, .1f, 600, false, "For one way"},
                {"spin", 900, -10000, 10000, false, "Degrees per second"},
                {"damage", 20, 0, 100000, false, "Health that it takes"},
                {"reach", 1, .1f, 100, false, "Meters from its middle"}},
               ComponentType::Needs::Still,
               makeBehaviour<Code>});
}
