#include <engine/component.hpp>
#include <engine/math.hpp>
using namespace engine;
namespace {
struct Code : Behaviour {
    float angle, every, move;
    int axis, channel;
    float time = 0, done = 0;
    Vec3 home;
    explicit Code(const Component& c)
        : angle(c.values.at("angle")), every(c.values.at("every")), move(c.values.at("move")), axis(int(c.values.at("axis"))), channel(int(c.values.at("channel"))) {}
    bool on() const { return !channel || world->on(channel); }
    void start() override { home = world->object(self).transform.rotation; }
    void update(float dt) override {
        if (!on() && time <= 0)
            return;
        if ((time += dt) >= every)
            time = 0, done = std::fmod(done + angle, 360.f);
        const float a = (done + angle * ease(time / std::min(move, every))) * pi / 180;
        world->move(self, world->object(self).transform.position, home + Vec3{axis == 0 ? a : 0, axis == 1 ? a : 0, axis == 2 ? a : 0});
    }
    std::vector<float> save() const override { return {time, done}; }
    void load(const std::vector<float>& v) override { time = v.at(0), done = v.at(1); }
};
Script script({"StepRotationComponent",
               "Turns by a part, waits, and turns again: a gear, a sign or a revolving door",
               {{"angle", 90, -360, 360, false, "Degrees of one turn"},
                {"every", 2, .05f, 600, false, "Seconds between two turns"},
                {"move", .4f, .01f, 600, false, "Seconds that a turn takes"},
                {"axis", 1, 0, 2, true, "The axis that it turns around", "X\0Y\0Z\0"},
                {"channel", 0, 0, 64, true, "Only while this channel is on. 0: always"}},
               ComponentType::Needs::Still,
               makeBehaviour<Code>});
}
