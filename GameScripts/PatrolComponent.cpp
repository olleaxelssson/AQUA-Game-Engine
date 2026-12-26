#include <engine/component.hpp>
#include <engine/math.hpp>
using namespace engine;
namespace {
struct Code : Behaviour {
    float speed, wait, left = 0;
    bool turn;
    std::string name;
    std::vector<Vec3> places;
    size_t next = 0;
    explicit Code(const Component& c) : speed(c.values.at("speed")), wait(c.values.at("wait")), turn(c.values.at("turn") > 0), name(c.text) {}
    void start() override {
        if (world->object(self).parent >= 0)
            throw std::runtime_error("it must have no parent");
        for (auto i : world->find(name))
            if (i != self)
                places.push_back(world->position(i));
        if (places.empty())
            throw std::runtime_error(name.empty() ? "write the name of the objects that mark the way" : "no other object is named " + name);
    }
    void update(float dt) override {
        auto t = world->object(self).transform;
        const auto way = places[next] - t.position;
        const float far = length(way);
        if (left > 0)
            left -= dt;
        else if (far < .001f)
            next = (next + 1) % places.size(), left = wait;
        else {
            t.position = t.position + way * std::min(1.f, speed * dt / far);
            if (turn && world->plane() == Plane::None && length(flat(way)) > .01f)
                t.rotation.y += wrap(-std::atan2(way.x, way.z) - t.rotation.y) * std::min(1.f, dt * 8);
        }
        world->move(self, t.position, t.rotation);
    }
    std::vector<float> save() const override { return {float(next), left}; }
    void inspect(Values& v) override { v("next", next), v("left", left); }
    void load(const std::vector<float>& v) override { next = size_t(v.at(0)) % places.size(), left = v.at(1); }
};
Script script({.name = "PatrolComponent",
               .help = "Goes from place to place, again and again. Text: the name that all the places have. Their order in the hierarchy counts",
               .fields = {{"speed", 2, 0, 100, false, "Meters per second"},
                          {"wait", 1, 0, 600, false, "Seconds at each place"},
                          {"turn", 1, 0, 1, true, "Look where it goes. Off for a lift"}},
               .needs = ComponentType::Needs::Still,
               .make = makeBehaviour<Code>,
               .text = true, .names = true});
}
