#include <engine/component.hpp>
#include <engine/math.hpp>
using namespace engine;
namespace {
struct Code : Behaviour {
    float least;
    int kind, channel;
    bool sent = false;
    explicit Code(const Component& c) : least(c.values.at("least")), kind(int(c.values.at("kind"))), channel(int(c.values.at("channel"))) {}
    void tell(bool now) {
        if (channel && now != sent)
            world->send(channel, sent = now);
    }
    void update(float) override {
        const auto& air = world->air();
        tell((kind != 1 && std::max(air.rain, air.lastRain) >= least) || (kind != 0 && std::max(air.snow, air.lastSnow) >= least));
    }
};
Script script({"WeatherSensorComponent",
               "On while it rains or snows. The level needs a Weather",
               {{"kind", 2, 0, 2, true, "What it notices", "Rain\0Snow\0Both\0"},
                {"least", .1f, .01f, 1, false, "How strong it must be"},
                {"channel", 1, 0, 64, true, "On in that weather"}},
               ComponentType::Needs::Nothing,
               makeBehaviour<Code>});
}
