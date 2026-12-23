#include <engine/component.hpp>
#include <engine/math.hpp>
using namespace engine;
namespace {
struct Code : Behaviour {
    float points;
    int hits, channel;
    std::string name;
    int struck = 0, more = 0;
    bool sent = false;
    explicit Code(const Component& c) : points(c.values.at("points")), hits(int(c.values.at("hits"))), channel(int(c.values.at("channel"))), name(c.text) {}
    void sound() {
        if (!world->object(self).sound.file.empty())
            world->play(self);
    }
    void tell(bool now) {
        if (channel && now != sent)
            world->send(channel, sent = now);
    }
    void touch(size_t other, bool begin) override {
        if (begin && other != player && world->object(other).body == Body::Dynamic)
            more++;
    }
    void update(float) override {
        if (more == 0 || struck >= hits)
            return;
        struck += std::exchange(more, 0), sound();
        if (struck < hits)
            return world->tint(self, {{1, 1, 1}, .5f, 1});
        if (!name.empty())
            world->keep(name, world->kept(name) + points);
        world->show(self, false), tell(true);
    }
    std::vector<float> save() const override { return {float(struck), float(sent)}; }
    void load(const std::vector<float>& v) override { struck = int(v.at(0)); tell(v.at(1) > 0); }
};
Script script({.name = "BreakableBrickComponent",
               .help = "Goes away after some hits of a dynamic object: a brick game. Text: the name of the number for the points, such as score",
               .fields = {{"hits", 1, 1, 1000, true, "How many"},
                          {"points", 10, -100000, 100000, false, "For the last hit"},
                          {"channel", 0, 0, 64, true, "On when it is gone. 0: none"}},
               .needs = ComponentType::Needs::Solid,
               .make = makeBehaviour<Code>,
               .text = true});
}
