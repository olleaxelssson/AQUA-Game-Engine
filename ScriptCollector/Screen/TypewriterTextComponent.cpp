#include <engine/component.hpp>
#include <engine/interface.hpp>
#include <engine/math.hpp>
using namespace engine;
namespace {
struct Code : Behaviour {
    float speed, wait;
    int channel;
    std::string words;
    float time = -1;
    size_t line = 0;
    std::vector<std::string> lines;
    std::vector<Control> parts;
    bool was = false;
    explicit Code(const Component& c) : speed(c.values.at("speed")), wait(c.values.at("wait")), channel(int(c.values.at("channel"))), words(c.text) {}
    bool went() {
        const bool now = world->on(channel);
        return now != std::exchange(was, now) && now;
    }
    void start() override {
        lines = splitNames(words, '|');
        if (lines.empty())
            throw std::runtime_error("write the words");
        parts.push_back(part("Canvas", "", {{"order", 22}}));
        parts.push_back(part("Image", "", {{"anchor_y", .9f}, {"width", 900}, {"height", 64}, {"corner", 6}, {"red", .03f}, {"green", .05f}, {"blue", .07f}, {"opacity", 0}}));
        parts.push_back(part("Text", "", {{"anchor_y", .9f}, {"width", 860}, {"height", 64}, {"size", 24}, {"red", .7f}, {"blue", .75f}}));
    }
    void update(float dt) override {
        if (went())
            time = 0, line = 0;
        if (time < 0)
            return;
        const auto& all = lines[line];
        const size_t before = std::min(all.size(), size_t(time * speed));
        time += dt;
        const size_t now = std::min(all.size(), size_t(time * speed));
        if (now > before && all[now - 1] != ' ' && now % 2)
            sound();
        parts[2].settings.text = all.substr(0, now), parts[1].settings.values["opacity"] = .8f;
        if (time < float(all.size()) / speed + wait)
            return;
        time = 0;
        if (++line >= lines.size())
            time = -1, line = 0, parts[2].settings.text.clear(), parts[1].settings.values["opacity"] = 0;
    }
    std::vector<Control*> screen() override { return pointers(parts); }
    std::vector<float> save() const override { return {float(was), time, float(line)}; }
    void load(const std::vector<float>& v) override { was = v.at(0) > 0, time = v.at(1), line = std::min(size_t(v.at(2)), lines.size() - 1); }
};
Script script({.name = "TypewriterTextComponent",
               .help = "Words come letter by letter at the bottom of the picture when a channel goes on: a radio, a story or a computer. Text: lines with | between them",
               .fields = {{"speed", 28, 1, 1000, false, "Letters per second"},
                          {"wait", 2, 0, 60, false, "Seconds until the next line"},
                          {"channel", 1, 1, 64, true, "When this channel goes on"}},
               .make = makeBehaviour<Code>,
               .text = true});
}
