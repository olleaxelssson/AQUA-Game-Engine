#include <engine/component.hpp>
#include <engine/math.hpp>
using namespace engine;
namespace {
struct Code : Behaviour {
    float reach, speed, back;
    float gone = -1;
    bool scared = false;
    Vec3 way;
    Transform home;
    std::minstd_rand random{std::random_device{}()};
    explicit Code(const Component& c) : reach(c.values.at("reach")), speed(c.values.at("speed")), back(c.values.at("back")) {}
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
        home = world->object(self).transform;
    }
    void hear(Vec3, float) override { scared = true; }
    void update(float dt) override {
        auto t = world->object(self).transform;
        if (gone < 0) {
            const bool flies = std::exchange(scared, false) || away() < reach;
            if (!flies) {
                const auto left = home.position - t.position;
                if (const float far = length(left); far > .01f)
                    world->move(self, t.position + left * std::min(1.f, speed * dt / far), far > .5f ? Vec3{0, -yawOf(left), 0} : home.rotation);
                return;
            }
            gone = 0, sound();
            way = unit((world->walker() ? unit(flat(t.position - world->middle())) : Vec3{0, 0, 1}) + Vec3{any(-.4f, .4f), .8f, any(-.4f, .4f)});
        }
        gone += dt, scared = false;
        if (gone < 4)
            world->move(self, t.position + way * (speed * std::min(1.f, gone * 2) * dt), {0, -yawOf(way), std::sin(gone * 30) * .3f});
        if (gone > back + 4)
            gone = -1;
    }
};
Script script({"BirdFlyAwayComponent",
               "Sits on its place, flies away when the player comes near or a noise is heard, and comes back later",
               {{"reach", 4, .1f, 1000, false, "Meters"},
                {"speed", 7, .1f, 200, false, "Meters per second"},
                {"back", 8, 0, 3600, false, "Seconds until it comes back"}},
               ComponentType::Needs::Still,
               makeBehaviour<Code>});
}
