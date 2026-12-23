#include <engine/component.hpp>
#include <engine/math.hpp>
using namespace engine;
namespace {
struct Code : Behaviour {
    float reach, again, wait = 0;
    bool was = true;
    explicit Code(const Component& c) : reach(c.values.at("reach")), again(c.values.at("again")) {}
    void start() override {
        if (world->plane() != Plane::None)
            throw std::runtime_error("it is for 3D levels");
    }
    std::optional<Vec3> room(Vec3 at) const {
        auto& sim = world->physics();
        const auto floor = sim.raycast(at, {0, -1, 0}, 1.4f);
        const auto feet = floor ? floor->point + Vec3{0, .02f, 0} : at - Vec3{0, .9f, 0};
        if (sim.raycast(feet + Vec3{0, .1f, 0}, {0, 1, 0}, 1.7f))
            return {};
        for (int i = 0; i < 8; i++)
            if (sim.raycast(feet + Vec3{0, .9f, 0}, heading(float(i) * pi / 4), .35f))
                return {};
        return feet;
    }
    void update(float dt) override {
        const bool down = world->held(Act::Dash), press = !std::exchange(was, down) && down;
        wait -= dt;
        if (!world->walker() || world->riding() || !press || wait > 0)
            return;
        const auto from = world->middle(), way = unit(flat(length(world->way()) > 0 ? world->way() : world->aim()));
        const auto wall = world->physics().raycast(from, way, reach + .4f);
        for (float far = wall ? wall->distance - .4f : reach; far > .5f; far -= .25f)
            if (const auto feet = room(from + way * far)) {
                world->place(*feet), wait = again;
                if (!world->object(self).sound.file.empty())
                    world->play(self);
                return;
            }
    }
};
Script script({"TeleportBlinkComponent",
               "The player is somewhere else at once with Q, but not behind a wall",
               {{"reach", 7, 1, 200, false, "Meters"},
                {"again", 2, 0, 600, false, "Seconds until the next one"}},
               ComponentType::Needs::Nothing,
               makeBehaviour<Code>});
}
