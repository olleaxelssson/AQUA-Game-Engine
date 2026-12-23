#include <engine/component.hpp>
#include <engine/math.hpp>
using namespace engine;
namespace {
struct Code : Behaviour {
    float least, most, fade, rains;
    bool snows;
    float left = 0, clouds = 0, rain = 0, nextClouds = 0, nextRain = 0;
    std::minstd_rand random{std::random_device{}()};
    explicit Code(const Component& c)
        : least(c.values.at("least")), most(c.values.at("most")), fade(c.values.at("fade")), rains(c.values.at("rains")), snows(c.values.at("snows") > 0) {}
    float any(float low, float high) {
        return low + (high - low) * float(random() % 10001) / 10000;
    }
    void update(float dt) override {
        if ((left -= dt) <= 0) {
            left = any(std::min(least, most), std::max(least, most)) * 60;
            const float dice = any(0, 100);
            nextRain = dice < rains ? any(.3f, 1) : 0, nextClouds = nextRain > 0 ? any(.7f, 1) : any(0, .7f);
        }
        clouds += std::clamp(nextClouds - clouds, -dt / fade, dt / fade);
        rain += std::clamp(nextRain - rain, -dt / fade, dt / fade);
        auto& air = world->air();
        air.clouds = std::max(air.clouds, clouds);
        (snows ? air.snow : air.rain) = std::max(snows ? air.snow : air.rain, rain);
    }
    std::vector<float> save() const override { return {left, clouds, rain, nextClouds, nextRain}; }
    void load(const std::vector<float>& v) override { left = v.at(0), clouds = v.at(1), rain = v.at(2), nextClouds = v.at(3), nextRain = v.at(4); }
};
Script script({"RandomWeatherComponent",
               "The weather changes by itself between clear, clouds and rain, or snow",
               {{"least", 1, .02f, 1000, false, "Minutes of the same weather, at the least"},
                {"most", 4, .02f, 1000, false, "Minutes of the same weather, at the most"},
                {"fade", 15, .1f, 600, false, "Seconds until the next one is there"},
                {"rains", 35, 0, 100, false, "Percent of the time with rain"},
                {"snows", 0, 0, 1, true, "Snow in place of rain"}},
               ComponentType::Needs::Nothing,
               makeBehaviour<Code>});
}
