#include <engine/component.hpp>
#include <engine/math.hpp>
using namespace engine;
namespace {
struct Code : Behaviour {
    float height, each, seconds;
    int channel;
    std::string name;
    float time = 0;
    std::vector<std::pair<size_t, Vec3>> all;
    explicit Code(const Component& c)
        : height(c.values.at("height")), each(c.values.at("each")), seconds(c.values.at("seconds")), channel(int(c.values.at("channel"))), name(c.text) {}
    void start() override {
        for (auto i : world->find(name)) {
            auto& o = world->object(i);
            if (o.body == Body::Dynamic || (o.body == Body::Fixed && o.components.empty()))
                throw std::runtime_error(name + " must have no body, or a static one and a component, so that it can move");
            all.push_back({i, o.transform.position});
        }
        if (all.empty())
            throw std::runtime_error(name.empty() ? "write the name of the steps" : "no object is named " + name);
    }
    void put() {
        for (size_t n = 0; n < all.size(); n++)
            world->move(all[n].first, all[n].second + Vec3{0, height * (ease((time - float(n) * each) / seconds) - 1), 0}, world->object(all[n].first).transform.rotation);
    }
    void update(float dt) override {
        time = std::clamp(time + (world->on(channel) ? dt : -dt), 0.f, each * float(all.size()) + seconds);
        put();
    }
    std::vector<float> save() const override { return {time}; }
    void load(const std::vector<float>& v) override { time = v.at(0); }
};
Script script({.name = "RisingStepsComponent",
               .help = "Brings up the objects with the name in the text, one after another, while a channel is on: stairs, stones in water or a bridge. They begin below their places",
               .fields = {{"height", 3, -1000, 1000, false, "Meters that they come up"},
                          {"each", .3f, 0, 600, false, "Seconds between two"},
                          {"seconds", .6f, .05f, 600, false, "For one of them"},
                          {"channel", 1, 1, 64, true, "While this channel is on"}},
               .make = makeBehaviour<Code>,
               .text = true, .names = true});
}
