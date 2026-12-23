#include <engine/component.hpp>
#include <engine/math.hpp>
using namespace engine;
namespace {
struct Code : Behaviour {
    int channel;
    bool stays;
    std::vector<std::string> names;
    std::vector<size_t> all;
    bool sent = false;
    explicit Code(const Component& c) : channel(int(c.values.at("channel"))), stays(c.values.at("stays") > 0), names(splitNames(c.text)) {}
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
        for (auto& name : names)
            for (auto i : world->find(name))
                all.push_back(i);
        if (all.empty())
            throw std::runtime_error("no object has this name");
    }
    void update(float) override {
        if (sent && stays)
            return;
        const bool gone = std::all_of(all.begin(), all.end(), [&](size_t i) { return world->hidden().contains(i); });
        if (gone && !sent)
            sound();
        tell(gone);
    }
    std::vector<float> save() const override { return {float(sent)}; }
    void load(const std::vector<float>& v) override { tell(v.at(0) > 0); }
};
Script script({.name = "AllDefeatedComponent",
               .help = "Turns a channel on when all objects with the names in the text are gone: a door after a fight. Text: such as Enemy, Boss",
               .fields = {{"channel", 1, 0, 64, true, "On when they are gone"},
                          {"stays", 1, 0, 1, true, "It stays on when one of them comes back"}},
               .make = makeBehaviour<Code>,
               .text = true});
}
