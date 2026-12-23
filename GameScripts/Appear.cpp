#include <engine/component.hpp>
#include <engine/math.hpp>
using namespace engine;
namespace {
struct Code : Behaviour {
    int channel, now = -1; // -1: not known yet.
    bool hides;
    explicit Code(const Component& c) : channel(int(c.values.at("channel"))), hides(c.values.at("hides") > 0) {}
    void update(float) override {
        if (const int on = world->on(channel) != hides; on != now)
            world->show(self, now = on);
    }
};
Script script({"Appear",
               "Is only there while a channel is on: bridges, secrets and signs",
               {{"channel", 1, 1, 64, true, "Turned on by a Switch"},
                {"hides", 0, 0, 1, true, "The other way: it goes away while the channel is on"}},
               ComponentType::Needs::Nothing,
               makeBehaviour<Code>});
} // namespace
