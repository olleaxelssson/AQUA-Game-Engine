#include <engine/component.hpp>
#include <engine/interface.hpp>
#include <engine/math.hpp>
using namespace engine;
namespace {
struct Code : Behaviour {
    float most, wide, high, down;
    int place;
    Color color;
    std::string words;
    float now = 1;
    std::string name;
    std::vector<Control> parts;
    explicit Code(const Component& c)
        : most(c.values.at("most")), wide(c.values.at("wide")), high(c.values.at("high")), down(c.values.at("down")), place(int(c.values.at("place"))), color{c.values.at("red"), c.values.at("green"), c.values.at("blue")}, words(c.text) {}
    void start() override {
        if (words.empty())
            throw std::runtime_error("write the words");
        const auto lines = splitNames(words, '|');
        name = lines[0];
        const float x = place >= 4 ? .5f : float(place % 2), y = place == 2 || place == 3 || place == 5 ? 1.f : 0.f;
        const float left = x == 0 ? 24 : x == 1 ? 1280 - 24 - wide : 640 - wide / 2, side = (.5f - y) * 2 * (24 + down);
        parts.push_back(part("Canvas", "", {{"order", 3}}));
        parts.push_back(part("Image", "", {{"anchor_x", 0}, {"anchor_y", y}, {"x", left}, {"y", side}, {"width", wide}, {"height", high}, {"red", 0}, {"green", 0}, {"blue", 0}, {"opacity", .55f}, {"corner", 4}}));
        parts.push_back(part("Image", "", {{"anchor_x", 0}, {"anchor_y", y}, {"x", left}, {"y", side}, {"width", wide}, {"height", high}, {"red", color.r}, {"green", color.g}, {"blue", color.b}, {"corner", 4}}));
        if (lines.size() > 1)
            parts.push_back(part("Text", lines[1], {{"anchor_x", 0}, {"anchor_y", y}, {"x", left}, {"y", side + (y > 0 ? -high - 4 : high + 4)}, {"width", wide}, {"height", 26}, {"size", 20}, {"align", x * 2}}));
        now = std::clamp(world->kept(name) / most, 0.f, 1.f);
    }
    void update(float dt) override {
        now += (std::clamp(world->kept(name) / most, 0.f, 1.f) - now) * approach(10, dt);
        parts[2].settings.values["width"] = std::max(wide * now, .01f), parts[2].settings.values["opacity"] = now > .005f ? 1.f : 0.f;
    }
    std::vector<Control*> screen() override { return pointers(parts); }
};
Script script({.name = "NumberBarScreenComponent",
               .help = "A bar in the picture for a kept number: health, stamina, fuel or a boss. Text: the name of the number | a title",
               .fields = {{"most", 100, .001f, 1000000, false, "The number at which it is full"},
                          {"place", 2, 0, 5, true, "Where it is", "Upper left\0Upper right\0Lower left\0Lower right\0Top\0Bottom\0"},
                          {"wide", 300, 20, 1280, false, "Units"},
                          {"high", 18, 2, 200, false, "Units"},
                          {"down", 0, -1000, 1000, false, "Units away from the edge, for more than one"},
                          {"red", .85f, 0, 1, false, "Color"},
                          {"green", .25f, 0, 1, false, "Color"},
                          {"blue", .25f, 0, 1, false, "Color"}},
               .make = makeBehaviour<Code>,
               .text = true});
}
