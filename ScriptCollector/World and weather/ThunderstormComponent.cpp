#include <engine/component.hpp>
#include <engine/math.hpp>
using namespace engine;
namespace {
struct Code : Behaviour {
    float rain, wind, every, fade;
    int channel;
    float part = 0, wait = 4, left = 0, thunder = -1, time = 0;
    std::minstd_rand random{std::random_device{}()};
    explicit Code(const Component& c)
        : rain(c.values.at("rain")), wind(c.values.at("wind")), every(c.values.at("every")), fade(c.values.at("fade")), channel(int(c.values.at("channel"))) {}
    float any(float low, float high) {
        return low + (high - low) * float(random() % 10001) / 10000;
    }
    bool on() const { return !channel || world->on(channel); }
    void sound() {
        if (!world->object(self).sound.file.empty())
            world->play(self);
    }
    void update(float dt) override {
        part = std::clamp(part + (on() ? dt : -dt) / fade, 0.f, 1.f), time += dt;
        if (part <= 0)
            return;
        auto& air = world->air();
        air.rain = std::max(air.rain, rain * part), air.clouds = std::max(air.clouds, part);
        world->mood(1 - .35f * part, .004f * part);
        if ((wait -= dt * part) <= 0)
            wait = every * any(.4f, 1.6f), left = .4f, thunder = any(.3f, 2.5f);
        if (left > 0)
            left -= dt, world->mood(left > .28f || left < .12f ? 3.5f : 1.f, 0);
        if (thunder >= 0 && (thunder -= dt) < 0)
            sound(), world->shake(.03f);
        const float gust = wind * part * std::max(0.f, .5f + .5f * std::sin(time * .7f) + .4f * std::sin(time * 2.1f));
        for (size_t i = 0; wind > 0 && i < world->size(); i++)
            if (auto& o = world->object(i); o.body == Body::Dynamic && !world->hidden().contains(i))
                world->physics().impulse(i, {gust * std::min(o.mass, 5.f) * dt, 0, 0});
    }
    std::vector<float> save() const override { return {part}; }
    void load(const std::vector<float>& v) override { part = v.at(0); }
};
Script script({"ThunderstormComponent",
               "Dark clouds, rain, wind on dynamic objects and lightning, while a channel is on. A sound of this object is the thunder",
               {{"rain", 1, 0, 1, false, "How much"},
                {"wind", 3, 0, 200, false, "Meters per second that light objects get faster, each second"},
                {"every", 9, .5f, 3600, false, "Seconds between two flashes, about"},
                {"fade", 6, .1f, 600, false, "Seconds to come and go"},
                {"channel", 0, 0, 64, true, "Only while this channel is on. 0: always"}},
               ComponentType::Needs::Nothing,
               makeBehaviour<Code>});
}
