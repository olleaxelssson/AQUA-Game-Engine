#include <engine/component.hpp>
#include <engine/math.hpp>
using namespace engine;
namespace {
struct Code : Behaviour {
    float reach;
    int channel;
    std::string words;
    std::vector<size_t> all;
    Deal deal;
    bool sent = false;
    explicit Code(const Component& c) : reach(c.values.at("reach")), channel(int(c.values.at("channel"))), words(c.text) {}
    void sound() {
        if (!world->object(self).sound.file.empty())
            world->play(self);
    }
    void tell(bool now) {
        if (channel && now != sent)
            world->send(channel, sent = now);
    }
    void start() override {
        if (words.empty())
            throw std::runtime_error("write the words");
        deal = Deal::read(words);
        all = world->find(deal.costs.at(0).first);
        if (all.empty())
            throw std::runtime_error("no object is named " + deal.costs[0].first);
    }
    void update(float) override {
        const auto at = world->position(self);
        for (auto i : all)
            if (!world->hidden().contains(i) && length(world->position(i) - at) < reach) {
                world->show(i, false), sound();
                for (auto& [name, amount] : deal.gives)
                    world->keep(name, world->kept(name) + amount);
            }
        tell(std::all_of(all.begin(), all.end(), [&](size_t i) { return world->hidden().contains(i); }));
    }
    std::vector<float> save() const override { return {float(sent)}; }
    void load(const std::vector<float>& v) override { tell(v.at(0) > 0); }
};
Script script({.name = "DeliveryPointComponent",
               .help = "An object with the name in the text that comes here goes away and gives something. Text: such as: Crate = coins 10",
               .fields = {{"reach", 1.5f, .1f, 1000, false, "Meters"},
                          {"channel", 0, 0, 64, true, "On when all of them were here. 0: none"}},
               .make = makeBehaviour<Code>,
               .text = true});
}
