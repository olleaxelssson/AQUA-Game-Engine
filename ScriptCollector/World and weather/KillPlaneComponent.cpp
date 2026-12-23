#include <engine/component.hpp>
#include <engine/math.hpp>
using namespace engine;
namespace {
struct Code : Behaviour {
    float damage;
    bool objects;
    float wait = 0;
    explicit Code(const Component& c) : damage(c.values.at("damage")), objects(c.values.at("objects") > 0) {}
    void sound() {
        if (!world->object(self).sound.file.empty())
            world->play(self);
    }
    void update(float dt) override {
        wait -= dt;
        const float low = world->position(self).y;
        if (objects)
            for (size_t i = 0; i < world->size(); i++)
                if (world->object(i).body == Body::Dynamic && !world->hidden().contains(i) && world->position(i).y < low)
                    world->show(i, false);
        if (!world->walker() || world->walker()->feet().y > low || wait > 0)
            return;
        wait = .5f, sound();
        if (damage > 0)
            world->hurt(player, damage, world->position(self));
        world->sendBack();
    }
};
Script script({"KillPlaneComponent",
               "A player who is lower than this object goes back to the last checkpoint: water, lava or an endless hole",
               {{"damage", 0, 0, 100000, false, "Health that it takes in place of that. 0: always back"},
                {"objects", 1, 0, 1, true, "Dynamic objects that fall below it go away"}},
               ComponentType::Needs::Nothing,
               makeBehaviour<Code>});
}
