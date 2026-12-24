#include <engine/component.hpp>
#include <engine/math.hpp>
using namespace engine;
namespace {
struct Code : Behaviour {
    int first, from, count;
    int now = 0;
    bool before = false;
    explicit Code(const Component& c) : first(int(c.values.at("first"))), from(int(c.values.at("from"))), count(int(c.values.at("count"))) {}
    void update(float) override {
        const bool asks = world->on(first), more = asks && !before;
        before = asks;
        if (!more)
            return;
        if (now)
            world->send(now, false);
        now = std::min(64, from + std::min(count - 1, int(any(0, float(count)))));
        world->send(now, true);
    }
    std::vector<float> save() const override { return {float(before), float(now)}; }
    void load(const std::vector<float>& v) override {
        before = v.at(0) > 0, now = int(v.at(1));
        if (now)
            world->send(now, true);
    }
};
Script script({"RandomPickerComponent",
               "Each time that a channel goes on, one of some other channels goes on by chance: one of three doors, or another enemy each time",
               {{"first", 1, 1, 64, true, "The channel that asks"},
                {"from", 5, 1, 64, true, "The first of the others"},
                {"count", 3, 1, 64, true, "How many there are"}},
               ComponentType::Needs::Nothing,
               makeBehaviour<Code>});
}
