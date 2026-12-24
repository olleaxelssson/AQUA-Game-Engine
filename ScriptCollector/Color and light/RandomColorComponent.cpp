#include <engine/component.hpp>
#include <engine/math.hpp>
using namespace engine;
namespace {
struct Code : Behaviour {
    float bright, strong, part;
    Color own{1, 1, 1};
    explicit Code(const Component& c) : bright(c.values.at("bright")), strong(c.values.at("strong")), part(c.values.at("part")) {}
    void start() override {
        const float hue = any(0, 1);
        const auto part_ = [&](float later) { return bright * (1 - strong * (1 - std::clamp(std::abs(std::fmod(hue + later, 1.f) * 6 - 3) - 1, 0.f, 1.f))); };
        own = {part_(0), part_(2 / 3.f), part_(1 / 3.f)};
    }
    void update(float) override { world->tint(self, {own, part}); }
    std::vector<float> save() const override { return {own.r, own.g, own.b}; }
    void load(const std::vector<float>& v) override { own = {v.at(0), v.at(1), v.at(2)}; }
};
Script script({"RandomColorComponent",
               "Has another color each time that play starts: flowers, cars and people that do not look the same",
               {{"bright", .85f, 0, 1, false, "How bright it is"},
                {"strong", .6f, 0, 1, false, "0: grey. 1: strong colors"},
                {"part", .8f, 0, 1, false, "How much of its own color it covers"}},
               ComponentType::Needs::Nothing,
               makeBehaviour<Code>});
}
