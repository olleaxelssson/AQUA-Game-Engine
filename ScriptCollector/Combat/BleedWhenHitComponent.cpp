#include <engine/component.hpp>
#include <engine/math.hpp>
using namespace engine;
namespace {
struct Code : Behaviour {
    float part, seconds;
    float left = 0, each = 0, wait = 0;
    bool mine = false;
    Vec3 origin;
    explicit Code(const Component& c) : part(c.values.at("part")), seconds(c.values.at("seconds")) {}
    void hurt(size_t who, float amount, Vec3 from) override {
        if (who != self || amount <= 0)
            return;
        if (mine && amount == each)
            return void(mine = false);
        left = seconds, each = amount * part / seconds * .5f, wait = .5f, origin = from;
    }
    void update(float dt) override {
        mine = false;
        if (left <= 0 || world->hidden().contains(self))
            return;
        left -= dt;
        if ((wait -= dt) <= 0)
            wait = .5f, mine = true, world->hurt(self, each, origin);
    }
};
Script script({"BleedWhenHitComponent",
               "A hit goes on hurting this object for some time. Use it with HealthComponent for This object",
               {{"part", .5f, 0, 10, false, "Times the damage of the hit, in all"},
                {"seconds", 3, .5f, 600, false, "How long"}},
               ComponentType::Needs::Nothing,
               makeBehaviour<Code>});
}
