#include <engine/component.hpp>
#include <engine/math.hpp>
using namespace engine;
namespace {
struct Code : Behaviour {
    float loud, again;
    int whose;
    float wait = 0;
    explicit Code(const Component& c) : loud(c.values.at("loud")), again(c.values.at("again")), whose(int(c.values.at("whose"))) {}
    void start() override {
        if (world->object(self).sound.file.empty())
            throw std::runtime_error("give the object a Sound");
    }
    void hurt(size_t who, float amount, Vec3) override {
        if (who != (whose ? player : self) || amount <= 0 || wait > 0)
            return;
        wait = again, world->play(self, std::clamp(amount / loud, .25f, 1.f));
    }
    void update(float dt) override { wait -= dt; }
};
Script script({"SoundWhenHurtComponent",
               "Plays the sound of this object when it is hurt, or when the player is. A larger hit is louder",
               {{"whose", 0, 0, 1, true, "Who is hurt", "This object\0Player\0"},
                {"loud", 25, .1f, 1000000, false, "The damage for the full volume"},
                {"again", .15f, 0, 60, false, "Seconds until it can play again"}},
               ComponentType::Needs::Nothing,
               makeBehaviour<Code>});
}
