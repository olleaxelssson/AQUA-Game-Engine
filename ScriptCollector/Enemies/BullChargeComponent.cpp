#include <engine/component.hpp>
#include <engine/math.hpp>
using namespace engine;
namespace {
struct Code : Behaviour {
    float sees, ready, speed, distance, damage, rest;
    float time = 0, gone = 0;
    int step = 0;
    bool struck = false;
    Vec3 way;
    explicit Code(const Component& c)
        : sees(c.values.at("sees")), ready(c.values.at("ready")), speed(c.values.at("speed")), distance(c.values.at("distance")), damage(c.values.at("damage")), rest(c.values.at("rest")) {}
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
    }
    void update(float dt) override {
        auto t = world->object(self).transform;
        time += dt;
        if (step == 0) {
            if (time < rest || away() > sees)
                return;
            step = 1, time = 0;
        }
        if (step == 1) {
            if (!world->walker())
                return;
            way = unit(flat(world->middle() - t.position)), t.rotation.y = -yawOf(way);
            world->move(self, t.position, t.rotation), world->tint(self, {{1, .2f, .1f}, .5f * std::min(1.f, time / ready), .5f});
            if (time >= ready)
                step = 2, gone = 0, struck = false, sound();
            return;
        }
        const auto wall = world->physics().raycast(t.position, way, std::max(t.scale.x, t.scale.z) / 2 + .5f, 0xffff, self);
        if (wall || gone >= distance) {
            step = 0, time = 0;
            if (wall)
                world->shake(.1f);
            return;
        }
        gone += speed * dt;
        world->move(self, t.position + way * (speed * dt), t.rotation);
        if (!struck && away() < std::max(t.scale.x, t.scale.z) / 2 + .8f)
            struck = true, world->hurt(player, damage, t.position), world->launch(1);
    }
};
Script script({"BullChargeComponent",
               "Looks at the player, and then runs straight ahead until it hits a wall. It cannot turn while it runs",
               {{"sees", 12, .5f, 1000, false, "Meters"},
                {"ready", 1, .05f, 60, false, "Seconds that it aims"},
                {"speed", 10, .1f, 200, false, "Meters per second"},
                {"distance", 14, .5f, 1000, false, "Meters that it runs at the most"},
                {"damage", 30, 0, 100000, false, "Health that it takes"},
                {"rest", 2, 0, 600, false, "Seconds that it stands still after it"}},
               ComponentType::Needs::Still,
               makeBehaviour<Code>});
}
