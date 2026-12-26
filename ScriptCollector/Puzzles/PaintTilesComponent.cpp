#include <engine/component.hpp>
#include <engine/math.hpp>
using namespace engine;
namespace {
struct Code : Behaviour {
    int channel;
    bool wipes;
    Color color;
    std::string name;
    std::vector<size_t> all;
    std::set<size_t> done, under;
    bool sent = false;
    explicit Code(const Component& c)
        : channel(int(c.values.at("channel"))), wipes(c.values.at("wipes") > 0), color{c.values.at("red"), c.values.at("green"), c.values.at("blue")}, name(c.text) {}
    void tell(bool now) {
        if (channel && now != sent)
            world->send(channel, sent = now);
    }
    void start() override {
        all = world->find(name);
        if (all.empty())
            throw std::runtime_error(name.empty() ? "write the name of the tiles" : "no object is named " + name);
    }
    void update(float) override {
        if (world->walker() && !sent) {
            std::set<size_t> now;
            for (auto& [i, far] : world->around(world->walker()->feet(), .12f))
                if (std::find(all.begin(), all.end(), i) != all.end())
                    now.insert(i);
            for (auto i : now)
                if (!under.contains(i)) {
                    sound();
                    if (!done.insert(i).second && wipes)
                        done.erase(i);
                }
            under = now;
        }
        for (auto i : done)
            world->tint(i, {color, .75f, .5f});
        tell(done.size() == all.size());
    }
    std::vector<float> save() const override {
        std::vector<float> out{float(sent)};
        for (auto i : all)
            out.push_back(float(done.contains(i) + 2 * under.contains(i)));
        return out;
    }
    void load(const std::vector<float>& v) override {
        for (size_t i = 0; i < all.size() && i + 1 < v.size(); i++)
            for (auto& [set, bit] : {std::pair(&done, 1), std::pair(&under, 2)})
                if (int(v[i + 1]) & bit)
                    set->insert(all[i]);
        tell(v.at(0) > 0);
    }
};
Script script({.name = "PaintTilesComponent",
               .help = "Each object with the name in the text gets a color when the player steps on it. When all have it, the puzzle is done",
               .fields = {{"wipes", 0, 0, 1, true, "A second step takes the color away again"},
                          {"red", .3f, 0, 1, false, "Color"},
                          {"green", .75f, 0, 1, false, "Color"},
                          {"blue", 1, 0, 1, false, "Color"},
                          {"channel", 1, 0, 64, true, "On when all have the color"}},
               .make = makeBehaviour<Code>,
               .text = true, .names = true});
}
