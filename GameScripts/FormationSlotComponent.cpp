#include <engine/component.hpp>
#include <engine/flat.hpp>
#include <engine/math.hpp>
using namespace engine;
namespace {
struct Code : Behaviour {
    enum Shape { Wedge, Line, Column, Ring } shape;
    float gap, speed, yaw = 0;
    int slot = 0, count = 0;
    std::string leader;
    std::optional<size_t> head;
    Vec3 last;
    bool known = false;
    Legs legs;
    explicit Code(const Component& c) : shape(Shape(int(c.values.at("shape")))), gap(c.values.at("gap")), speed(c.values.at("speed")), leader(c.text) {}
    void start() override {
        if (!leader.empty()) {
            const auto found = world->find(leader);
            if (found.empty())
                throw std::runtime_error("no object is named " + leader);
            head = found.front();
        }
        for (size_t i = 0; i < world->size(); i++)
            if (auto* c = findComponent(world->object(i), "FormationSlotComponent"); c && c->text == leader)
                i < self ? slot++ : 0, count++;
        legs.start(*world, self);
    }
    Vec3 place() const {
        const float side = slot % 2 ? 1.f : -1.f, row = float(slot / 2 + 1);
        switch (shape) {
        case Wedge: return {side * row * gap, 0, -row * gap};
        case Line: return {side * row * gap, 0, 0};
        case Column: return {0, 0, -float(slot + 1) * gap};
        default: return heading(float(slot) / float(std::max(count, 1)) * 2 * pi) * std::max(gap, gap * float(count) / (2 * pi));
        }
    }
    void update(float dt) override {
        if (world->hidden().contains(self) || (!head && !world->walker()))
            return;
        const auto to = head ? world->position(*head) : world->walker()->feet();
        if (known)
            if (const auto way = flat(to - last); length(way) > .3f * dt)
                yaw += wrap(yawOf(way) - yaw) * std::min(1.f, 4 * dt);
        last = to, known = true;
        const auto off = place();
        const auto ahead = heading(yaw), right = Vec3{ahead.z, 0, -ahead.x}, at = world->object(self).transform.position;
        const auto goal = to + right * off.x + ahead * off.z;
        const float far = length(world->ground(goal - at));
        if (far < .15f || !legs.go(*world, self, {goal.x, at.y, goal.z}, speed * std::clamp(far, .3f, 1.f), dt))
            legs.rest(*world, self);
    }
};
Script script({.name = "FormationSlotComponent",
               .help = "Objects with this keep their places around a leader. Text: the name of the leader. Without text it is the player",
               .fields = {{"shape", 0, 0, 3, true, "How they stand", "Wedge\0Line\0Column\0Ring\0"},
                          {"gap", 1.8f, .1f, 100, false, "Meters between two"},
                          {"speed", 6, .1f, 100, false, "Meters per second"}},
               .needs = ComponentType::Needs::Still,
               .make = makeBehaviour<Code>,
               .text = true,
               .walks = true, .names = true});
}
