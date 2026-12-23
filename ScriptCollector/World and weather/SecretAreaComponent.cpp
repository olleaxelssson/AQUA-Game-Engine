#include <engine/component.hpp>
#include <engine/math.hpp>
using namespace engine;
namespace {
struct Code : Behaviour {
    float reach, seconds;
    int channel;
    std::string words;
    float left = 0;
    bool found = false;
    bool sent = false;
    explicit Code(const Component& c) : reach(c.values.at("reach")), seconds(c.values.at("seconds")), channel(int(c.values.at("channel"))), words(c.text) {}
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
        if (left > 0)
            left -= dt, world->hint(words.empty() ? "You found a secret" : words, 0);
        if (found || away() > reach)
            return;
        found = true, left = seconds, sound(), tell(true);
        world->keep("secrets", world->kept("secrets") + 1);
    }
    std::vector<float> save() const override { return {float(found), float(sent)}; }
    void load(const std::vector<float>& v) override { found = v.at(0) > 0; tell(v.at(1) > 0); }
};
Script script({.name = "SecretAreaComponent",
               .help = "The first time that the player comes near, it says so and counts. {secrets} has the number. Text: the words",
               .fields = {{"reach", 2.5f, .1f, 1000, false, "Meters"},
                          {"seconds", 3, .1f, 60, false, "How long the words show"},
                          {"channel", 0, 0, 64, true, "On after that. 0: none"}},
               .make = makeBehaviour<Code>,
               .text = true});
}
