#include <engine/component.hpp>
#include <engine/math.hpp>
using namespace engine;
namespace {
struct Code : Behaviour {
    float reach;
    int channel;
    std::vector<std::string> names;
    std::vector<size_t> all;
    size_t done = 0;
    float wrong = 0;
    bool sent = false;
    explicit Code(const Component& c) : reach(c.values.at("reach")), channel(int(c.values.at("channel"))), names(splitNames(c.text)) {}
    void sound() {
        if (!world->object(self).sound.file.empty())
            world->play(self);
    }
    void tell(bool now) {
        if (channel && now != sent)
            world->send(channel, sent = now);
    }
    void start() override {
        if (names.empty())
            throw std::runtime_error("write the names of the objects");
        for (auto& name : names) {
            const auto found = world->find(name);
            if (found.empty())
                throw std::runtime_error("no object is named " + name);
            all.push_back(found[0]);
        }
    }
    void update(float dt) override {
        wrong -= dt;
        for (size_t i = 0; i < all.size(); i++)
            if (wrong > 0 || i < done)
                world->tint(all[i], {wrong > 0 ? Color{1, .15f, .1f} : Color{.3f, 1, .45f}, .6f, .8f});
        if (done >= all.size() || !world->walker())
            return;
        size_t near = all.size();
        float least = reach;
        for (size_t i = done; i < all.size(); i++)
            if (const float far = length(world->position(all[i]) - world->middle()); far < least)
                near = i, least = far;
        if (near == all.size() || !world->use(Act::Use, "Press", least))
            return;
        if (near == done)
            done++, sound();
        else
            done = 0, wrong = .7f;
        tell(done >= all.size());
    }
    std::vector<float> save() const override { return {float(done), float(sent)}; }
    void load(const std::vector<float>& v) override { done = size_t(v.at(0)); tell(v.at(1) > 0); }
};
Script script({.name = "OrderButtonsComponent",
               .help = "The player must press some objects with E in the right order. A wrong one begins anew. Text: their names in that order, such as: Red, Blue, Green",
               .fields = {{"reach", 2, .1f, 100, false, "Meters from the player"},
                          {"channel", 1, 0, 64, true, "On when the order was right"}},
               .make = makeBehaviour<Code>,
               .text = true});
}
