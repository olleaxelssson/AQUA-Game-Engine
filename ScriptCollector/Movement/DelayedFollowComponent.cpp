#include <engine/component.hpp>
#include <engine/math.hpp>
#include <deque>
using namespace engine;
namespace {
struct Code : Behaviour {
    float delay;
    std::string name;
    size_t target = 0;
    float time = 0;
    std::deque<std::pair<float, Transform>> path;
    explicit Code(const Component& c) : delay(c.values.at("delay")), name(c.text) {}
    void start() override {
        if (world->object(self).parent >= 0)
            throw std::runtime_error("it must have no parent");
        const auto all = world->find(name);
        if (all.empty())
            throw std::runtime_error(name.empty() ? "write the name of an object" : "no object is named " + name);
        target = all[0];
    }
    void update(float dt) override {
        time += dt;
        const auto& o = world->object(target);
        path.push_back({time, {world->position(target), o.transform.rotation}});
        while (path.size() > 1 && path[1].first <= time - delay)
            path.pop_front();
        if (path.front().first <= time - delay)
            world->move(self, path.front().second.position, path.front().second.rotation);
    }
};
Script script({.name = "DelayedFollowComponent",
               .help = "Takes the same way as another object, some time later: a shadow, a ghost or a second wagon. Text: the name of that object",
               .fields = {{"delay", 1, .05f, 60, false, "Seconds later"}},
               .needs = ComponentType::Needs::Still,
               .make = makeBehaviour<Code>,
               .text = true, .names = true});
}
