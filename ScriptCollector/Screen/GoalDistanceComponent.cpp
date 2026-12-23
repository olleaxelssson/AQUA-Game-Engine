#include <engine/component.hpp>
#include <engine/interface.hpp>
#include <engine/math.hpp>
using namespace engine;
namespace {
struct Code : Behaviour {
    float near, size;
    int channel;
    std::string name;
    std::vector<Control> parts;
    explicit Code(const Component& c) : near(c.values.at("near")), size(c.values.at("size")), channel(int(c.values.at("channel"))), name(c.text) {}
    bool on() const { return !channel || world->on(channel); }
    float away() const { return world->walker() ? length(world->middle() - world->position(self)) : 1e9f; }
    void start() override {
        parts.push_back(part("Canvas", "", {{"order", 4}}));
        parts.push_back(part("Text", "", {{"anchor_y", 0}, {"y", 60}, {"width", 700}, {"height", size * 1.4f}, {"size", size}, {"align", 1}, {"blue", .6f}}));
    }
    void update(float) override {
        auto& text = parts[1].settings.text;
        const float far = away();
        if (!on() || far < near || !world->walker())
            return text.clear();
        text = (name.empty() ? "" : name + "  ") + std::to_string(int(std::round(far))) + " m";
        if (world->plane() != Plane::None)
            return;
        const float side = wrap(yawOf(world->position(self) - world->middle()) - yawOf(world->aim()));
        if (side < -.35f)
            text = "<  " + text;
        else if (side > .35f)
            text += "  >";
    }
    std::vector<Control*> screen() override { return pointers(parts); }
};
Script script({.name = "GoalDistanceComponent",
               .help = "Shows how far it is to this object, and an arrow to the side where it is. Text: its name, or nothing",
               .fields = {{"near", 2, 0, 1000, false, "Meters at which it goes away"},
                          {"size", 24, 4, 200, false, "Of the letters"},
                          {"channel", 0, 0, 64, true, "Only while this channel is on. 0: always"}},
               .make = makeBehaviour<Code>,
               .text = true});
}
