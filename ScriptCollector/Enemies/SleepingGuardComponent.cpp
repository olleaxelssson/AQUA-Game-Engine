#include <engine/component.hpp>
#include <engine/math.hpp>
using namespace engine;
namespace {
struct Code : Behaviour {
    float reach, again;
    int awake;
    float quiet = 0, time = 0;
    bool wakes = false;
    bool sent = false;
    explicit Code(const Component& c) : reach(c.values.at("reach")), again(c.values.at("again")), awake(int(c.values.at("awake"))) {}
    float away() const { return world->walker() ? length(world->middle() - world->position(self)) : 1e9f; }
    void sound() {
        if (!world->object(self).sound.file.empty())
            world->play(self);
    }
    void tell(bool now) {
        if (awake && now != sent)
            world->send(awake, sent = now);
    }
    void hear(Vec3, float) override { wakes = true, quiet = 0; }
    void hurt(size_t who, float amount, Vec3) override {
        if (who == self && amount > 0)
            wakes = true, quiet = 0;
    }
    void update(float dt) override {
        time += dt, quiet += dt;
        if (away() < reach) {
            if (!wakes)
                sound();
            wakes = true, quiet = 0;
        }
        if (wakes && again > 0 && quiet > again)
            wakes = false;
        tell(wakes);
        if (wakes || world->hidden().contains(self))
            return;
        world->pace(self, 0);
        world->label(world->position(self) + Vec3{0, world->object(self).transform.scale.y / 2 + .4f + .15f * std::sin(time * 2), 0}, std::string(1 + size_t(time) % 3, 'z'), {.7f, .8f, 1}, 26);
    }
    std::vector<float> save() const override { return {quiet, float(wakes), float(sent)}; }
    void load(const std::vector<float>& v) override { quiet = v.at(0); wakes = v.at(1) > 0; tell(v.at(2) > 0); }
};
Script script({"SleepingGuardComponent",
               "Sleeps until it hears a noise, is hurt, or the player comes very near. Until then its other scripts stand still",
               {{"reach", 1.5f, 0, 1000, false, "Meters. A player who is this near wakes it"},
                {"again", 0, 0, 3600, false, "Seconds of quiet until it sleeps again. 0: never"},
                {"awake", 0, 0, 64, true, "On while it is awake. 0: none"}},
               ComponentType::Needs::Nothing,
               makeBehaviour<Code>});
}
