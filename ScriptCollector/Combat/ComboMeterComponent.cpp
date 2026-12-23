#include <engine/component.hpp>
#include <engine/interface.hpp>
#include <engine/math.hpp>
using namespace engine;
namespace {
struct Code : Behaviour {
    float seconds;
    int least;
    float left = 0;
    int hits = 0;
    std::vector<Control> parts;
    explicit Code(const Component& c) : seconds(c.values.at("seconds")), least(int(c.values.at("least"))) {}
    void start() override {
        parts.push_back(part("Canvas", "", {{"order", 5}}));
        parts.push_back(part("Text", "", {{"anchor_x", 1}, {"anchor_y", .35f}, {"x", -170}, {"width", 300}, {"height", 60}, {"size", 40}, {"align", 1}, {"green", .85f}, {"blue", .4f}, {"opacity", 0}}));
    }
    void hurt(size_t who, float amount, Vec3 from) override {
        if (who == player || amount <= 0 || !world->walker() || length(from - world->middle()) > .6f)
            return;
        hits++, left = seconds;
        if (float(hits) > world->kept("combo"))
            world->keep("combo", float(hits));
    }
    void update(float dt) override {
        left -= dt;
        if (left <= 0)
            hits = 0;
        auto& text = parts[1].settings;
        text.values["opacity"] = hits >= least ? std::min(1.f, left * 3) : 0.f;
        if (hits >= least)
            text.text = std::to_string(hits) + " hits";
    }
    std::vector<Control*> screen() override { return pointers(parts); }
};
Script script({"ComboMeterComponent",
               "Counts the hits that follow each other quickly, and shows them. {combo} has the best one",
               {{"seconds", 1.5f, .1f, 60, false, "Until the next hit must come"},
                {"least", 2, 1, 1000, true, "It shows from this many hits"}},
               ComponentType::Needs::Nothing,
               makeBehaviour<Code>});
}
