#include <engine/component.hpp>
#include <engine/flat.hpp>
#include <engine/math.hpp>
using namespace engine;
namespace {
struct Code : Behaviour {
    float window, reach, damage, stun, again, left = 0, wait = 0;
    bool was = true;
    std::map<size_t, float> still;
    explicit Code(const Component& c)
        : window(c.values.at("window")), reach(c.values.at("reach")), damage(c.values.at("damage")), stun(c.values.at("stun")), again(c.values.at("again")) {}
    void blocked(float, Vec3 from) override {
        if (left <= 0)
            return;
        left = 0, wait = 0;
        world->shake(.12f), world->rumble(1, 1);
        if (!world->object(self).sound.file.empty())
            world->play(self);
        for (auto& [i, far] : world->around(from, .6f)) {
            if (i == self || !findComponent(world->object(i), "HealthComponent"))
                continue;
            struck = i;
            break;
        }
    }
    std::optional<size_t> struck;
    void update(float dt) override {
        const bool down = world->held(Act::Aim), press = !std::exchange(was, down) && down;
        left -= dt, wait -= dt;
        for (auto it = still.begin(); it != still.end();)
            if ((it->second -= dt) > 0)
                world->pace(it->first, 0), world->tint(it->first, {{1, 1, 1}, .3f, .4f}), ++it;
            else
                it = still.erase(it);
        if (!world->walker())
            return;
        if (const auto i = std::exchange(struck, {}); i && length(world->position(*i) - world->middle()) <= reach + 1) {
            still[*i] = stun;
            if (damage > 0)
                world->hurt(*i, damage, world->middle());
        }
        if (press && wait <= 0)
            left = window, wait = again;
        if (left > 0)
            world->protect();
    }
};
Script script({"ParryDeflectComponent",
               "Press the right mouse button just before a hit: it does nothing, and the one who hit is hurt and stands still. Use it with HealthComponent",
               {{"window", .25f, .02f, 5, false, "Seconds in which a hit does nothing"},
                {"reach", 3, .1f, 100, false, "Meters. Only one who is this near is hurt"},
                {"damage", 25, 0, 100000, false, "Health that it takes from the other one"},
                {"stun", 1.2f, 0, 60, false, "Seconds that the other one stands still"},
                {"again", .7f, 0, 60, false, "Seconds until the next try"}},
               ComponentType::Needs::Nothing,
               makeBehaviour<Code>});
}
