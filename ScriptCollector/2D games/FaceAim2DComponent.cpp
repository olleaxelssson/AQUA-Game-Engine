#include <engine/component.hpp>
#include <engine/math.hpp>
using namespace engine;
namespace {
struct Code : Behaviour {
    float smooth;
    int what;
    explicit Code(const Component& c) : smooth(c.values.at("smooth")), what(int(c.values.at("what"))) {}
    void start() override {
        if (world->plane() == Plane::None)
            throw std::runtime_error("it is for 2D levels");
    }
    void update(float dt) override {
        if (!world->walker())
            return;
        const auto way = what == 0 ? world->aim() : world->middle() - world->position(self);
        if (std::abs(way.x) + std::abs(way.y) < .01f)
            return;
        auto t = world->object(self).transform;
        t.rotation.z += wrap(-std::atan2(way.y, way.x) - t.rotation.z) * approach(1 / smooth, dt);
        world->move(self, t.position, t.rotation);
    }
};
Script script({"FaceAim2DComponent",
               "Turns its right side to where the player goes, or to the player: a gun, an eye or an arrow",
               {{"what", 1, 0, 1, true, "What it turns to", "Where the player goes\0The player\0"},
                {"smooth", .08f, .001f, 60, false, "Seconds that it comes behind"}},
               ComponentType::Needs::Still,
               makeBehaviour<Code>});
}
