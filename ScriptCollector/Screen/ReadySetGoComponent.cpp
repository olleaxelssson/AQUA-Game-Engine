#include <engine/component.hpp>
#include <engine/interface.hpp>
#include <engine/math.hpp>
using namespace engine;
namespace {
struct Code : Behaviour {
    int from, channel, go;
    std::string words;
    float left = -1;
    bool begun = false;
    std::vector<Control> parts;
    bool was = false;
    bool sent = false;
    explicit Code(const Component& c) : from(int(c.values.at("from"))), channel(int(c.values.at("channel"))), go(int(c.values.at("go"))), words(c.text) {}
    void sound() {
        if (!world->object(self).sound.file.empty())
            world->play(self);
    }
    bool went() {
        const bool now = world->on(channel);
        return now != std::exchange(was, now) && now;
    }
    void tell(bool now) {
        if (go && now != sent)
            world->send(go, sent = now);
    }
    void start() override {
        parts.push_back(part("Canvas", "", {{"order", 26}}));
        parts.push_back(part("Text", "", {{"anchor_y", .35f}, {"width", 1200}, {"height", 200}, {"size", 140}, {"align", 1}, {"opacity", 0}}));
    }
    void update(float dt) override {
        if (channel ? went() : !begun)
            begun = true, left = float(from) + 1, tell(false);
        if (left <= 0)
            return;
        const int before = int(std::ceil(left));
        left -= dt;
        const int now = int(std::ceil(left));
        if (now != before && now > 0)
            sound();
        if (now > 1)
            world->boost({0, 0, 0, 1});
        tell(now <= 1);
        auto& text = parts[1].settings;
        text.text = now > 1 ? std::to_string(now - 1) : words.empty() ? "Go!" : words;
        text.values["opacity"] = left > 0 ? std::min(1.f, 2 * (left - std::floor(left))) : 0.f;
        text.values["size"] = 110 + 60 * (left - std::floor(left));
    }
    std::vector<Control*> screen() override { return pointers(parts); }
    std::vector<float> save() const override { return {float(begun), float(sent)}; }
    void load(const std::vector<float>& v) override { begun = v.at(0) > 0; tell(v.at(1) > 0); }
};
Script script({.name = "ReadySetGoComponent",
               .help = "Counts down 3, 2, 1 in large letters while the player stands still, and then turns a channel on: a race or a round",
               .fields = {{"from", 3, 1, 60, true, "The first number"},
                          {"channel", 0, 0, 64, true, "When this channel goes on. 0: when play starts"},
                          {"go", 1, 0, 64, true, "On when it says go"}},
               .make = makeBehaviour<Code>,
               .text = true});
}
