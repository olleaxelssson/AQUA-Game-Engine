#include <engine/component.hpp>
#include <engine/interface.hpp>
#include <engine/math.hpp>
#include <chrono>
using namespace engine;
namespace {
struct Code : Behaviour {
    float size;
    int place;
    int frames = 0;
    std::chrono::steady_clock::time_point from = std::chrono::steady_clock::now();
    std::vector<Control> parts;
    explicit Code(const Component& c) : size(c.values.at("size")), place(int(c.values.at("place"))) {}
    void start() override {
        const float x = float(place % 2), y = place >= 2 ? 1.f : 0.f;
        parts.push_back(part("Canvas", "", {{"order", 40}}));
        parts.push_back(part("Text", "...", {{"anchor_x", x}, {"anchor_y", y}, {"x", (.5f - x) * 32}, {"y", (.5f - y) * 24}, {"width", 400}, {"height", size * 1.4f}, {"size", size}, {"align", x * 2}, {"red", .6f}, {"blue", .6f}}));
    }
    std::vector<Control*> screen() override {
        frames++;
        const auto now = std::chrono::steady_clock::now();
        if (const float seconds = std::chrono::duration<float>(now - from).count(); seconds >= .5f) {
            parts[1].settings.text = std::to_string(int(std::round(float(frames) / seconds))) + " FPS   " + std::to_string(int(std::round(seconds / float(frames) * 10000)) / 10) + " ms";
            frames = 0, from = now;
        }
        return pointers(parts);
    }
};
Script script({"FpsCounterComponent",
               "Shows how many pictures the game draws each second, and how long one takes",
               {{"place", 1, 0, 3, true, "Where it is", "Upper left\0Upper right\0Lower left\0Lower right\0"},
                {"size", 20, 4, 200, false, "Of the letters"}},
               ComponentType::Needs::Nothing,
               makeBehaviour<Code>});
}
