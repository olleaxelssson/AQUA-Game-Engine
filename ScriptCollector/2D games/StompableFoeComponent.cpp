#include <engine/component.hpp>
#include <engine/math.hpp>
using namespace engine;
namespace {
struct Code : Behaviour {
    float damage, height, points;
    std::string name;
    float last = 0, wait = 0;
    explicit Code(const Component& c) : damage(c.values.at("damage")), height(c.values.at("height")), points(c.values.at("points")), name(c.text) {}
    void sound() {
        if (!world->object(self).sound.file.empty())
            world->play(self);
    }
    void start() override {
        if (world->plane() != Plane::Side)
            throw std::runtime_error("it is for 2D levels from the side");
    }
    void update(float dt) override {
        auto* walker = world->walker();
        wait -= dt;
        if (!walker || world->hidden().contains(self))
            return;
        const auto feet = walker->feet(), size = world->object(self).transform.scale;
        const bool falls = feet.y < std::exchange(last, feet.y) - .5f * dt;
        const auto way = feet - world->position(self);
        if (std::abs(way.x) > size.x / 2 + .4f || way.y > size.y / 2 + .15f || way.y < -size.y / 2 - walker->height())
            return;
        if (falls && way.y > size.y * .1f) {
            world->show(self, false), world->launch(height), sound();
            if (!name.empty())
                world->keep(name, world->kept(name) + points);
        } else if (wait <= 0)
            wait = 1, world->hurt(player, damage, world->position(self));
    }
};
Script script({.name = "StompableFoeComponent",
               .help = "The player who falls onto it beats it and jumps off. From the side it hurts. For 2D from the side",
               .fields = {{"damage", 20, 0, 100000, false, "Health that it takes"},
                          {"height", 1.5f, 0, 100, false, "Meters that the player jumps up again"},
                          {"points", 1, -100000, 100000, false, "For beating it"}},
               .needs = ComponentType::Needs::Still,
               .make = makeBehaviour<Code>,
               .text = true});
}
