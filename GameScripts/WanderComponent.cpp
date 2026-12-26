#include <engine/component.hpp>
#include <engine/math.hpp>
using namespace engine;
namespace {
struct Code : Behaviour {
    float speed, radius, wait, left = 0;
    Vec3 home, to;
    std::minstd_rand random;
    explicit Code(const Component& c) : speed(c.values.at("speed")), radius(c.values.at("radius")), wait(c.values.at("wait")) {}
    void start() override {
        if (world->object(self).parent >= 0)
            throw std::runtime_error("it must have no parent");
        random.seed(unsigned(self + 1));
        home = to = world->object(self).transform.position;
    }
    void update(float dt) override {
        auto t = world->object(self).transform;
        const auto way = to - t.position;
        const float far = length(way);
        if (left > 0)
            left -= dt;
        else if (far < .01f) {
            const float angle = float(random() % 6283) / 1000, out = radius * std::sqrt(float(random() % 1001) / 1000);
            const float a = std::cos(angle) * out, b = std::sin(angle) * out;
            const auto next = home + (world->plane() == Plane::Above ? Vec3{a, b, 0} : Vec3{a, 0, world->plane() == Plane::None ? b : 0});
            const auto go = next - t.position;
            if (length(go) > .1f && !world->physics().raycast(t.position, go, length(go) + .5f, 0xffff, self))
                to = next, left = wait;
        } else {
            t.position = t.position + way * std::min(1.f, speed * dt / far);
            if (world->plane() == Plane::None)
                t.rotation.y += wrap(-std::atan2(way.x, way.z) - t.rotation.y) * std::min(1.f, dt * 8);
        }
        world->move(self, t.position, t.rotation);
    }
    std::vector<float> save() const override { return {to.x, to.y, to.z, left}; }
    void inspect(Values& v) override { v("to", to), v("left", left); }
    void load(const std::vector<float>& v) override { to = {v.at(0), v.at(1), v.at(2)}, left = v.at(3); }
};
Script script({"WanderComponent",
               "Walks to one place after another near its start: animals and people",
               {{"speed", 1.5f, 0, 50, false, "Meters per second"},
                {"radius", 5, .5f, 1000, false, "Meters from its start"},
                {"wait", 2, 0, 600, false, "Seconds at each place"}},
               ComponentType::Needs::Still,
               makeBehaviour<Code>});
}
