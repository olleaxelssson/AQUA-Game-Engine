#include <engine/component.hpp>
#include <engine/math.hpp>
using namespace engine;
namespace {
struct Code : Behaviour {
    float arm, angle, seconds, later, damage, reach;
    float time = 0, wait = 0;
    Transform home;
    explicit Code(const Component& c)
        : arm(c.values.at("arm")), angle(c.values.at("angle")), seconds(c.values.at("seconds")), later(c.values.at("later")), damage(c.values.at("damage")), reach(c.values.at("reach")) {}
    float away() const { return world->walker() ? length(world->middle() - world->position(self)) : 1e9f; }
    void sound() {
        if (!world->object(self).sound.file.empty())
            world->play(self);
    }
    void start() override { home = world->object(self).transform, time = -later; }
    void update(float dt) override {
        time += dt, wait -= dt;
        const float a = angle * pi / 180 * std::cos(time / seconds * 2 * pi);
        const Vec3 way{std::cos(home.rotation.y), 0, std::sin(home.rotation.y)};
        world->move(self, home.position + way * (arm * std::sin(a)) + Vec3{0, arm * (1 - std::cos(a)), 0}, home.rotation + Vec3{0, 0, -a});
        if (wait <= 0 && away() < reach)
            wait = .8f, world->hurt(player, damage, world->position(self)), sound();
    }
    std::vector<float> save() const override { return {time}; }
    void load(const std::vector<float>& v) override { time = v.at(0); }
};
Script script({"SwingingAxeComponent",
               "An axe or a hammer on a long arm that swings across the way and hurts the player. Its place is the lowest point",
               {{"arm", 4, .1f, 1000, false, "Meters"},
                {"angle", 60, 0, 180, false, "Degrees to each side"},
                {"seconds", 2.5f, .1f, 600, false, "For one swing to and fro"},
                {"later", 0, 0, 600, false, "Seconds that it is behind the others"},
                {"damage", 35, 0, 100000, false, "Health that it takes"},
                {"reach", 1.1f, .1f, 100, false, "Meters from its middle"}},
               ComponentType::Needs::Still,
               makeBehaviour<Code>});
}
