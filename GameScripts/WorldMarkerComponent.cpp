#include <engine/component.hpp>
#include <engine/math.hpp>
using namespace engine;
namespace {
struct Code : Behaviour {
    std::string words;
    float reach, over;
    bool meters;
    int channel;
    explicit Code(const Component& c) : words(c.text), reach(c.values.at("reach")), over(c.values.at("over")), meters(c.values.at("meters") > 0), channel(int(c.values.at("channel"))) {}
    void update(float) override {
        if (!world->walker() || world->hidden().contains(self) || (channel && !world->on(channel)))
            return;
        const auto at = world->position(self);
        const float far = length(at - world->middle());
        if (far > reach || far < 2)
            return;
        world->label(at + Vec3{0, over, 0}, words + (meters ? (words.empty() ? "" : "  ") + std::to_string(int(far)) + " m" : ""), {1, .95f, .7f}, 20);
    }
};
Script script({.name = "WorldMarkerComponent",
               .help = "Words over this object, that the player sees through walls: goals, shops and friends. Text: the words",
               .fields = {{"reach", 100, 1, 100000, false, "Meters. Farther away it does not show"},
                          {"over", 1.5f, -100, 100, false, "Meters above the object"},
                          {"meters", 1, 0, 1, true, "Also show how far it is"},
                          {"channel", 0, 0, 64, true, "Only while this channel is on. 0: always"}},
               .make = makeBehaviour<Code>,
               .text = true});
}
