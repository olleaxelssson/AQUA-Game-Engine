#include <engine/component.hpp>
#include <engine/math.hpp>
using namespace engine;
namespace {
struct Code : Behaviour {
    float seconds, radius, damage;
    int channel;
    float left = -1;
    bool was = false;
    explicit Code(const Component& c)
        : seconds(c.values.at("seconds")), radius(c.values.at("radius")), damage(c.values.at("damage")), channel(int(c.values.at("channel"))) {}
    float away() const { return world->walker() ? length(world->middle() - world->position(self)) : 1e9f; }
    void sound() {
        if (!world->object(self).sound.file.empty())
            world->play(self);
    }
    bool went() {
        const bool now = world->on(channel);
        return now != std::exchange(was, now) && now;
    }
    void update(float dt) override {
        if (went() && left < 0 && !world->hidden().contains(self))
            left = seconds;
        if (left < 0)
            return;
        left -= dt;
        const auto at = world->position(self);
        if (left > 0) {
            if (std::fmod(left * left, .5f) < .2f || left < .3f)
                world->tint(self, {{1, .15f, .1f}, .8f, 2});
            return world->label(at + Vec3{0, world->object(self).transform.scale.y, 0}, std::to_string(int(std::ceil(left))), {1, .4f, .3f}, 32);
        }
        left = -1, sound(), world->show(self, false);
        for (auto& [i, far] : world->around(at, radius)) {
            world->hurt(i, damage * (1 - far / radius), at);
            if (auto& o = world->object(i); o.body == Body::Dynamic)
                world->physics().impulse(i, (unit(world->position(i) - at) + Vec3{0, .6f, 0}) * (o.mass * 8 * (1 - far / radius)));
        }
        if (const float far = away(); far < radius)
            world->hurt(player, damage * (1 - far / radius), at), world->shake(.3f * (1 - far / radius));
    }
    std::vector<float> save() const override { return {left, float(was)}; }
    void load(const std::vector<float>& v) override { left = v.at(0), was = v.at(1) > 0; }
};
Script script({"SelfDestructComponent",
               "Counts down when a channel goes on, blinks faster and faster, and bursts: a mine, a robot or a base",
               {{"seconds", 3, .1f, 3600, false, "Until it bursts"},
                {"radius", 5, .1f, 1000, false, "Meters"},
                {"damage", 60, 0, 100000, false, "Health that it takes in the middle"},
                {"channel", 1, 1, 64, true, "When this channel goes on"}},
               ComponentType::Needs::Nothing,
               makeBehaviour<Code>});
}
