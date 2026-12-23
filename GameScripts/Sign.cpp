#include <engine/component.hpp>
#include <engine/math.hpp>
using namespace engine;
namespace {
struct Code : Behaviour {
    float reach;
    std::string words;
    explicit Code(const Component& c) : reach(c.values.at("reach")), words(c.text) {}
    void update(float) override {
        if (!world->walker() || words.empty() || world->hidden().contains(self))
            return;
        if (const float far = length(world->position(self) - world->middle()); far < reach)
            world->hint(words, far);
    }
};
Script script({.name = "Sign",
               .help = "Shows words at the bottom of the picture while the player is near. Text: one line with the words",
               .fields = {{"reach", 3, .1f, 1000, false, "Meters from the player"}},
               .make = makeBehaviour<Code>,
               .text = true});
} // namespace
