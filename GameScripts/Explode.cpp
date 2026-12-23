#include <engine/component.hpp>
#include <engine/math.hpp>
using namespace engine;
namespace {
struct Code : Behaviour {
    float radius, push, damage, left = -1; // left: seconds that the camera still shakes.
    int channel;
    bool done = false, hit = false;
    explicit Code(const Component& c)
        : radius(c.values.at("radius")), push(c.values.at("push")), damage(c.values.at("damage")), channel(int(c.values.at("channel"))) {}
    void touch(size_t, bool begin) override { hit |= begin && !channel; }
    void update(float dt) override {
        if (left > 0)
            world->shake(.25f * (left -= dt));
        if (done || !(channel ? world->on(channel) : hit))
            return;
        done = true, left = .5f;
        const auto at = world->position(self);
        if (!world->object(self).sound.file.empty())
            world->play(self);
        world->show(self, false);
        for (size_t i = 0; i < world->size(); i++) {
            if (i == self || world->object(i).body != Body::Dynamic || world->hidden().contains(i))
                continue;
            const auto way = world->position(i) - at;
            if (const float part = 1 - length(way) / radius; part > 0)
                world->physics().impulse(i, (unit(way, {0, 1, 0}) + Vec3{0, world->plane() == Plane::Above ? 0 : .5f, 0}) * (push * part * world->object(i).mass));
        }
        if (!world->walker())
            return;
        if (const float part = 1 - length(world->middle() - at) / radius; part > 0) {
            if (world->plane() != Plane::Above)
                world->launch(push * push * part / 40);
            if (world->kept().contains("health"))
                world->keep("health", world->kept("health") - damage * part);
        }
    }
    std::vector<float> save() const override { return {float(done)}; }
    void load(const std::vector<float>& v) override { done = v.at(0) > 0; }
};
Script script({"Explode",
               "Goes away with a bang: throws dynamic objects and hurts the player. Add it to a Breakable with the same channel for a barrel",
               {{"radius", 5, .1f, 1000, false, "Meters that it reaches. Less force farther away"},
                {"push", 10, 0, 200, false, "Meters per second in the middle"},
                {"damage", 50, 0, 100000, false, "Health that it takes in the middle"},
                {"channel", 0, 0, 64, true, "When this channel goes on. 0: when something touches it"}},
               ComponentType::Needs::Nothing,
               makeBehaviour<Code>});
} // namespace
