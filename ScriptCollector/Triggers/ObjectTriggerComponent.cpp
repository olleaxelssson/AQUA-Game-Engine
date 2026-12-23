#include <engine/component.hpp>
#include <engine/math.hpp>
using namespace engine;
namespace {
struct Code : Behaviour {
    int channel;
    bool stays, takes;
    std::vector<std::string> names;
    std::set<size_t> all;
    std::vector<size_t> gone;
    bool sent = false;
    explicit Code(const Component& c)
        : channel(int(c.values.at("channel"))), stays(c.values.at("stays") > 0), takes(c.values.at("takes") > 0), names(splitNames(c.text)) {}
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
    }
    void touch(size_t other, bool begin) override {
        if (other == player || std::find(names.begin(), names.end(), world->object(other).name) == names.end())
            return;
        if (begin && takes)
            gone.push_back(other);
        if (begin)
            all.insert(other);
        else
            all.erase(other);
    }
    void update(float) override {
        for (auto i : std::exchange(gone, {}))
            world->show(i, false);
        if (!all.empty() && !sent)
            sound();
        if (!stays || !sent)
            tell(!all.empty());
    }
    std::vector<float> save() const override { return {float(sent)}; }
    void load(const std::vector<float>& v) override { tell(v.at(0) > 0); }
};
Script script({.name = "ObjectTriggerComponent",
               .help = "On while an object with a name in the text touches it: a key stone, a ball in a goal or a cart at its station",
               .fields = {{"stays", 0, 0, 1, true, "It stays on after the first one"},
                          {"takes", 0, 0, 1, true, "That object goes away"},
                          {"channel", 1, 0, 64, true, "On while it touches"}},
               .needs = ComponentType::Needs::Solid,
               .make = makeBehaviour<Code>,
               .text = true});
}
