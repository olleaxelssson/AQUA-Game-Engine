#include <engine/component.hpp>
#include <engine/math.hpp>
using namespace engine;
namespace {
struct Code : Behaviour {
    float seconds, reach;
    int channel;
    bool stays;
    std::string words;
    float part = 0, wait = 0;
    bool sent = false;
    explicit Code(const Component& c)
        : seconds(c.values.at("seconds")), reach(c.values.at("reach")), channel(int(c.values.at("channel"))), stays(c.values.at("stays") > 0), words(c.text) {}
    float away() const { return world->walker() ? length(world->middle() - world->position(self)) : 1e9f; }
    void sound() {
        if (!world->object(self).sound.file.empty())
            world->play(self);
    }
    void tell(bool now) {
        if (channel && now != sent)
            world->send(channel, sent = now);
    }
    void update(float dt) override {
        if (sent && (stays || (wait -= dt) > 0))
            return;
        tell(false);
        const float far = away();
        if (far > reach || world->hidden().contains(self))
            return void(part = 0);
        world->hint(Act::Use, words.empty() ? "Hold" : words, far);
        part = world->held(Act::Use) ? part + dt / seconds : std::max(0.f, part - dt * 2);
        if (part > 0)
            world->bar(world->position(self) + Vec3{0, world->object(self).transform.scale.y / 2 + .4f, 0}, part, {.5f, .8f, 1});
        if (part >= 1)
            part = 0, wait = 1, tell(true), sound();
    }
    std::vector<float> save() const override { return {float(sent)}; }
    void load(const std::vector<float>& v) override { tell(v.at(0) > 0); }
};
Script script({.name = "HoldToActivateComponent",
               .help = "The player holds E near it until a bar is full: a machine, a lock or a friend who needs help",
               .fields = {{"seconds", 2, .05f, 600, false, "How long"},
                          {"reach", 2, .1f, 100, false, "Meters from the player"},
                          {"stays", 1, 0, 1, true, "It stays on. Else it can be done again after 1 second"},
                          {"channel", 1, 0, 64, true, "On when the bar is full"}},
               .make = makeBehaviour<Code>,
               .text = true});
}
