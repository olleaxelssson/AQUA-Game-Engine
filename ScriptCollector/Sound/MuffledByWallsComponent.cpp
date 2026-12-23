#include <engine/component.hpp>
#include <engine/math.hpp>
using namespace engine;
namespace {
struct Code : Behaviour {
    float behind, fade;
    float now = 1;
    explicit Code(const Component& c) : behind(c.values.at("behind")), fade(c.values.at("fade")) {}
    void start() override {
        if (auto& s = world->object(self).sound; s.file.empty() || !s.loop)
            throw std::runtime_error("give the object a Sound with Loop");
    }
    void update(float dt) override {
        if (!world->walker())
            return;
        const auto from = world->middle(), way = world->position(self) - from;
        const float far = length(way), before = now;
        const auto hit = far > .1f ? world->physics().raycast(from, way, far) : std::nullopt;
        const float to = hit && hit->object != self ? behind : 1;
        now += std::clamp(to - now, -dt / fade, dt / fade);
        if (now != before)
            world->loudness(self, now);
    }
};
Script script({"MuffledByWallsComponent",
               "The sound of this object is quiet while a wall is between it and the player. The Sound has Loop",
               {{"behind", .25f, 0, 1, false, "The volume behind a wall"},
                {"fade", .3f, .01f, 60, false, "Seconds to change"}},
               ComponentType::Needs::Nothing,
               makeBehaviour<Code>});
}
