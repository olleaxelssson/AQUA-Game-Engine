#include <engine/component.hpp>
#include <engine/math.hpp>
using namespace engine;
namespace {
struct Code : Behaviour {
    int kind;
    std::string name;
    float last = 0;
    explicit Code(const Component& c) : kind(int(c.values.at("kind"))), name(c.text) {}
    void start() override {
        if (world->object(self).sound.file.empty())
            throw std::runtime_error("give the object a Sound");
        if (name.empty())
            throw std::runtime_error("write the name of the number");
        last = world->kept(name);
    }
    void update(float) override {
        const float now = world->kept(name), before = std::exchange(last, now);
        if ((now > before && kind != 1) || (now < before && kind != 0))
            world->play(self);
    }
};
Script script({.name = "NumberSoundComponent",
               .help = "Plays the sound of this object when a kept number gets higher, or lower: coins, points or a loss. Text: the name of the number",
               .fields = {{"kind", 0, 0, 2, true, "When it plays", "Higher\0Lower\0Both\0"}},
               .make = makeBehaviour<Code>,
               .text = true});
}
