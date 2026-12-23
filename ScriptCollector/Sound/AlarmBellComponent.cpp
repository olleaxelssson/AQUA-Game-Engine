#include <engine/component.hpp>
#include <engine/math.hpp>
using namespace engine;
namespace {
struct Code : Behaviour {
    float every, noise;
    int channel;
    float wait = 0;
    explicit Code(const Component& c) : every(c.values.at("every")), noise(c.values.at("noise")), channel(int(c.values.at("channel"))) {}
    void start() override {
        if (world->object(self).sound.file.empty())
            throw std::runtime_error("give the object a Sound");
    }
    void update(float dt) override {
        if (!world->on(channel))
            return void(wait = 0);
        if ((wait -= dt) > 0)
            return;
        wait = every, world->play(self);
        if (noise > 0)
            world->noise(world->position(self), noise);
    }
};
Script script({"AlarmBellComponent",
               "Plays the sound of this object again and again while a channel is on, and calls the enemies that hear it",
               {{"every", 1, .05f, 600, false, "Seconds between two"},
                {"noise", 20, 0, 10000, false, "Meters at which enemies hear it. 0: they do not"},
                {"channel", 1, 1, 64, true, "While this channel is on"}},
               ComponentType::Needs::Nothing,
               makeBehaviour<Code>});
}
