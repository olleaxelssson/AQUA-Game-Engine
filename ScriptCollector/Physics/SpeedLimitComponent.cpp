#include <engine/component.hpp>
#include <engine/math.hpp>
using namespace engine;
namespace {
struct Code : Behaviour {
    float most;
    bool level;
    explicit Code(const Component& c) : most(c.values.at("most")), level(c.values.at("level") > 0) {}
    void start() override {
        if (world->object(self).body != Body::Dynamic)
            throw std::runtime_error("give the object a Dynamic body");
    }
    void update(float) override {
        auto v = world->physics().velocity(self);
        const auto way = level ? world->ground(v) : v;
        if (const float speed = length(way); speed > most)
            world->physics().impulse(self, way * ((most / speed - 1) * world->object(self).mass));
    }
};
Script script({"SpeedLimitComponent",
               "This dynamic object cannot get faster than this: a ball, a cart or a car",
               {{"most", 5, .01f, 1000, false, "Meters per second"},
                {"level", 0, 0, 1, true, "It only counts the speed along the ground, so that it can fall fast"}},
               ComponentType::Needs::Solid,
               makeBehaviour<Code>});
}
