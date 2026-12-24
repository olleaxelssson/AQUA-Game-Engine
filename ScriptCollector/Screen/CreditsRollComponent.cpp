#include <engine/component.hpp>
#include <engine/interface.hpp>
#include <engine/math.hpp>
using namespace engine;
namespace {
struct Code : Behaviour {
    float speed, size, dark;
    int channel, done;
    std::string words;
    float at = -1;
    std::vector<Control> parts;
    bool was = false;
    bool sent = false;
    explicit Code(const Component& c)
        : speed(c.values.at("speed")), size(c.values.at("size")), dark(c.values.at("dark")), channel(int(c.values.at("channel"))), done(int(c.values.at("done"))), words(c.text) {}
    bool went() {
        const bool now = world->on(channel);
        return now != std::exchange(was, now) && now;
    }
    void tell(bool now) {
        if (done && now != sent)
            world->send(done, sent = now);
    }
    void start() override {
        if (words.empty())
            throw std::runtime_error("write the words");
        parts.push_back(part("Canvas", "", {{"order", 45}}));
        parts.push_back(part("Image", "", {{"width", 0}, {"height", 0}, {"fill_x", 1}, {"fill_y", 1}, {"red", 0}, {"green", 0}, {"blue", 0}, {"opacity", 0}}));
        for (auto& line : splitNames(words, '|'))
            parts.push_back(part("Text", line, {{"anchor_y", 1}, {"width", 1200}, {"height", size * 1.5f}, {"size", size}, {"align", 1}, {"opacity", 0}}));
    }
    void update(float dt) override {
        if (went() && at < 0)
            at = 0, tell(false), sound();
        if (at < 0)
            return;
        at += speed * dt;
        const float all = 720 + size * 1.6f * float(parts.size());
        parts[1].settings.values["opacity"] = dark * std::clamp(std::min(at, all - at) / 100, 0.f, 1.f);
        for (size_t i = 2; i < parts.size(); i++) {
            const float y = size * 1.6f * float(i - 1) - at;
            parts[i].settings.values["y"] = y, parts[i].settings.values["opacity"] = y < 0 && y > -720 ? std::min({1.f, -y / 60, (720 + y) / 60}) : 0.f;
        }
        if (at >= all)
            at = -1, tell(true);
    }
    std::vector<Control*> screen() override { return pointers(parts); }
    std::vector<float> save() const override { return {float(was), at, float(sent)}; }
    void load(const std::vector<float>& v) override { was = v.at(0) > 0, at = v.at(1), tell(v.at(2) > 0); }
};
Script script({.name = "CreditsRollComponent",
               .help = "Lines that go up slowly over the picture when a channel goes on: the names at the end. Text: the lines, with | between them",
               .fields = {{"speed", 60, 1, 2000, false, "Units per second"},
                          {"size", 30, 4, 200, false, "Of the letters"},
                          {"dark", .8f, 0, 1, false, "How dark the picture gets behind them"},
                          {"channel", 1, 1, 64, true, "When this channel goes on"},
                          {"done", 0, 0, 64, true, "On when they are over. 0: none"}},
               .make = makeBehaviour<Code>,
               .text = true});
}
