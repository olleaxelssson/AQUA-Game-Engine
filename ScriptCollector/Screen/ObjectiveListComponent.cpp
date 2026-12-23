#include <engine/component.hpp>
#include <engine/interface.hpp>
#include <engine/math.hpp>
using namespace engine;
namespace {
struct Code : Behaviour {
    float size;
    int place, channel;
    std::string words;
    struct Goal {
        std::string number;
        float amount;
    };
    std::vector<Goal> goals;
    std::vector<std::string> titles;
    std::vector<Control> parts;
    bool sent = false;
    explicit Code(const Component& c) : size(c.values.at("size")), place(int(c.values.at("place"))), channel(int(c.values.at("channel"))), words(c.text) {}
    void sound() {
        if (!world->object(self).sound.file.empty())
            world->play(self);
    }
    void tell(bool now) {
        if (channel && now != sent)
            world->send(channel, sent = now);
    }
    void start() override {
        if (words.empty())
            throw std::runtime_error("write the words");
        parts.push_back(part("Canvas", "", {{"order", 4}}));
        for (auto& one : splitNames(words, '|')) {
            const auto cut = one.find('=');
            if (cut == one.npos)
                throw std::runtime_error("write a number and what to do, such as: coins 10 = Find 10 coins");
            const auto what = Deal::list(one.substr(0, cut)).at(0);
            goals.push_back({what.first, what.second}), titles.push_back(splitNames(one.substr(cut + 1), '|').at(0));
            const float x = float(place), y = 90 + float(goals.size()) * size * 1.5f;
            parts.push_back(part("Text", "", {{"anchor_x", x}, {"anchor_y", 0}, {"x", (.5f - x) * 48}, {"y", y}, {"width", 600}, {"height", size * 1.4f}, {"size", size}, {"align", x * 2}}));
        }
    }
    void update(float) override {
        bool all = true;
        for (size_t i = 0; i < goals.size(); i++) {
            const float now = world->kept(goals[i].number);
            const bool done = now >= goals[i].amount;
            auto& text = parts[i + 1].settings;
            if (done && text.values["blue"] > .8f)
                sound();
            text.text = titles[i] + (done ? "  Done" : goals[i].amount > 1 ? "  " + std::to_string(int(now)) + "/" + std::to_string(int(goals[i].amount)) : "");
            text.values["red"] = done ? .5f : 1.f, text.values["blue"] = done ? .5f : 1.f;
            all &= done;
        }
        tell(all);
    }
    std::vector<Control*> screen() override { return pointers(parts); }
};
Script script({.name = "ObjectiveListComponent",
               .help = "A list of things to do, each with a mark when it is done. Text: such as: coins 10 = Find 10 coins | key 1 = Get the key",
               .fields = {{"place", 1, 0, 1, true, "Where it is", "Upper left\0Upper right\0"},
                          {"size", 22, 4, 200, false, "Of the letters"},
                          {"channel", 0, 0, 64, true, "On when all are done. 0: none"}},
               .make = makeBehaviour<Code>,
               .text = true});
}
