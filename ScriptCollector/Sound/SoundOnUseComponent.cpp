#include <engine/component.hpp>
#include <engine/math.hpp>
using namespace engine;
namespace {
struct Code : Behaviour {
    float reach, again, noise;
    std::string words;
    float wait = 0;
    explicit Code(const Component& c) : reach(c.values.at("reach")), again(c.values.at("again")), noise(c.values.at("noise")), words(c.text) {}
    float away() const { return world->walker() ? length(world->middle() - world->position(self)) : 1e9f; }
    void start() override {
        if (world->object(self).sound.file.empty())
            throw std::runtime_error("give the object a Sound");
    }
    void update(float dt) override {
        wait -= dt;
        const float far = away();
        if (far > reach || !world->use(Act::Use, words.empty() ? "Play" : words, far) || wait > 0)
            return;
        wait = again, world->play(self);
        if (noise > 0)
            world->noise(world->position(self), noise);
    }
};
Script script({.name = "SoundOnUseComponent",
               .help = "The player presses E and the sound of this object plays: a bell, a piano, a horn or an animal",
               .fields = {{"reach", 2, .1f, 100, false, "Meters from the player"},
                          {"again", .2f, 0, 600, false, "Seconds until it can play again"},
                          {"noise", 0, 0, 1000, false, "Meters at which enemies hear it. 0: they do not"}},
               .make = makeBehaviour<Code>,
               .text = true});
}
