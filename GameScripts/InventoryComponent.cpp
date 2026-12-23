#include <engine/component.hpp>
#include <engine/interface.hpp>
#include <engine/math.hpp>
using namespace engine;
namespace {
struct Code : Behaviour {
    std::vector<std::string> names;
    std::vector<Control> parts;
    explicit Code(const Component& c) : names(splitNames(c.text)) {
        const float x = -24, line = 30, high = 60 + line * float(std::min<size_t>(names.size(), 16));
        const bool open = c.values.at("open") > 0;
        parts.push_back(part("Canvas", "", {{"key", 1}, {"order", 20}}));
        parts.back().open = open;
        parts.push_back(part("Image", "", {{"anchor_x", 1}, {"anchor_y", .5f}, {"x", x}, {"width", 260}, {"height", high}, {"red", .05f}, {"green", .07f}, {"blue", .1f}, {"opacity", .85f}, {"corner", 10}}));
        parts.push_back(part("Text", "Bag", {{"anchor_x", 1}, {"anchor_y", .5f}, {"x", x - 20}, {"y", 28 - high / 2}, {"width", 220}, {"height", 30}, {"size", 22}}));
        for (size_t i = 0; i < std::min<size_t>(names.size(), 16); i++)
            parts.push_back(part("Text", "", {{"anchor_x", 1}, {"anchor_y", .5f}, {"x", x - 20}, {"y", 62 + line * float(i) - high / 2}, {"width", 220}, {"height", line}, {"size", 18}}));
    }
    void start() override {
        if (names.empty())
            throw std::runtime_error("write the names of the things, for example: coins, wood, key");
    }
    void update(float) override {
        size_t at = 3;
        for (auto& n : names)
            if (world->kept(n) > 0 && at < parts.size())
                parts[at++].settings.text = n + "   {" + n + "}";
        if (at == 3)
            parts[at++].settings.text = "Empty";
        while (at < parts.size())
            parts[at++].settings.text.clear();
    }
    std::vector<Control*> screen() override { return pointers(parts); }
};
Script script({.name = "InventoryComponent",
               .help = "The list of what the player carries. Tab opens it. Text: the names, with a comma between them, such as: coins, wood, key",
               .fields = {{"open", 0, 0, 1, true, "Open from the start"}},
               .make = makeBehaviour<Code>,
               .text = true});
}
