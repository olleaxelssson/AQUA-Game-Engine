#include <engine/component.hpp>
#include <engine/math.hpp>
using namespace engine;
namespace {
struct Code : Behaviour {
    float volume;
    bool ground = false;
    explicit Code(const Component& c) : volume(c.values.at("volume")) {}
    void start() override {
        if (world->object(self).sound.file.empty())
            throw std::runtime_error("give the object a Sound");
    }
    void update(float) override {
        auto* walker = world->walker();
        if (!walker)
            return;
        const bool now = walker->grounded();
        if (std::exchange(ground, now) && !now && world->held(Act::Jump))
            world->play(self, volume);
    }
};
Script script({"SoundOnJumpComponent",
               "Plays the sound of this object when the player jumps",
               {{"volume", .8f, 0, 1, false, "How loud"}},
               ComponentType::Needs::Nothing,
               makeBehaviour<Code>});
}
