#include <engine/component.hpp>
#include <engine/interface.hpp>
#include <engine/math.hpp>
using namespace engine;
namespace {
struct Code : Behaviour {
    float seconds;
    int channel;
    std::string words;
    float left = 0;
    std::vector<Control> parts;
    bool was = false;
    explicit Code(const Component& c) : seconds(c.values.at("seconds")), channel(int(c.values.at("channel"))), words(c.text) {}
    bool went() {
        const bool now = world->on(channel);
        return now != std::exchange(was, now) && now;
    }
    void start() override {
        if (words.empty())
            throw std::runtime_error("write the words");
        const float wide = std::min(700.f, 50 + 12.f * float(words.size()));
        parts.push_back(part("Canvas", "", {{"order", 25}}));
        parts.push_back(part("Image", "", {{"anchor_x", 1}, {"anchor_y", .15f}, {"x", 800}, {"width", wide}, {"height", 52}, {"corner", 8}, {"red", .07f}, {"green", .09f}, {"blue", .12f}, {"opacity", .9f}}));
        parts.push_back(part("Text", words, {{"anchor_x", 1}, {"anchor_y", .15f}, {"x", 800}, {"width", wide}, {"height", 52}, {"size", 22}, {"align", 1}}));
    }
    void update(float dt) override {
        if (went())
            left = seconds, sound();
        left = std::max(0.f, left - dt);
        const float part_ = ease(std::clamp(std::min(left, seconds - left) * 4, 0.f, 1.f));
        for (int i : {1, 2})
            parts[size_t(i)].settings.values["x"] = mix(800.f, -24.f, left > 0 ? part_ : 0);
    }
    std::vector<Control*> screen() override { return pointers(parts); }
    std::vector<float> save() const override { return {float(was), left}; }
    void load(const std::vector<float>& v) override { was = v.at(0) > 0, left = v.at(1); }
};
Script script({.name = "ToastMessageComponent",
               .help = "Words that slide in at the side when a channel goes on: a new weapon, a saved game or news. Text: the words",
               .fields = {{"seconds", 3, .5f, 60, false, "How long they show"},
                          {"channel", 1, 1, 64, true, "When this channel goes on"}},
               .make = makeBehaviour<Code>,
               .text = true});
}
