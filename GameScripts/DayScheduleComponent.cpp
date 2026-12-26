#include <engine/component.hpp>
#include <engine/math.hpp>
using namespace engine;
namespace {
struct Code : Behaviour {
    float speed;
    std::string words;
    std::vector<std::pair<float, size_t>> plan;
    Legs legs;
    explicit Code(const Component& c) : speed(c.values.at("speed")), words(c.text) {}
    void start() override {
        for (auto& one : splitNames(words)) {
            char* end = nullptr;
            const float hour = std::strtof(one.c_str(), &end);
            const std::string name = *end == ' ' ? end + 1 : "";
            const auto places = world->find(name);
            if (end == one.c_str() || !(hour >= 0 && hour < 24) || name.empty() || places.empty())
                throw std::runtime_error("write hours and names of objects, for example: 8 Shop, 18 Home");
            plan.emplace_back(hour, places.front());
        }
        if (plan.empty())
            throw std::runtime_error("write hours and names of objects, for example: 8 Shop, 18 Home");
        std::sort(plan.begin(), plan.end());
        legs.start(*world, self);
    }
    void update(float dt) override {
        const float hour = world->air().hour;
        if (hour < 0)
            throw std::runtime_error("the level needs a Day");
        auto now = plan.back().second;
        for (auto& [from, place] : plan)
            if (hour >= from)
                now = place;
        const auto to = world->position(now), at = world->object(self).transform.position;
        const auto way = world->ground(to - at);
        const auto box = world->object(now).body == Body::None ? std::nullopt : world->physics().box(now);
        const float stop = box ? std::max(length(world->ground(box->axes[0])), length(world->ground(box->axes[2]))) + .8f : .3f;
        if (length(way) < stop || !legs.go(*world, self, {to.x, at.y, to.z}, speed, dt))
            legs.rest(*world, self);
    }
};
Script script({.name = "DayScheduleComponent",
               .help = "Walks to other places by the time of the Day. Text: 8 Shop, 18 Inn, 22 Home. These are hours and names of objects",
               .fields = {{"speed", 1.6f, .1f, 100, false, "Meters per second"}},
               .needs = ComponentType::Needs::Still,
               .make = makeBehaviour<Code>,
               .text = true,
               .walks = true, .names = true});
}
