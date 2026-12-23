#include <engine/component.hpp>
#include <engine/math.hpp>
using namespace engine;
namespace {
struct Code : Behaviour {
    float radius, speed, every, dive, sees, damage;
    float angle = 0, wait = 0, time = -1;
    bool struck = false;
    Vec3 home, goal;
    std::minstd_rand random{std::random_device{}()};
    explicit Code(const Component& c)
        : radius(c.values.at("radius")), speed(c.values.at("speed")), every(c.values.at("every")), dive(c.values.at("dive")), sees(c.values.at("sees")), damage(c.values.at("damage")) {}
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
        if (world->plane() != Plane::None)
            throw std::runtime_error("it is for 3D levels");
        home = world->object(self).transform.position, wait = every * any(.5f, 1);
    }
    void update(float dt) override {
        angle = wrap(angle + speed / radius * dt), wait -= dt;
        const auto round = home + heading(angle) * radius + Vec3{0, .3f * std::sin(angle * 3), 0};
        if (time < 0 && wait <= 0 && away() < sees)
            time = 0, struck = false, goal = world->middle() + Vec3{0, .3f, 0}, sound();
        auto t = world->object(self).transform;
        auto at = round;
        if (time >= 0) {
            time += dt;
            at = mix(round, goal, std::sin(std::min(1.f, time / dive) * pi));
            if (!struck && away() < 1.1f)
                struck = true, world->hurt(player, damage, t.position);
            if (time >= dive)
                time = -1, wait = every;
        }
        if (const auto way = at - t.position; length(flat(way)) > .001f)
            t.rotation.y = -yawOf(way);
        world->move(self, at, t.rotation);
    }
};
Script script({"BatSwoopComponent",
               "Flies in rounds over its place, and dives at the player now and then: bats, birds and ghosts",
               {{"radius", 3, .1f, 1000, false, "Meters of its rounds"},
                {"speed", 4, .1f, 200, false, "Meters per second on a round"},
                {"every", 4, .5f, 600, false, "Seconds between two dives"},
                {"dive", 1.2f, .1f, 60, false, "Seconds for a dive"},
                {"sees", 14, .1f, 1000, false, "Meters"},
                {"damage", 10, 0, 100000, false, "Health that it takes"}},
               ComponentType::Needs::Still,
               makeBehaviour<Code>});
}
