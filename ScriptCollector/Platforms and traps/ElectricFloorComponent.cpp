#include <engine/component.hpp>
#include <engine/math.hpp>
using namespace engine;
namespace {
struct Code : Behaviour {
    float safe, warns, on, damage;
    float time = 0;
    std::map<size_t, int> all;
    std::map<size_t, float> wait;
    explicit Code(const Component& c) : safe(c.values.at("safe")), warns(c.values.at("warns")), on(c.values.at("on")), damage(c.values.at("damage")) {}
    void sound() {
        if (!world->object(self).sound.file.empty())
            world->play(self);
    }
    void touch(size_t other, bool begin) override {
        if ((all[other] += begin ? 1 : -1) <= 0)
            all.erase(other);
    }
    void update(float dt) override {
        time = std::fmod(time + dt, safe + warns + on);
        if (time < safe)
            return;
        const bool power = time > safe + warns;
        if (power || std::fmod(time - safe, .2f) < .1f)
            world->tint(self, {{.5f, .8f, 1}, power ? .8f : .35f, power ? 2.5f : .5f});
        for (auto& [i, count] : all)
            if (float& left = wait[i]; power && (left -= dt) <= 0)
                left = .5f, world->hurt(i, damage, world->position(self)), sound();
    }
    std::vector<float> save() const override { return {time}; }
    void load(const std::vector<float>& v) override { time = v.at(0); }
};
Script script({"ElectricFloorComponent",
               "Blinks, and then hurts everybody who stands on it. After that it is safe for some time",
               {{"safe", 2, .1f, 600, false, "Seconds without power"},
                {"warns", .8f, 0, 600, false, "Seconds that it blinks first"},
                {"on", 1.2f, .05f, 600, false, "Seconds with power"},
                {"damage", 15, 0, 100000, false, "Health that it takes, twice each second"}},
               ComponentType::Needs::Solid,
               makeBehaviour<Code>});
}
