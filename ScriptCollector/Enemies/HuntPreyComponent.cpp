#include <engine/component.hpp>
#include <engine/math.hpp>
using namespace engine;
namespace {
struct Code : Behaviour {
    float speed, sees, damage, again;
    std::vector<std::string> names;
    float wait = 0;
    std::vector<size_t> all;
    Legs legs;
    explicit Code(const Component& c)
        : speed(c.values.at("speed")), sees(c.values.at("sees")), damage(c.values.at("damage")), again(c.values.at("again")), names(splitNames(c.text)) {}
    void sound() {
        if (!world->object(self).sound.file.empty())
            world->play(self);
    }
    void start() override {
        if (world->object(self).parent >= 0)
            throw std::runtime_error("it must have no parent");
        if (names.empty())
            throw std::runtime_error("write the names of the objects");
        legs.start(*world, self);
        for (auto& name : names)
            for (auto i : world->find(name))
                if (i != self)
                    all.push_back(i);
    }
    void update(float dt) override {
        wait -= dt;
        std::optional<size_t> prey;
        float least = sees;
        for (auto i : all)
            if (const float far = length(world->position(i) - world->position(self)); far < least && !world->hidden().contains(i))
                prey = i, least = far;
        if (!prey)
            return;
        const auto t = world->object(*prey).transform.scale;
        if (least > .9f + std::max(t.x, t.z) / 2)
            return void(legs.go(*world, self, world->position(*prey), speed, dt));
        legs.rest(*world, self);
        if (wait <= 0)
            wait = again, world->hurt(*prey, damage, world->position(self)), sound();
    }
};
Script script({.name = "HuntPreyComponent",
               .help = "Hunts the nearest object with one of the names in the text and not the player: a fox and hens. Those need HealthComponent",
               .fields = {{"speed", 4, 0, 50, false, "Meters per second"},
                          {"sees", 15, .1f, 1000, false, "Meters"},
                          {"damage", 20, 0, 100000, false, "Health that it takes"},
                          {"again", 1, .1f, 60, false, "Seconds between two bites"}},
               .needs = ComponentType::Needs::Still,
               .make = makeBehaviour<Code>,
               .text = true});
}
