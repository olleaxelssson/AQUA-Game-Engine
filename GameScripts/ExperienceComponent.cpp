#include <engine/component.hpp>
#include <engine/math.hpp>
using namespace engine;
namespace {
struct Code : Behaviour {
    float first, grow, points, shown = 0;
    int channel;
    bool on = false;
    explicit Code(const Component& c) : first(c.values.at("first")), grow(c.values.at("grow")), points(c.values.at("points")), channel(int(c.values.at("channel"))) {}
    void start() override {
        world->keep("level", std::max(1.f, world->kept("level")));
        world->keep("points", world->kept("points"));
        tell();
    }
    float need() const { return std::ceil(first * std::pow(grow, world->kept("level") - 1)); }
    void tell() { world->keep("xp", world->kept("xp")), world->keep("next", need()); }
    void update(float dt) override {
        if (world->kept("xp") >= need()) {
            world->keep("xp", world->kept("xp") - need());
            world->keep("level", world->kept("level") + 1), world->keep("points", world->kept("points") + points);
            tell(), shown = 2.5f;
            if (channel && !std::exchange(on, true))
                world->send(channel, true);
            if (!world->object(self).sound.file.empty())
                world->play(self);
        }
        if (shown <= 0)
            return;
        shown -= dt;
        world->hint("Level " + std::to_string(int(world->kept("level"))), 0);
        if (shown <= 0 && std::exchange(on, false))
            world->send(channel, false);
    }
};
Script script({"ExperienceComponent",
               "The player gets levels from the number xp. A HealthComponent with the text xp gives it. A Text can show {xp}, {next}, {level} and {points}",
               {{"first", 100, 1, 1000000, false, "xp for the first new level"},
                {"grow", 1.5f, 1, 10, false, "Times more for each level after that"},
                {"points", 1, 0, 1000, true, "Points for each level. A TradeComponent can take them"},
                {"channel", 0, 0, 64, true, "On for a moment at a new level. 0: none"}},
               ComponentType::Needs::Nothing,
               makeBehaviour<Code>});
}
