#include <engine/component.hpp>
#include <engine/math.hpp>
using namespace engine;
namespace {
struct Code : Behaviour {
    float speed, up, reach;
    float wait = 0;
    explicit Code(const Component& c) : speed(c.values.at("speed")), up(c.values.at("up")), reach(c.values.at("reach")) {}
    float away() const { return world->walker() ? length(world->middle() - world->position(self)) : 1e9f; }
    void sound() {
        if (!world->object(self).sound.file.empty())
            world->play(self);
    }
    void start() override {
        if (world->object(self).body != Body::Dynamic)
            throw std::runtime_error("give the object a Dynamic body");
    }
    void update(float dt) override {
        wait -= dt;
        if (wait > 0 || !world->walker() || length(world->way()) < .5f || away() > reach + world->object(self).transform.scale.x / 2)
            return;
        const auto way = unit(world->way());
        if (dot(way, unit(world->ground(world->position(self) - world->middle()))) < .2f)
            return;
        wait = .4f, sound();
        world->physics().impulse(self, (way * speed + Vec3{0, world->plane() == Plane::Above ? 0 : speed * up, 0} - world->physics().velocity(self)) * world->object(self).mass);
    }
};
Script script({"KickableBallComponent",
               "The player who runs against this dynamic object kicks it ahead: a football or a can",
               {{"speed", 7, .1f, 200, false, "Meters per second"},
                {"up", .35f, 0, 5, false, "Times the speed that it also goes up"},
                {"reach", .9f, .1f, 10, false, "Meters from the player"}},
               ComponentType::Needs::Solid,
               makeBehaviour<Code>});
}
