#include <engine/component.hpp>
#include <engine/math.hpp>
using namespace engine;
namespace {
struct Code : Behaviour {
    float height, cone, amount;
    int channel;
    Emitter water = make();
    explicit Code(const Component& c) : height(c.values.at("height")), cone(c.values.at("cone")), amount(c.values.at("amount")), channel(int(c.values.at("channel"))) {}
    Emitter make() const {
        Component c{"Particles"};
        for (auto& f : findComponent("Particles")->fields)
            c.values[f.name] = f.value;
        for (auto& [name, value] : std::map<std::string, float>{{"rate", amount}, {"life", 2 * std::sqrt(2 * height / 9.81f)}, {"speed", std::sqrt(2 * 9.81f * height)}, {"cone", cone}, {"gravity", 9.81f}, {"size", .09f}, {"grow", 1.6f}, {"stretch", .03f}, {"vary", .12f}, {"red", .75f}, {"green", .88f}, {"blue", 1}, {"opacity", .6f}, {"end_red", 1}, {"end_green", 1}, {"end_blue", 1}, {"end_opacity", .2f}, {"most", 3000}})
            c.values[name] = value;
        return Emitter(c, unsigned(std::random_device{}()));
    }
    bool on() const { return !channel || world->on(channel); }
    void update(float dt) override { water.step(dt, world->pose(self), on()); }
    const Particles* particles() override { return &water.particles(); }
};
Script script({"WaterFountainComponent",
               "Water that jumps up and falls down again",
               {{"height", 2.5f, .1f, 200, false, "Meters"},
                {"cone", 8, 0, 90, false, "Degrees that it spreads"},
                {"amount", 160, 0, 2000, false, "Drops each second"},
                {"channel", 0, 0, 64, true, "Only while this channel is on. 0: always"}},
               ComponentType::Needs::Nothing,
               makeBehaviour<Code>});
}
