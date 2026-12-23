#include <engine/component.hpp>
#include <engine/math.hpp>
using namespace engine;
namespace {
struct Code : Behaviour {
    int channel;
    bool stays;
    bool struck = false;
    bool sent = false;
    explicit Code(const Component& c) : channel(int(c.values.at("channel"))), stays(c.values.at("stays") > 0) {}
    void sound() {
        if (!world->object(self).sound.file.empty())
            world->play(self);
    }
    void tell(bool now) {
        if (channel && now != sent)
            world->send(channel, sent = now);
    }
    void hurt(size_t who, float amount, Vec3) override {
        if (who == self && amount > 0)
            struck = true;
    }
    void update(float) override {
        if (!std::exchange(struck, false) || (stays && sent))
            return;
        sound(), tell(!sent);
    }
    std::vector<float> save() const override { return {float(sent)}; }
    void load(const std::vector<float>& v) override { tell(v.at(0) > 0); }
};
Script script({"HitSwitchComponent",
               "Each hit turns it on or off: a target, a gong or a crystal",
               {{"stays", 0, 0, 1, true, "It stays on after the first hit"},
                {"channel", 1, 0, 64, true, "On after a hit, off after the next"}},
               ComponentType::Needs::Nothing,
               makeBehaviour<Code>});
}
