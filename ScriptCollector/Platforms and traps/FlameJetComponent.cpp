#include <engine/component.hpp>
#include <engine/math.hpp>
using namespace engine;
namespace {
struct Code : Behaviour {
    float length, burns, rests, later, damage;
    int channel;
    float time = 0, wait = 0;
    Emitter fire = make();
    explicit Code(const Component& c)
        : length(c.values.at("length")), burns(c.values.at("burns")), rests(c.values.at("rests")), later(c.values.at("later")), damage(c.values.at("damage")), channel(int(c.values.at("channel"))) {}
    Emitter make() const {
        Component c{"Particles"};
        for (auto& f : findComponent("Particles")->fields)
            c.values[f.name] = f.value;
        for (auto& [name, value] : std::map<std::string, float>{{"rate", 140}, {"life", .5f}, {"speed", length * 2.1f}, {"cone", 6}, {"size", .3f}, {"grow", 2.5f}, {"drag", .3f}, {"vary", .3f}, {"red", 1}, {"green", .75f}, {"blue", .3f}, {"end_red", 1}, {"end_green", .2f}, {"end_blue", .05f}, {"opacity", .8f}, {"glow", 2.5f}})
            c.values[name] = value;
        return Emitter(c, unsigned(std::random_device{}()));
    }
    bool on() const { return !channel || world->on(channel); }
    void sound() {
        if (!world->object(self).sound.file.empty())
            world->play(self);
    }
    void start() override { time = -later; }
    void update(float dt) override {
        time += dt, wait -= dt;
        const bool burns_ = on() && time >= 0 && std::fmod(time, burns + rests) < burns;
        const auto m = world->pose(self);
        fire.step(dt, m, burns_);
        if (!burns_ || !world->walker() || wait > 0)
            return;
        const auto along = unit(Vec3{m.m[4], m.m[5], m.m[6]}, {0, 1, 0}), way = world->middle() - world->position(self);
        const float far = std::clamp(dot(way, along), 0.f, length);
        if (engine::length(way - along * far) < .9f)
            wait = .5f, world->hurt(player, damage, world->position(self)), sound();
    }
    const Particles* particles() override { return &fire.particles(); }
    std::vector<float> save() const override { return {time}; }
    void load(const std::vector<float>& v) override { time = v.at(0); }
};
Script script({"FlameJetComponent",
               "Flames that go on and off, along its green axis. They hurt the player",
               {{"length", 3, .1f, 100, false, "Meters"},
                {"burns", 1.5f, .05f, 600, false, "Seconds on"},
                {"rests", 1.5f, 0, 600, false, "Seconds off. 0: always on"},
                {"later", 0, 0, 600, false, "Seconds to wait first"},
                {"damage", 10, 0, 100000, false, "Health that it takes, twice each second"},
                {"channel", 0, 0, 64, true, "Only while this channel is on. 0: always"}},
               ComponentType::Needs::Nothing,
               makeBehaviour<Code>});
}
