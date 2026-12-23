#include <engine/component.hpp>
#include <engine/math.hpp>
using namespace engine;
namespace {
struct Code : Behaviour {
    float step, goal, reach;
    int channel;
    bool locks;
    float now = 0, shown = 0;
    Vec3 home;
    bool sent = false;
    explicit Code(const Component& c)
        : step(c.values.at("step")), goal(c.values.at("goal")), reach(c.values.at("reach")), channel(int(c.values.at("channel"))), locks(c.values.at("locks") > 0) {}
    float away() const { return world->walker() ? length(world->middle() - world->position(self)) : 1e9f; }
    void sound() {
        if (!world->object(self).sound.file.empty())
            world->play(self);
    }
    void tell(bool now) {
        if (channel && now != sent)
            world->send(channel, sent = now);
    }
    void start() override {
        if (world->plane() != Plane::None)
            throw std::runtime_error("it is for 3D levels");
        home = world->object(self).transform.rotation;
    }
    void update(float dt) override {
        if (const float far = away(); far < reach && !(locks && sent) && now == shown && world->use(Act::Use, "Turn", far))
            now += step, sound();
        if (shown == now)
            return tell(std::abs(wrap((now - goal) * pi / 180)) < .02f);
        shown = std::min(now, shown + dt * step / .25f);
        world->move(self, world->object(self).transform.position, home - Vec3{0, shown * pi / 180, 0});
    }
    std::vector<float> save() const override { return {now, shown, float(sent)}; }
    void load(const std::vector<float>& v) override { now = v.at(0); shown = v.at(1); tell(v.at(2) > 0); }
};
Script script({"TurnToSolveComponent",
               "The player turns it with E. A channel is on while it has the right turn: statues, mirrors and pipes",
               {{"step", 45, 1, 180, false, "Degrees of one turn"},
                {"goal", 90, -360, 360, false, "Degrees from its turn at the start that are right"},
                {"reach", 2, .1f, 100, false, "Meters from the player"},
                {"locks", 0, 0, 1, true, "It cannot turn any more when it is right"},
                {"channel", 1, 0, 64, true, "On while it is right"}},
               ComponentType::Needs::Still,
               makeBehaviour<Code>});
}
