#include <engine/component.hpp>
#include <engine/math.hpp>
using namespace engine;
namespace {
struct Code : Behaviour {
    int key, times, channel, needs;
    float reach;
    bool was = true, done = false;
    std::string words;
    explicit Code(const Component& c)
        : key(int(c.values.at("key"))), times(int(c.values.at("times"))), channel(int(c.values.at("channel"))), needs(int(c.values.at("needs"))), reach(c.values.at("reach")), words(c.text) {}
    void start() override {
        if (words.empty())
            throw std::runtime_error("write what the key does");
    }
    void update(float) override {
        const bool down = key ? world->held(Act(key - 1)) : length(world->way()) > 0, press = !std::exchange(was, down) && down;
        if (done || !world->walker() || (needs && !world->on(needs)) || (reach > 0 && length(world->position(self) - world->middle()) > reach))
            return;
        if (press && --times <= 0) {
            done = true;
            if (channel)
                world->send(channel, true);
            return;
        }
        key ? world->hint(Act(key - 1), words, .5f) : world->hint(words, .5f);
    }
    std::vector<float> save() const override { return {float(done)}; }
    void inspect(Values& v) override { v("done", done); }
    void load(const std::vector<float>& v) override {
        if (v.at(0) > 0 && !std::exchange(done, true) && channel)
            world->send(channel, true);
    }
};
Script script({.name = "TutorialPromptComponent",
               .help = "Shows a key and the words in the text until the player has pressed it",
               .fields = {{"key", 0, 0, int(Act::Count), true, "The key", "Walk\0Use\0Attack\0Jump\0Dash\0Reload\0Aim\0Crouch\0"},
                          {"times", 1, 1, 1000, true, "How often the player must press it"},
                          {"reach", 0, 0, 10000, false, "Only near this object, in meters. 0: everywhere"},
                          {"needs", 0, 0, 64, true, "Only while this channel is on, such as that of the step before. 0: at once"},
                          {"channel", 0, 0, 64, true, "On when it is done. 0: none"}},
               .make = makeBehaviour<Code>,
               .text = true});
}
