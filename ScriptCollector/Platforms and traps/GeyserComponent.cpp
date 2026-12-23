#include <engine/component.hpp>
#include <engine/math.hpp>
using namespace engine;
namespace {
struct Code : Behaviour {
    float height, every, seconds, reach;
    float time = 0;
    bool blows = false, struck = false;
    Emitter water = make();
    explicit Code(const Component& c) : height(c.values.at("height")), every(c.values.at("every")), seconds(c.values.at("seconds")), reach(c.values.at("reach")) {}
    Emitter make() const {
        Component c{"Particles"};
        for (auto& f : findComponent("Particles")->fields)
            c.values[f.name] = f.value;
        for (auto& [name, value] : std::map<std::string, float>{{"rate", 260}, {"life", 1.1f}, {"speed", std::sqrt(2 * 9.81f * height)}, {"cone", 5}, {"gravity", 9.81f}, {"size", .25f}, {"grow", 2.5f}, {"vary", .35f}, {"red", .8f}, {"green", .92f}, {"blue", 1}, {"end_red", 1}, {"end_green", 1}, {"end_blue", 1}, {"opacity", .6f}})
            c.values[name] = value;
        return Emitter(c, unsigned(std::random_device{}()));
    }
    float away() const { return world->walker() ? length(world->middle() - world->position(self)) : 1e9f; }
    void sound() {
        if (!world->object(self).sound.file.empty())
            world->play(self);
    }
    void update(float dt) override {
        if ((time += dt) >= every + seconds)
            time = 0;
        const bool now = time > every;
        if (now && !std::exchange(blows, now))
            struck = false, sound();
        blows = now;
        water.step(dt, world->pose(self), blows);
        const auto at = world->position(self);
        if (!blows) {
            if (time > every - .6f && away() < reach * 3)
                world->shake(.03f);
            return;
        }
        if (!struck && world->walker() && length(flat(world->middle() - at)) < reach && std::abs(world->middle().y - at.y) < 2)
            struck = true, world->launch(height);
        for (auto& [i, far] : world->around(at, reach))
            if (auto& o = world->object(i); o.body == Body::Dynamic && world->physics().velocity(i).y < 2)
                world->physics().impulse(i, {0, std::sqrt(2 * 9.81f * height) * o.mass, 0});
    }
    const Particles* particles() override { return &water.particles(); }
    std::vector<float> save() const override { return {time}; }
    void load(const std::vector<float>& v) override { time = v.at(0); }
};
Script script({"GeyserComponent",
               "Water or steam that throws up the player and dynamic objects now and then",
               {{"height", 6, .1f, 1000, false, "Meters that it throws up"},
                {"every", 4, .5f, 3600, false, "Seconds between two"},
                {"seconds", 1, .1f, 600, false, "How long it blows"},
                {"reach", 1.2f, .1f, 100, false, "Meters from its middle"}},
               ComponentType::Needs::Nothing,
               makeBehaviour<Code>});
}
