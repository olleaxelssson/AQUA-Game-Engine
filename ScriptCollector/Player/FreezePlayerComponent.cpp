#include <engine/component.hpp>
#include <engine/math.hpp>
using namespace engine;
namespace {
struct Code : Behaviour {
    int channel;
    explicit Code(const Component& c) : channel(int(c.values.at("channel"))) {}
    void update(float) override {
        if (world->on(channel))
            world->boost({0, 0, 0, 1});
    }
};
Script script({"FreezePlayerComponent",
               "The player cannot walk or jump while a channel is on: for talks, traps and pictures",
               {{"channel", 1, 1, 64, true, "While this channel is on"}},
               ComponentType::Needs::Nothing,
               makeBehaviour<Code>});
}
