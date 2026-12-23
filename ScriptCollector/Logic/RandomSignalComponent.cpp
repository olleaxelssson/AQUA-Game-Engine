#include <engine/component.hpp>
#include <engine/math.hpp>
using namespace engine;
namespace {
struct Code : Behaviour {
    float least, most, seconds;
    int channel;
    float time = 0;
    std::minstd_rand random{std::random_device{}()};
    bool sent = false;
    explicit Code(const Component& c) : least(c.values.at("least")), most(c.values.at("most")), seconds(c.values.at("seconds")), channel(int(c.values.at("channel"))) {}
    float any(float low, float high) {
        return low + (high - low) * float(random() % 10001) / 10000;
    }
    void tell(bool now) {
        if (channel && now != sent)
            world->send(channel, sent = now);
    }
    void start() override { time = any(std::min(least, most), std::max(least, most)); }
    void update(float dt) override {
        if ((time -= dt) > 0)
            return;
        tell(!sent);
        time = sent ? seconds : any(std::min(least, most), std::max(least, most));
    }
    std::vector<float> save() const override { return {time, float(sent)}; }
    void load(const std::vector<float>& v) override { time = v.at(0); tell(v.at(1) > 0); }
};
Script script({"RandomSignalComponent",
               "Goes on by chance now and then: a broken lamp, a ghost or a machine",
               {{"least", 1, .02f, 3600, false, "Seconds until it goes on, at the least"},
                {"most", 6, .02f, 3600, false, "Seconds until it goes on, at the most"},
                {"seconds", .5f, .02f, 3600, false, "How long it is on"},
                {"channel", 1, 0, 64, true, "On now and then"}},
               ComponentType::Needs::Nothing,
               makeBehaviour<Code>});
}
