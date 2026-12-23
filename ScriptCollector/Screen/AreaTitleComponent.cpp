#include <engine/component.hpp>
#include <engine/interface.hpp>
#include <engine/math.hpp>
using namespace engine;
namespace {
struct Code : Behaviour {
    float reach, seconds;
    bool once;
    std::string words;
    float left = 0;
    bool inside = false, done = false;
    std::vector<Control> parts;
    explicit Code(const Component& c) : reach(c.values.at("reach")), seconds(c.values.at("seconds")), once(c.values.at("once") > 0), words(c.text) {}
    float away() const { return world->walker() ? length(world->middle() - world->position(self)) : 1e9f; }
    void sound() {
        if (!world->object(self).sound.file.empty())
            world->play(self);
    }
    void start() override {
        if (words.empty())
            throw std::runtime_error("write the words");
        const auto lines = splitNames(words, '|');
        parts.push_back(part("Canvas", "", {{"order", 6}}));
        for (size_t i = 0; i < lines.size() && i < 2; i++)
            parts.push_back(part("Text", lines[i], {{"anchor_y", .28f}, {"y", float(i) * 58}, {"width", 1200}, {"height", 80}, {"size", i ? 26.f : 60.f}, {"align", 1}, {"opacity", 0}}));
    }
    void update(float dt) override {
        const bool now = away() < reach * (inside ? 1.2f : 1.f);
        if (now && !inside && !(once && done))
            left = seconds, done = true, sound();
        inside = now, left -= dt;
        for (size_t i = 1; i < parts.size(); i++)
            parts[i].settings.values["opacity"] = std::clamp(std::min(left, (seconds - left) * 1.5f), 0.f, 1.f);
    }
    std::vector<Control*> screen() override { return pointers(parts); }
    std::vector<float> save() const override { return {float(done)}; }
    void load(const std::vector<float>& v) override { done = v.at(0) > 0; }
};
Script script({.name = "AreaTitleComponent",
               .help = "Shows the name of a place when the player comes there: a town, a cave or a chapter. Text: the name | a smaller line",
               .fields = {{"reach", 10, .1f, 10000, false, "Meters"},
                          {"seconds", 4, .5f, 60, false, "How long it shows"},
                          {"once", 0, 0, 1, true, "Only the first time"}},
               .make = makeBehaviour<Code>,
               .text = true});
}
