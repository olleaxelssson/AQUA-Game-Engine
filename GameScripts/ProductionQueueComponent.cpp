#include <engine/component.hpp>
#include <engine/math.hpp>
using namespace engine;
namespace {
struct Code : Behaviour {
    float every, most, done = 0;
    int channel;
    bool bar;
    std::string words;
    Deal deal;
    explicit Code(const Component& c) : every(c.values.at("every")), most(c.values.at("most")), channel(int(c.values.at("channel"))), bar(c.values.at("bar") > 0), words(c.text) {}
    void start() override {
        deal = Deal::read(words);
        for (auto* list : {&deal.costs, &deal.gives})
            for (auto& [name, n] : *list)
                world->keep(name, world->kept(name));
    }
    void update(float dt) override {
        if (world->hidden().contains(self) || (channel && !world->on(channel)) || !deal.missing(*world).empty())
            return;
        if (most > 0 && std::any_of(deal.gives.begin(), deal.gives.end(), [&](auto& g) { return world->kept(g.first) + g.second > most; }))
            return;
        done += dt;
        if (bar)
            world->bar(world->position(self) + Vec3{0, world->object(self).transform.scale.y / 2 + .4f, 0}, done / every, {.4f, .75f, 1});
        if (done < every)
            return;
        done = 0, deal.make(*world);
    }
    std::vector<float> save() const override { return {done}; }
    void inspect(Values& v) override { v("done", done); }
    void load(const std::vector<float>& v) override { done = v.at(0); }
};
Script script({.name = "ProductionQueueComponent",
               .help = "Makes something again and again by itself. Text: wood 2 = plank 1. For taxes or a well: = coins 5",
               .fields = {{"every", 5, .05f, 100000, false, "Seconds for one time"},
                          {"most", 0, 0, 1000000, false, "It stops at this number. 0: never"},
                          {"channel", 0, 0, 64, true, "Only while this channel is on, such as that of PowerGridComponent. 0: always"},
                          {"bar", 1, 0, 1, true, "A bar over it shows how far it is"}},
               .make = makeBehaviour<Code>,
               .text = true});
}
