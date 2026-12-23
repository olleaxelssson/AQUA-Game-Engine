#include <engine/component.hpp>
#include <engine/math.hpp>
using namespace engine;
namespace {
struct Code : Behaviour {
    float seconds, now = -1;
    int channel;
    bool other;
    explicit Code(const Component& c) : seconds(c.values.at("seconds")), channel(int(c.values.at("channel"))), other(c.values.at("other") > 0) {}
    void start() override {
        if (auto& s = world->object(self).sound; s.file.empty() || !s.loop)
            throw std::runtime_error("give the object a Sound with Loop");
    }
    void update(float dt) override {
        const float to = !channel || world->on(channel) != other ? 1.f : 0.f, before = now;
        if (now < 0) {
            world->play(self, 1);
            now = to;
        } else
            now += std::clamp(to - now, -dt / seconds, dt / seconds);
        if (now != before)
            world->loudness(self, now);
    }
};
Script script({"MusicManagerComponent",
               "Music that comes and goes softly with a channel, such as that of an EnemyAIComponent. Put the calm and the wild music on two objects",
               {{"channel", 0, 0, 64, true, "Plays while it is on. 0: always"},
                {"other", 0, 0, 1, true, "The other way: plays while the channel is off"},
                {"seconds", 2, .05f, 60, false, "To fade in and out"}},
               ComponentType::Needs::Nothing,
               makeBehaviour<Code>});
}
