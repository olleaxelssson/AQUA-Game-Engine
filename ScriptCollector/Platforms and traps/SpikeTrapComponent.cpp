#include <engine/component.hpp>
#include <engine/math.hpp>
using namespace engine;
namespace {
struct Code : Behaviour {
    float height, out, in, later, damage, reach;
    float time = 0;
    bool struck = false;
    Vec3 home;
    explicit Code(const Component& c)
        : height(c.values.at("height")), out(c.values.at("out")), in(c.values.at("in")), later(c.values.at("later")), damage(c.values.at("damage")), reach(c.values.at("reach")) {}
    void sound() {
        if (!world->object(self).sound.file.empty())
            world->play(self);
    }
    void start() override { home = world->object(self).transform.position, time = -later; }
    void update(float dt) override {
        if ((time += dt) >= in + out)
            time = 0, struck = false;
        const bool up = time > in;
        const float part = up ? std::min(1.f, (time - in) / .08f) : 1 - std::min(1.f, std::max(time, 0.f) / .3f);
        world->move(self, home + Vec3{0, height * (time < 0 ? 0 : part), 0}, world->object(self).transform.rotation);
        if (!up || struck || !world->walker())
            return;
        const auto way = world->walker()->feet() - (home + Vec3{0, height, 0});
        if (length(flat(way)) < reach && std::abs(way.y) < height + .8f)
            struck = true, world->hurt(player, damage, home), sound();
    }
};
Script script({"SpikeTrapComponent",
               "Spikes that come out of the floor and go in again. They hurt the player who stands there. Put them into the floor",
               {{"height", .8f, .01f, 100, false, "Meters that they come up"},
                {"out", 1, .05f, 600, false, "Seconds outside"},
                {"in", 1.5f, .05f, 600, false, "Seconds inside"},
                {"later", 0, 0, 600, false, "Seconds to wait first, for a row of traps"},
                {"damage", 25, 0, 100000, false, "Health that it takes"},
                {"reach", .9f, .1f, 100, false, "Meters from its middle, along the ground"}},
               ComponentType::Needs::Still,
               makeBehaviour<Code>});
}
