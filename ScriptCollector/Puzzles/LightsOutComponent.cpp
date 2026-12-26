#include <engine/component.hpp>
#include <engine/math.hpp>
using namespace engine;
namespace {
struct Code : Behaviour {
    float next, reach;
    int channel;
    Color color;
    std::string name;
    std::vector<size_t> all;
    std::vector<char> lit;
    bool sent = false;
    explicit Code(const Component& c)
        : next(c.values.at("next")), reach(c.values.at("reach")), channel(int(c.values.at("channel"))), color{c.values.at("red"), c.values.at("green"), c.values.at("blue")}, name(c.text) {}
    void tell(bool now) {
        if (channel && now != sent)
            world->send(channel, sent = now);
    }
    void start() override {
        all = world->find(name);
        if (all.empty())
            throw std::runtime_error(name.empty() ? "write the name of the lamps" : "no object is named " + name);
        lit.assign(all.size(), 0);
    }
    void update(float) override {
        for (size_t i = 0; i < all.size(); i++)
            if (lit[i])
                world->tint(all[i], {color, .85f, 2});
        if (sent || !world->walker())
            return;
        size_t near = all.size();
        float least = reach;
        for (size_t i = 0; i < all.size(); i++)
            if (const float far = length(world->position(all[i]) - world->middle()); far < least)
                near = i, least = far;
        if (near == all.size() || !world->use(Act::Use, "Change", least))
            return;
        for (size_t i = 0; i < all.size(); i++)
            if (length(world->position(all[i]) - world->position(all[near])) < next)
                lit[i] = !lit[i];
        sound();
        tell(std::all_of(lit.begin(), lit.end(), [](char one) { return one != 0; }));
    }
    std::vector<float> save() const override {
        std::vector<float> out{float(sent)};
        for (char one : lit)
            out.push_back(float(one));
        return out;
    }
    void load(const std::vector<float>& v) override {
        for (size_t i = 0; i < all.size() && i + 1 < v.size(); i++)
            lit[i] = v[i + 1] > 0;
        tell(v.at(0) > 0);
    }
};
Script script({.name = "LightsOutComponent",
               .help = "E at one of some lamps changes it and those next to it. When all are on, the puzzle is done. Text: the name that all of them have",
               .fields = {{"next", 1.6f, .1f, 1000, false, "Meters to those that change with it"},
                          {"reach", 2, .1f, 100, false, "Meters from the player"},
                          {"red", 1, 0, 1, false, "Color"},
                          {"green", .85f, 0, 1, false, "Color"},
                          {"blue", .3f, 0, 1, false, "Color"},
                          {"channel", 1, 0, 64, true, "On when all are on"}},
               .make = makeBehaviour<Code>,
               .text = true, .names = true});
}
