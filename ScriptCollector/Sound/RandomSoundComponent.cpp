#include <engine/component.hpp>
#include <engine/math.hpp>
using namespace engine;
namespace {
struct Code : Behaviour {
    float least, most, quiet;
    int channel;
    float wait = 0;
    std::minstd_rand random{std::random_device{}()};
    explicit Code(const Component& c) : least(c.values.at("least")), most(c.values.at("most")), quiet(c.values.at("quiet")), channel(int(c.values.at("channel"))) {}
    float any(float low, float high) {
        return low + (high - low) * float(random() % 10001) / 10000;
    }
    bool on() const { return !channel || world->on(channel); }
    void start() override {
        if (world->object(self).sound.file.empty())
            throw std::runtime_error("give the object a Sound");
        wait = any(0, std::max(least, most));
    }
    void update(float dt) override {
        if (!on() || (wait -= dt) > 0)
            return;
        wait = any(std::min(least, most), std::max(least, most));
        world->play(self, any(quiet, 1));
    }
};
Script script({"RandomSoundComponent",
               "Plays the sound of this object now and then: birds, drops, dogs or a creaking house. The start of the sound is Script",
               {{"least", 3, .05f, 3600, false, "Seconds between two, at the least"},
                {"most", 10, .05f, 3600, false, "Seconds between two, at the most"},
                {"quiet", .5f, 0, 1, false, "The lowest volume. The highest is 1"},
                {"channel", 0, 0, 64, true, "Only while this channel is on. 0: always"}},
               ComponentType::Needs::Nothing,
               makeBehaviour<Code>});
}
