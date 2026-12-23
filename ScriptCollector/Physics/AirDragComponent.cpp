#include <engine/component.hpp>
#include <engine/math.hpp>
using namespace engine;
namespace {
struct Code : Behaviour {
    float drag, turning;
    explicit Code(const Component& c) : drag(c.values.at("drag")), turning(c.values.at("turning")) {}
    void start() override {
        if (world->object(self).body != Body::Dynamic)
            throw std::runtime_error("give the object a Dynamic body");
    }
    void update(float dt) override {
        const auto now = world->physics().pose(self);
        world->physics().impulse(self, now.velocity * -(world->object(self).mass * approach(drag, dt)));
        world->physics().spin(self, now.spin * (1 - approach(turning, dt)));
    }
};
Script script({"AirDragComponent",
               "Air or water makes this dynamic object slower: a feather, a parachute or a thing in honey",
               {{"drag", 2, 0, 100, false, "How strong"},
                {"turning", 1, 0, 100, false, "How strong for its turning"}},
               ComponentType::Needs::Solid,
               makeBehaviour<Code>});
}
