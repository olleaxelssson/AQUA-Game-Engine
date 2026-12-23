#include <engine/component.hpp>
#include <engine/math.hpp>
using namespace engine;
namespace {
struct Code : Behaviour {
    float seconds, reach;
    int channel;
    bool lit;
    float left = 0;
    bool burns = false;
    bool sent = false;
    Emitter fire = make();
    explicit Code(const Component& c) : seconds(c.values.at("seconds")), reach(c.values.at("reach")), channel(int(c.values.at("channel"))), lit(c.values.at("lit") > 0) {}
    Emitter make() const {
        Component c{"Particles"};
        for (auto& f : findComponent("Particles")->fields)
            c.values[f.name] = f.value;
        for (auto& [name, value] : std::map<std::string, float>{{"rate", 40}, {"life", .6f}, {"speed", 1.4f}, {"cone", 12}, {"radius", .06f}, {"size", .22f}, {"grow", .3f}, {"gravity", -1}, {"vary", .4f}, {"red", 1}, {"green", .7f}, {"blue", .25f}, {"opacity", .8f}, {"end_red", 1}, {"end_green", .15f}, {"end_blue", .02f}, {"glow", 2.5f}})
            c.values[name] = value;
        return Emitter(c, unsigned(std::random_device{}()));
    }
    float away() const { return world->walker() ? length(world->middle() - world->position(self)) : 1e9f; }
    void sound() {
        if (!world->object(self).sound.file.empty())
            world->play(self);
    }
    void tell(bool now) {
        if (channel && now != sent)
            world->send(channel, sent = now);
    }
    void start() override { burns = lit, left = seconds; }
    void update(float dt) override {
        if (const float far = away(); !burns && far < reach && world->use(Act::Use, "Light", far))
            burns = true, left = seconds, sound();
        if (burns && seconds > 0 && (left -= dt) <= 0)
            burns = false;
        tell(burns);
        auto m = world->pose(self);
        const float up = world->object(self).transform.scale.y / 2;
        const auto top = unit(Vec3{m.m[4], m.m[5], m.m[6]}, {0, 1, 0}) * up;
        m.m[12] += top.x, m.m[13] += top.y, m.m[14] += top.z;
        fire.step(dt, m, burns);
    }
    const Particles* particles() override { return &fire.particles(); }
    std::vector<float> save() const override { return {left, float(burns), float(sent)}; }
    void load(const std::vector<float>& v) override { left = v.at(0); burns = v.at(1) > 0; tell(v.at(2) > 0); }
};
Script script({"LightableTorchComponent",
               "The player lights it with E. While it burns a channel is on: light all torches for a door",
               {{"seconds", 0, 0, 3600, false, "How long it burns. 0: for good"},
                {"lit", 0, 0, 1, true, "It burns from the start"},
                {"reach", 2, .1f, 100, false, "Meters from the player"},
                {"channel", 1, 0, 64, true, "On while it burns"}},
               ComponentType::Needs::Nothing,
               makeBehaviour<Code>});
}
