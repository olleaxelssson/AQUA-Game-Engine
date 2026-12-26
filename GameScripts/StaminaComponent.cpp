#include <engine/component.hpp>
#include <engine/math.hpp>
using namespace engine;
namespace {
struct Code : Behaviour {
    float seconds, rest;
    bool tired = false;
    std::optional<Vec3> last;
    explicit Code(const Component& c) : seconds(c.values.at("seconds")), rest(c.values.at("rest")) {}
    void start() override {
        if (world->plane() != Plane::None)
            throw std::runtime_error("it is for 3D levels");
        world->keep("stamina", world->kept("stamina", 100));
    }
    void update(float dt) override {
        if (!world->walker())
            return;
        const auto at = world->walker()->feet();
        const auto how = world->stride();
        const bool runs = last && length(world->way()) > how.speed * 1.05f && length(flat(at - *last)) > how.speed * .5f * dt;
        last = at;
        const float now = std::clamp(world->kept("stamina") + (runs ? -100 / seconds : 100 / rest) * dt, 0.f, 100.f);
        tired = now <= 0 || (tired && now < 30);
        world->keep("stamina", now);
        if (tired && how.run > how.speed)
            world->boost({1, how.speed / how.run, 1, 1});
    }
    std::vector<float> save() const override { return {float(tired)}; }
    void inspect(Values& v) override { v("tired", tired); }
    void load(const std::vector<float>& v) override { tired = v.at(0) > 0; }
};
Script script({"StaminaComponent",
               "The player gets tired from running, and must rest. A Text with {stamina} shows it, from 0 to 100",
               {{"seconds", 5, .1f, 3600, false, "How long the player can run"},
                {"rest", 4, .1f, 3600, false, "Seconds to rest from 0 to 100"}},
               ComponentType::Needs::Nothing,
               makeBehaviour<Code>});
}
