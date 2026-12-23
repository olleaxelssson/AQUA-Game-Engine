#include <engine/component.hpp>
#include <engine/math.hpp>
using namespace engine;
namespace {
struct Code : Behaviour {
    float least, most, seconds, strength;
    int channel;
    float wait = 0, left = 0;
    std::minstd_rand random{std::random_device{}()};
    bool sent = false;
    explicit Code(const Component& c)
        : least(c.values.at("least")), most(c.values.at("most")), seconds(c.values.at("seconds")), strength(c.values.at("strength")), channel(int(c.values.at("channel"))) {}
    float any(float low, float high) {
        return low + (high - low) * float(random() % 10001) / 10000;
    }
    void sound() {
        if (!world->object(self).sound.file.empty())
            world->play(self);
    }
    void tell(bool now) {
        if (channel && now != sent)
            world->send(channel, sent = now);
    }
    void start() override { wait = any(std::min(least, most), std::max(least, most)); }
    void update(float dt) override {
        if (left > 0) {
            const float part = std::sin(left / seconds * pi);
            world->shake(strength * part), world->rumble(part, 0);
            left -= dt;
        } else if ((wait -= dt) <= 0)
            left = seconds, wait = any(std::min(least, most), std::max(least, most)), sound();
        tell(left > 0);
    }
    std::vector<float> save() const override { return {wait, left, float(sent)}; }
    void load(const std::vector<float>& v) override { wait = v.at(0); left = v.at(1); tell(v.at(2) > 0); }
};
Script script({"RandomQuakesComponent",
               "An earthquake now and then: a volcano, a mine or a war far away",
               {{"least", 15, .1f, 3600, false, "Seconds between two, at the least"},
                {"most", 40, .1f, 3600, false, "Seconds between two, at the most"},
                {"seconds", 3, .1f, 600, false, "How long one goes on"},
                {"strength", .08f, 0, 5, false, "Meters"},
                {"channel", 0, 0, 64, true, "On during a quake, for lamps, dust and stones. 0: none"}},
               ComponentType::Needs::Nothing,
               makeBehaviour<Code>});
}
