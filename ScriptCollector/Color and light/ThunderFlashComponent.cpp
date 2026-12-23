#include <engine/component.hpp>
#include <engine/math.hpp>
using namespace engine;
namespace {
struct Code : Behaviour {
    float least, most, bright, later;
    int channel;
    float wait = 0, left = 0, thunder = -1;
    std::minstd_rand random{std::random_device{}()};
    explicit Code(const Component& c)
        : least(c.values.at("least")), most(c.values.at("most")), bright(c.values.at("bright")), later(c.values.at("later")), channel(int(c.values.at("channel"))) {}
    float any(float low, float high) {
        return low + (high - low) * float(random() % 10001) / 10000;
    }
    bool on() const { return !channel || world->on(channel); }
    void sound() {
        if (!world->object(self).sound.file.empty())
            world->play(self);
    }
    void start() override { wait = any(std::min(least, most), std::max(least, most)); }
    void update(float dt) override {
        if (on() && (wait -= dt) <= 0)
            wait = any(std::min(least, most), std::max(least, most)), left = .5f, thunder = later;
        if (left > 0) {
            left -= dt;
            const float now = left > .35f || (left > .1f && left < .25f) ? 1.f : .25f;
            world->mood(mix(1.f, bright, now * std::min(1.f, left * 8 + .1f)), 0);
        }
        if (thunder >= 0 && (thunder -= dt) < 0)
            sound();
    }
};
Script script({"ThunderFlashComponent",
               "The whole picture gets bright for a moment, now and then, as in a thunderstorm. A sound of this object comes a little later",
               {{"least", 4, .1f, 3600, false, "Seconds between two, at the least"},
                {"most", 15, .1f, 3600, false, "Seconds between two, at the most"},
                {"bright", 3, 1, 50, false, "Times the brightness"},
                {"later", 1.5f, 0, 60, false, "Seconds until the sound"},
                {"channel", 0, 0, 64, true, "Only while this channel is on. 0: always"}},
               ComponentType::Needs::Nothing,
               makeBehaviour<Code>});
}
