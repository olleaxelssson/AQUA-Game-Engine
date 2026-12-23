#include <engine/component.hpp>
#include <engine/math.hpp>
using namespace engine;
namespace {
struct Code : Behaviour {
    float size, height, amount;
    int channel;
    Emitter fire = make();
    explicit Code(const Component& c) : size(c.values.at("size")), height(c.values.at("height")), amount(c.values.at("amount")), channel(int(c.values.at("channel"))) {}
    Emitter make() const {
        Component c{"Particles"};
        for (auto& f : findComponent("Particles")->fields)
            c.values[f.name] = f.value;
        for (auto& [name, value] : std::map<std::string, float>{{"rate", 45 * amount}, {"life", .8f}, {"speed", height * 1.5f}, {"cone", 12}, {"radius", size * .35f}, {"gravity", -1}, {"drag", .6f}, {"size", size}, {"grow", .25f}, {"turn", 60}, {"vary", .4f}, {"red", 1}, {"green", .7f}, {"blue", .25f}, {"opacity", .7f}, {"end_red", 1}, {"end_green", .15f}, {"end_blue", .02f}, {"glow", 2.2f}})
            c.values[name] = value;
        return Emitter(c, unsigned(std::random_device{}()));
    }
    bool on() const { return !channel || world->on(channel); }
    void update(float dt) override { fire.step(dt, world->pose(self), on()); }
    const Particles* particles() override { return &fire.particles(); }
};
Script script({"FireEffectComponent",
               "Flames with glowing sparks: a campfire, a torch or a burning house",
               {{"size", .5f, .05f, 20, false, "Meters across"},
                {"height", 1.5f, .1f, 100, false, "Meters of the flames"},
                {"amount", 1, 0, 10, false, "Times as many flames"},
                {"channel", 0, 0, 64, true, "Only while this channel is on. 0: always"}},
               ComponentType::Needs::Nothing,
               makeBehaviour<Code>});
}
