#include <engine/component.hpp>
#include <engine/math.hpp>
using namespace engine;
namespace {
struct Code : Behaviour {
    float size, dark, wind, amount;
    int channel;
    Particles moved;
    Emitter smoke = make();
    explicit Code(const Component& c)
        : size(c.values.at("size")), dark(c.values.at("dark")), wind(c.values.at("wind")), amount(c.values.at("amount")), channel(int(c.values.at("channel"))) {}
    Emitter make() const {
        Component c{"Particles"};
        for (auto& f : findComponent("Particles")->fields)
            c.values[f.name] = f.value;
        for (auto& [name, value] : std::map<std::string, float>{{"rate", amount}, {"life", 5}, {"speed", 1.2f}, {"cone", 10}, {"radius", size * .2f}, {"gravity", -.1f}, {"drag", .15f}, {"size", size}, {"grow", 5}, {"turn", 25}, {"vary", .4f}, {"red", 1 - dark * .9f}, {"green", 1 - dark * .9f}, {"blue", 1 - dark * .88f}, {"opacity", .45f}, {"end_red", 1 - dark * .6f}, {"end_green", 1 - dark * .6f}, {"end_blue", 1 - dark * .6f}})
            c.values[name] = value;
        return Emitter(c, unsigned(std::random_device{}()));
    }
    bool on() const { return !channel || world->on(channel); }
    void update(float dt) override { smoke.step(dt, world->pose(self), on()); }
    const Particles* particles() override {
        moved = smoke.particles();
        const auto from = world->position(self);
        for (auto& p : moved.all)
            p.position.x += wind * std::max(0.f, p.position.y - from.y) * .5f;
        return &moved;
    }
};
Script script({"ChimneySmokeComponent",
               "Smoke that goes up slowly, gets larger and goes with the wind: a chimney, a pipe or a wreck",
               {{"size", .5f, .05f, 50, false, "Meters across at the start"},
                {"dark", .5f, 0, 1, false, "0: white. 1: black"},
                {"wind", .5f, -20, 20, false, "Meters per second along x"},
                {"amount", 12, 0, 500, false, "New ones each second"},
                {"channel", 0, 0, 64, true, "Only while this channel is on. 0: always"}},
               ComponentType::Needs::Nothing,
               makeBehaviour<Code>});
}
