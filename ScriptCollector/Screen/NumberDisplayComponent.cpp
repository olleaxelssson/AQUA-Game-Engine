#include <engine/component.hpp>
#include <engine/interface.hpp>
#include <engine/math.hpp>
using namespace engine;
namespace {
struct Code : Behaviour {
    float size, down;
    int place;
    Color color;
    std::string words;
    std::vector<Control> parts;
    explicit Code(const Component& c)
        : size(c.values.at("size")), down(c.values.at("down")), place(int(c.values.at("place"))), color{c.values.at("red"), c.values.at("green"), c.values.at("blue")}, words(c.text) {}
    void start() override {
        if (words.empty())
            throw std::runtime_error("write the words");
        const float x = place >= 4 ? .5f : float(place % 2), y = place == 2 || place == 3 || place == 5 ? 1.f : 0.f;
        parts.push_back(part("Canvas", "", {{"order", 3}}));
        parts.push_back(part("Text", words, {{"anchor_x", x}, {"anchor_y", y}, {"x", (.5f - x) * 48}, {"y", (.5f - y) * 2 * (20 + down)}, {"width", 700}, {"height", size * 1.4f}, {"size", size}, {"align", x * 2}, {"red", color.r}, {"green", color.g}, {"blue", color.b}}));
    }
    std::vector<Control*> screen() override { return pointers(parts); }
};
Script script({.name = "NumberDisplayComponent",
               .help = "Words with a kept number in a corner of the picture. Text: such as: Coins: {coins}",
               .fields = {{"place", 0, 0, 5, true, "Where it is", "Upper left\0Upper right\0Lower left\0Lower right\0Top\0Bottom\0"},
                          {"size", 28, 4, 200, false, "Of the letters"},
                          {"down", 0, -1000, 1000, false, "Units away from the edge, for more than one"},
                          {"red", 1, 0, 1, false, "Color"},
                          {"green", 1, 0, 1, false, "Color"},
                          {"blue", 1, 0, 1, false, "Color"}},
               .make = makeBehaviour<Code>,
               .text = true});
}
