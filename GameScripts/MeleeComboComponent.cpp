#include <engine/component.hpp>
#include <engine/math.hpp>
using namespace engine;
namespace {
struct Code : Behaviour {
    float damage, reach, angle, every, behind, left = 0, since = 1000;
    int combo, hits = 0;
    bool was = true, asked = false;
    explicit Code(const Component& c)
        : damage(c.values.at("damage")), reach(c.values.at("reach")), angle(c.values.at("angle") * pi / 360), every(c.values.at("every")), behind(c.values.at("behind")), combo(int(c.values.at("combo"))) {}
    void update(float dt) override {
        const bool down = world->held(Act::Attack), press = !std::exchange(was, down) && down;
        left -= dt, since += dt;
        asked = (asked || press) && world->walker();
        if (!asked || left > 0)
            return;
        asked = false, left = every;
        hits = since < every + .5f ? hits + 1 : 1;
        since = 0;
        const bool strong = combo > 1 && hits % combo == 0;
        const auto from = world->middle(), look = unit(world->ground(world->aim()));
        bool any = false;
        for (auto& [i, far] : world->around(from, reach)) {
            const auto way = world->ground(world->position(i) - from);
            if (i == self || i == world->riding() || (far > .3f && dot(unit(way, look), look) < std::cos(angle)))
                continue;
            if (auto wall = far > .05f ? world->physics().raycast(from, world->position(i) - from, reach + .5f) : std::nullopt;
                wall && wall->object != i && wall->distance < far - .05f && world->object(wall->object).body == Body::Fixed)
                continue;
            const auto m = world->pose(i);
            const bool back = world->plane() == Plane::None && behind != 1 && dot(unit(flat({m.m[8], 0, m.m[10]})), look) > .5f;
            world->hurt(i, damage * (strong ? 2 : 1) * (back ? behind : 1), from), any = true;
            if (auto& o = world->object(i); o.body == Body::Dynamic)
                world->physics().impulse(i, look * (o.mass * (strong ? 5.f : 2.5f)));
        }
        if (any)
            world->shake(strong ? .1f : .04f);
        if (!world->object(self).sound.file.empty())
            world->play(self);
    }
};
Script script({"MeleeComboComponent",
               "The player hits all that is near and ahead with the left mouse button. Add a Clip on the attack key for the picture",
               {{"damage", 25, 0, 100000, false, "Health that one hit takes"},
                {"reach", 1.8f, .1f, 100, false, "Meters"},
                {"angle", 110, 1, 360, false, "Degrees from side to side"},
                {"every", .4f, .02f, 60, false, "Seconds between two hits"},
                {"behind", 1, 1, 100, false, "Times the damage from behind"},
                {"combo", 3, 1, 100, true, "Each hit with this number in a row counts twice. 1: never"}},
               ComponentType::Needs::Nothing,
               makeBehaviour<Code>});
}
