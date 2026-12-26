#include <engine/component.hpp>
#include <engine/math.hpp>
using namespace engine;
namespace {
struct Code : Behaviour {
    std::string name;
    float amount, goal;
    int channel, done;
    bool was = false, sent = false;
    explicit Code(const Component& c)
        : name(c.text), amount(c.values.at("amount")), goal(c.values.at("goal")), channel(int(c.values.at("channel"))), done(int(c.values.at("done"))) {}
    void start() override {
        if (name.empty())
            throw std::runtime_error("write the name of the number, for example score");
        world->keep(name, world->kept(name));
    }
    void update(float) override {
        const bool on = channel && world->on(channel);
        if (on && !was)
            world->keep(name, world->kept(name) + amount);
        was = on;
        if (done && !sent && world->kept(name) >= goal)
            world->send(done, sent = true);
    }
    std::vector<float> save() const override { return {float(was), float(sent)}; }
    void inspect(Values& v) override { v("was", was), v("sent", sent); }
    void load(const std::vector<float>& v) override {
        was = v.at(0) > 0;
        if (v.at(1) > 0 && done)
            world->send(done, sent = true);
    }
};
Script script({.name = "CounterComponent",
               .help = "Counts: a score, kills or keys. Text: the name of the number, such as score. A Text with {score} shows it",
               .fields = {{"channel", 1, 0, 64, true, "Counts each time this channel goes on. 0: it only watches the number"},
                          {"amount", 1, -100000, 100000, false, "How much each time"},
                          {"goal", 10, -100000, 1000000, false, "Then it turns on the channel done"},
                          {"done", 0, 0, 64, true, "On when the number reaches the goal. 0: none"}},
               .make = makeBehaviour<Code>,
               .text = true});
}
