#include <engine/component.hpp>
#include <engine/math.hpp>
using namespace engine;
namespace {
struct Code : Behaviour {
    float seconds, back;
    float part = 1, gone = 0;
    bool stands = false;
    Vec3 full;
    explicit Code(const Component& c) : seconds(c.values.at("seconds")), back(c.values.at("back")) {}
    void sound() {
        if (!world->object(self).sound.file.empty())
            world->play(self);
    }
    void start() override { full = world->object(self).transform.scale; }
    void touch(size_t other, bool begin) override {
        if (other == player)
            stands = begin;
    }
    void update(float dt) override {
        if (gone > 0) {
            if ((gone -= dt) <= 0)
                part = 1, world->resize(self, full), world->show(self, true);
            return;
        }
        if (!stands && part >= 1)
            return;
        part = std::clamp(part + (stands ? -dt : dt) / seconds, 0.f, 1.f);
        world->resize(self, {full.x * std::max(part, .05f), full.y, full.z * std::max(part, .05f)});
        if (part <= 0)
            gone = back, stands = false, sound(), world->show(self, false);
    }
    std::vector<float> save() const override { return {part, gone}; }
    void load(const std::vector<float>& v) override { part = v.at(0), gone = v.at(1); }
};
Script script({"ShrinkingPlatformComponent",
               "Gets smaller while the player stands on it, and goes away. It comes back later. Give it a Static body",
               {{"seconds", 2, .1f, 600, false, "Until it is gone"},
                {"back", 3, .1f, 3600, false, "Seconds until it is there again"}},
               ComponentType::Needs::Still,
               makeBehaviour<Code>});
}
