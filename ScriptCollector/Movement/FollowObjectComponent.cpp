#include <engine/component.hpp>
#include <engine/math.hpp>
using namespace engine;
namespace {
struct Code : Behaviour {
    float distance, smooth;
    std::string name;
    size_t target = 0;
    explicit Code(const Component& c) : distance(c.values.at("distance")), smooth(c.values.at("smooth")), name(c.text) {}
    void start() override {
        if (world->object(self).parent >= 0)
            throw std::runtime_error("it must have no parent");
        const auto all = world->find(name);
        if (all.empty())
            throw std::runtime_error(name.empty() ? "write the name of an object" : "no object is named " + name);
        target = all[0];
    }
    void update(float dt) override {
        const auto to = world->position(target);
        auto t = world->object(self).transform;
        const auto way = to - t.position;
        if (const float far = length(way); far > distance)
            world->move(self, t.position + way * ((far - distance) / far * approach(1 / smooth, dt)), t.rotation);
    }
};
Script script({.name = "FollowObjectComponent",
               .help = "Goes behind another object, softly. Text: the name of that object",
               .fields = {{"distance", 2, 0, 1000, false, "Meters that it stays away"},
                          {"smooth", .4f, .01f, 60, false, "Seconds that it comes behind"}},
               .needs = ComponentType::Needs::Still,
               .make = makeBehaviour<Code>,
               .text = true, .names = true});
}
