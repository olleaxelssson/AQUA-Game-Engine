#include <engine/component.hpp>
#include <engine/math.hpp>
using namespace engine;
namespace {
struct Code : Behaviour {
    float reach;
    bool on;
    bool plays = false, begun = false;
    explicit Code(const Component& c) : reach(c.values.at("reach")), on(c.values.at("on") > 0) {}
    float away() const { return world->walker() ? length(world->middle() - world->position(self)) : 1e9f; }
    void start() override {
        if (auto& s = world->object(self).sound; s.file.empty() || !s.loop)
            throw std::runtime_error("give the object a Sound with Loop");
        plays = on;
    }
    void update(float) override {
        if (const float far = away(); far < reach && world->use(Act::Use, plays ? "Turn off" : "Turn on", far))
            plays = !plays;
        if (plays != begun)
            world->play(self, (begun = plays) ? 1.f : 0.f);
    }
    std::vector<float> save() const override { return {float(plays)}; }
    void load(const std::vector<float>& v) override { plays = v.at(0) > 0; }
};
Script script({"RadioSwitchComponent",
               "The player turns the sound of this object on and off with E: a radio, a machine or a music box. The Sound has Loop",
               {{"reach", 2, .1f, 100, false, "Meters from the player"},
                {"on", 0, 0, 1, true, "It plays from the start"}},
               ComponentType::Needs::Nothing,
               makeBehaviour<Code>});
}
