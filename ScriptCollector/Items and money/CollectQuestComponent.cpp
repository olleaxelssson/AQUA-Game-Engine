#include <engine/component.hpp>
#include <engine/math.hpp>
using namespace engine;
namespace {
struct Code : Behaviour {
    float reach;
    int channel;
    std::string words;
    bool done = false;
    Deal deal;
    bool sent = false;
    explicit Code(const Component& c) : reach(c.values.at("reach")), channel(int(c.values.at("channel"))), words(c.text) {}
    float away() const { return world->walker() ? length(world->middle() - world->position(self)) : 1e9f; }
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
    }
    void update(float) override {
        const float far = away();
        if (far > reach || world->hidden().contains(self))
            return;
        const auto over = world->position(self) + Vec3{0, world->object(self).transform.scale.y / 2 + .5f, 0};
        if (done)
            return world->label(over, "Thank you!", {.7f, 1, .7f}, 22);
        std::string list = "Bring me ";
        for (size_t i = 0; i < deal.costs.size(); i++) {
            auto& [name, amount] = deal.costs[i];
            list += (i ? ", " : "") + name + " " + std::to_string(int(std::min(world->kept(name), amount))) + " of " + std::to_string(int(amount));
        }
        world->label(over, list, {1, .95f, .7f}, 22);
        if (deal.missing(*world).empty() && world->use(Act::Use, "Give", far))
            deal.make(*world), done = true, tell(true), sound();
    }
    std::vector<float> save() const override { return {float(done), float(sent)}; }
    void load(const std::vector<float>& v) override { done = v.at(0) > 0; tell(v.at(1) > 0); }
};
Script script({.name = "CollectQuestComponent",
               .help = "Somebody wants things from the player and gives something for them, once. Text: such as: wood 5 = coins 20",
               .fields = {{"reach", 2.5f, .1f, 100, false, "Meters from the player"},
                          {"channel", 0, 0, 64, true, "On when it is done. 0: none"}},
               .make = makeBehaviour<Code>,
               .text = true});
}
