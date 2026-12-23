#include <engine/component.hpp>
#include <engine/interface.hpp>
#include <engine/math.hpp>
using namespace engine;
namespace {
struct Code : Behaviour {
    std::string words, name, number;
    float goal = 1, left = 0;
    int channel;
    std::vector<Control> parts;
    explicit Code(const Component& c) : words(c.text), channel(int(c.values.at("channel"))) {}
    void start() override {
        const auto middle = words.find('=');
        const auto list = Deal::list(words.substr(0, middle));
        const auto names = splitNames(middle == words.npos ? "" : words.substr(middle + 1));
        if (names.size() != 1 || list.size() != 1)
            throw std::runtime_error("write a number and a name, for example: coins 100 = Rich");
        number = list[0].first, goal = list[0].second, name = names[0];
        parts.push_back(part("Canvas", "", {{"order", 25}}));
        parts.push_back(part("Image", "", {{"anchor_y", 0}, {"y", 96}, {"width", 420}, {"height", 74}, {"red", .07f}, {"green", .1f}, {"blue", .13f}, {"opacity", .88f}, {"corner", 10}}));
        parts.push_back(part("Text", "Achievement", {{"anchor_y", 0}, {"y", 102}, {"width", 400}, {"height", 26}, {"size", 17}, {"align", 1}, {"red", 1}, {"green", .82f}, {"blue", .35f}}));
        parts.push_back(part("Text", name, {{"anchor_y", 0}, {"y", 127}, {"width", 400}, {"height", 36}, {"size", 27}, {"align", 1}}));
        if (won() && channel)
            world->send(channel, true);
    }
    bool won() const { return world->kept("won " + name) > 0; }
    void update(float dt) override {
        left -= dt;
        if (won() || world->kept(number) < goal)
            return;
        world->keep("won " + name, 1), left = 4;
        if (channel)
            world->send(channel, true);
        if (!world->object(self).sound.file.empty())
            world->play(self);
    }
    std::vector<Control*> screen() override { return left > 0 ? pointers(parts) : std::vector<Control*>{}; }
};
Script script({.name = "AchievementTrackerComponent",
               .help = "Shows a sign when a number is high enough, once in a game. Text: coins 100 = Rich",
               .fields = {{"channel", 0, 0, 64, true, "On from then. 0: none"}},
               .make = makeBehaviour<Code>,
               .text = true});
}
