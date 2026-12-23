#include <engine/component.hpp>
#include <engine/math.hpp>
using namespace engine;
namespace {
struct Code : Behaviour {
    float value;
    int kind, channel;
    std::string name;
    bool was = false;
    explicit Code(const Component& c) : value(c.values.at("value")), kind(int(c.values.at("kind"))), channel(int(c.values.at("channel"))), name(c.text) {}
    void sound() {
        if (!world->object(self).sound.file.empty())
            world->play(self);
    }
    bool went() {
        const bool now = world->on(channel);
        return now != std::exchange(was, now) && now;
    }
    void start() override {
        if (name.empty())
            throw std::runtime_error("write the name of the number");
    }
    void update(float) override {
        if (!went())
            return;
        const float now = world->kept(name);
        world->keep(name, kind == 0 ? now + value : kind == 1 ? value : now * value), sound();
    }
    std::vector<float> save() const override { return {float(was)}; }
    void load(const std::vector<float>& v) override { was = v.at(0) > 0; }
};
Script script({.name = "ChangeNumberComponent",
               .help = "Changes a kept number when a channel goes on: points, a level or a price. Text: the name of the number",
               .fields = {{"kind", 0, 0, 2, true, "What it does", "Add\0Set to\0Times\0"},
                          {"value", 1, -1000000, 1000000, false, "The other number"},
                          {"channel", 1, 1, 64, true, "When this channel goes on"}},
               .make = makeBehaviour<Code>,
               .text = true});
}
