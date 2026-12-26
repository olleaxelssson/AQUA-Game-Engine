#include <engine/component.hpp>
#include <engine/math.hpp>
#include <format>
#include <sstream>
using namespace engine;
namespace {
struct Code : Behaviour {
    std::string words;
    Deal deal;
    float reach, late = 0;
    int times, channel;
    bool on = false;
    explicit Code(const Component& c) : words(c.text), reach(c.values.at("reach")), times(int(c.values.at("times"))), channel(int(c.values.at("channel"))) {}
    void start() override {
        deal = Deal::read(words);
        for (auto* list : {&deal.costs, &deal.gives})
            for (auto& [name, n] : *list)
                world->keep(name, world->kept(name));
    }
    void update(float dt) override {
        if ((late -= dt) <= 0 && !deal.gives.empty() && std::exchange(on, false))
            world->send(channel, false);
        if (!world->walker() || !times || world->hidden().contains(self))
            return;
        const float far = length(world->position(self) - world->middle());
        if (far > reach)
            return;
        const auto missing = deal.missing(*world);
        if (!missing.empty())
            return world->hint("You need " + Deal::say(missing), far), void(world->use(Act::Use, "", far));
        if (!world->use(Act::Use, deal.gives.empty() ? "Use " + Deal::say(deal.costs) : deal.costs.empty() ? "Take " + Deal::say(deal.gives) : Deal::say(deal.costs) + " for " + Deal::say(deal.gives), far))
            return;
        deal.make(*world);
        if (times > 0)
            times--;
        if (channel && !std::exchange(on, true))
            world->send(channel, true);
        late = .5f;
        if (!world->object(self).sound.file.empty())
            world->play(self);
    }
    std::vector<float> save() const override { return {float(times), float(on && deal.gives.empty())}; }
    void inspect(Values& v) override { v("times", times); }
    void load(const std::vector<float>& v) override {
        times = int(v.at(0));
        if (v.at(1) > 0)
            world->send(channel, on = true);
    }
};
Script script({.name = "TradeComponent",
               .help = "A shop, a workbench, a skill or a lock. Text: what it takes = what it gives, such as: wood 2, stone 1 = axe 1. For a lock write only: key 1 =",
               .fields = {{"reach", 2.5f, .1f, 100, false, "Meters from the player"},
                          {"times", -1, -1, 100000, true, "How often it works. -1: without an end"},
                          {"channel", 0, 0, 64, true, "On for a moment. For a lock it stays on. 0: none"}},
               .make = makeBehaviour<Code>,
               .text = true});
}
