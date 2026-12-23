#include <engine/component.hpp>
#include <engine/math.hpp>
using namespace engine;
namespace {
struct Code : Behaviour {
    float least, most, speed;
    int channel;
    float wait = 0, left = 0;
    std::minstd_rand random{std::random_device{}()};
    Emitter sparks = make();
    explicit Code(const Component& c) : least(c.values.at("least")), most(c.values.at("most")), speed(c.values.at("speed")), channel(int(c.values.at("channel"))) {}
    Emitter make() const {
        Component c{"Particles"};
        for (auto& f : findComponent("Particles")->fields)
            c.values[f.name] = f.value;
        for (auto& [name, value] : std::map<std::string, float>{{"rate", 350}, {"life", .7f}, {"speed", speed}, {"cone", 70}, {"gravity", 9.81f}, {"size", .04f}, {"grow", .3f}, {"stretch", .03f}, {"vary", .6f}, {"red", 1}, {"green", .8f}, {"blue", .4f}, {"end_red", 1}, {"end_green", .3f}, {"end_blue", .05f}, {"opacity", 1}, {"glow", 6}})
            c.values[name] = value;
        return Emitter(c, unsigned(std::random_device{}()));
    }
    float any(float low, float high) {
        return low + (high - low) * float(random() % 10001) / 10000;
    }
    bool on() const { return !channel || world->on(channel); }
    void sound() {
        if (!world->object(self).sound.file.empty())
            world->play(self);
    }
    void update(float dt) override {
        if ((wait -= dt) <= 0 && on())
            wait = any(std::min(least, most), std::max(least, most)), left = .06f, sound();
        sparks.step(dt, world->pose(self), left > 0);
        left -= dt;
    }
    const Particles* particles() override { return &sparks.particles(); }
};
Script script({"SparkShowerComponent",
               "Sparks fly out in short bursts and fall down: a broken wire, a grinder or a robot",
               {{"least", .2f, .02f, 600, false, "Seconds between two bursts, at the least"},
                {"most", 1.5f, .02f, 600, false, "Seconds between two bursts, at the most"},
                {"speed", 4, .1f, 100, false, "Meters per second"},
                {"channel", 0, 0, 64, true, "Only while this channel is on. 0: always"}},
               ComponentType::Needs::Nothing,
               makeBehaviour<Code>});
}
