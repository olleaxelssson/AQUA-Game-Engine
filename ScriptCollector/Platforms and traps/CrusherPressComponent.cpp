#include <engine/component.hpp>
#include <engine/math.hpp>
using namespace engine;
namespace {
struct Code : Behaviour {
    float depth, wait, rest, speed, damage;
    bool watches;
    float time = 0, now = 0, fall = 0;
    int step = 0;
    bool struck = false;
    Vec3 home;
    explicit Code(const Component& c)
        : depth(c.values.at("depth")), wait(c.values.at("wait")), rest(c.values.at("rest")), speed(c.values.at("speed")), damage(c.values.at("damage")), watches(c.values.at("watches") > 0) {}
    float away() const { return world->walker() ? length(world->middle() - world->position(self)) : 1e9f; }
    void sound() {
        if (!world->object(self).sound.file.empty())
            world->play(self);
    }
    void start() override { home = world->object(self).transform.position; }
    bool below() const {
        if (!world->walker())
            return false;
        const auto size = world->object(self).transform.scale;
        const auto way = world->walker()->feet() - world->position(self);
        return std::abs(way.x) < size.x / 2 + .25f && std::abs(way.z) < size.z / 2 + .25f && way.y < 0;
    }
    void update(float dt) override {
        time += dt;
        if (step == 0 && time > wait && (!watches || below()))
            step = 1, fall = 0, struck = false;
        if (step == 1) {
            fall += 40 * dt, now = std::min(depth, now + fall * dt);
            if (!struck && below() && world->position(self).y - world->object(self).transform.scale.y / 2 < world->walker()->feet().y + world->walker()->height())
                struck = true, world->hurt(player, damage, world->position(self));
            if (now >= depth) {
                step = 2, time = 0, sound();
                if (const float far = away(); far < 12)
                    world->shake(.15f * (1 - far / 12));
            }
        } else if (step == 2 && time > rest && (now = std::max(0.f, now - speed * dt)) <= 0)
            step = 0, time = 0;
        world->move(self, home + Vec3{0, -now, 0}, world->object(self).transform.rotation);
    }
};
Script script({"CrusherPressComponent",
               "A block that falls hard, waits, and goes up slowly. Who is below it is hurt. Its place is the highest point",
               {{"depth", 3, .1f, 1000, false, "Meters that it falls"},
                {"wait", 1.5f, .05f, 600, false, "Seconds at the top"},
                {"rest", .6f, 0, 600, false, "Seconds at the bottom"},
                {"speed", 1.5f, .01f, 100, false, "Meters per second on the way up"},
                {"damage", 100, 0, 100000, false, "Health that it takes"},
                {"watches", 0, 0, 1, true, "It only falls when the player is below it"}},
               ComponentType::Needs::Still,
               makeBehaviour<Code>});
}
