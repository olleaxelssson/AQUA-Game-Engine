#include <engine/component.hpp>
#include <engine/interface.hpp>
#include <engine/math.hpp>
using namespace engine;
namespace {
struct Code : Behaviour {
    float seconds;
    std::string words;
    float left = 0, seen = 0;
    std::vector<Control> parts;
    explicit Code(const Component& c) : seconds(c.values.at("seconds")), words(c.text) {}
    void sound() {
        if (!world->object(self).sound.file.empty())
            world->play(self);
    }
    void start() override {
        seen = world->kept("deaths");
        parts.push_back(part("Canvas", "", {{"order", 48}}));
        parts.push_back(part("Image", "", {{"width", 0}, {"height", 0}, {"fill_x", 1}, {"fill_y", 1}, {"red", .12f}, {"green", 0}, {"blue", 0}, {"opacity", 0}}));
        parts.push_back(part("Text", words.empty() ? "You are down" : words, {{"width", 1200}, {"height", 120}, {"size", 84}, {"align", 1}, {"red", .9f}, {"green", .2f}, {"blue", .18f}, {"opacity", 0}}));
    }
    void update(float dt) override {
        if (const float deaths = world->kept("deaths"); deaths > std::exchange(seen, deaths))
            left = seconds, sound();
        left = std::max(0.f, left - dt);
        const float now = std::min(1.f, left / seconds * 2.5f);
        parts[1].settings.values["opacity"] = now * .8f, parts[2].settings.values["opacity"] = now;
    }
    std::vector<Control*> screen() override { return pointers(parts); }
};
Script script({.name = "DeathScreenComponent",
               .help = "Dark red words for a moment when {health} of the player was 0. Text: the words",
               .fields = {{"seconds", 2.5f, .3f, 60, false, "How long they show"}},
               .make = makeBehaviour<Code>,
               .text = true});
}
