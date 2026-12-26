#include <engine/component.hpp>
#include <engine/math.hpp>
using namespace engine;
namespace {
struct Code : Behaviour {
    float reach;
    int channel;
    bool takes;
    std::string name;
    std::vector<size_t> all;
    std::set<size_t> found;
    float left = 0;
    bool sent = false;
    explicit Code(const Component& c) : reach(c.values.at("reach")), channel(int(c.values.at("channel"))), takes(c.values.at("takes") > 0), name(c.text) {}
    void tell(bool now) {
        if (channel && now != sent)
            world->send(channel, sent = now);
    }
    void start() override {
        all = world->find(name);
        if (all.empty())
            throw std::runtime_error(name.empty() ? "write the name of the things to find" : "no object is named " + name);
    }
    void update(float dt) override {
        if (left > 0)
            left -= dt, world->hint(std::to_string(found.size()) + " of " + std::to_string(all.size()) + " found", 50);
        for (auto i : found)
            if (!takes)
                world->tint(i, {{1, .9f, .4f}, .4f, .8f});
        if (sent || !world->walker())
            return;
        std::optional<size_t> near;
        float least = reach;
        for (auto i : all)
            if (const float far = length(world->position(i) - world->middle()); far < least && !found.contains(i))
                near = i, least = far;
        if (!near || !world->use(Act::Use, "Take", least))
            return;
        found.insert(*near), left = 3, sound();
        if (takes)
            world->show(*near, false);
        tell(found.size() == all.size());
    }
    std::vector<float> save() const override {
        std::vector<float> out{float(sent)};
        for (auto i : all)
            out.push_back(float(found.contains(i)));
        return out;
    }
    void load(const std::vector<float>& v) override {
        for (size_t i = 0; i < all.size() && i + 1 < v.size(); i++)
            if (v[i + 1] > 0)
                found.insert(all[i]);
        tell(v.at(0) > 0);
    }
};
Script script({.name = "HiddenObjectHuntComponent",
               .help = "The player looks for all objects with the name in the text and takes them with E. It shows how many are left to find",
               .fields = {{"reach", 1.8f, .1f, 100, false, "Meters from the player"},
                          {"takes", 1, 0, 1, true, "A found object goes away. Else it shines"},
                          {"channel", 1, 0, 64, true, "On when all are found"}},
               .make = makeBehaviour<Code>,
               .text = true, .names = true});
}
