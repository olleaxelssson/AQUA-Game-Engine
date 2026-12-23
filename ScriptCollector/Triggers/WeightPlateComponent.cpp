#include <engine/component.hpp>
#include <engine/math.hpp>
using namespace engine;
namespace {
struct Code : Behaviour {
    float mass, player;
    int channel;
    std::map<size_t, int> all;
    bool sent = false;
    explicit Code(const Component& c) : mass(c.values.at("mass")), player(c.values.at("player")), channel(int(c.values.at("channel"))) {}
    void sound() {
        if (!world->object(self).sound.file.empty())
            world->play(self);
    }
    void tell(bool now) {
        if (channel && now != sent)
            world->send(channel, sent = now);
    }
    void touch(size_t other, bool begin) override {
        if ((all[other] += begin ? 1 : -1) <= 0)
            all.erase(other);
    }
    void update(float) override {
        float sum = 0;
        for (auto& [i, count] : all)
            sum += i == engine::player ? player : world->object(i).body == Body::Dynamic ? world->object(i).mass : 0;
        if (sum >= mass && !sent)
            sound();
        tell(sum >= mass);
    }
};
Script script({"WeightPlateComponent",
               "On while enough weight lies on it. The mass of the dynamic objects counts, and that of the player",
               {{"mass", 5, .01f, 100000, false, "Kilogram that it needs"},
                {"player", 70, 0, 1000, false, "Kilogram of the player"},
                {"channel", 1, 0, 64, true, "On while there is enough weight"}},
               ComponentType::Needs::Solid,
               makeBehaviour<Code>});
}
