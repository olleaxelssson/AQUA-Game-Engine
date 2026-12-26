#include <engine/component.hpp>
#include <engine/math.hpp>
using namespace engine;
namespace {
struct Code : Behaviour {
    float speed, ahead, at = 0;
    bool turn, loop;
    int channel;
    std::string name;
    std::vector<Vec3> points, line;
    std::vector<float> far;
    explicit Code(const Component& c)
        : speed(c.values.at("speed")), ahead(c.values.at("ahead")), turn(c.values.at("turn") > 0), loop(c.values.at("loop") > 0), channel(int(c.values.at("channel"))), name(c.text) {}
    void start() override {
        if (world->object(self).parent >= 0)
            throw std::runtime_error("it must have no parent");
        for (auto i : world->find(name))
            if (i != self)
                points.push_back(world->position(i));
        if (name.empty() || points.size() < 2)
            throw std::runtime_error("write the name that at least two objects along the way have");
        const int n = int(points.size()), parts = loop ? n : n - 1;
        auto point = [&](int i) { return points[size_t(loop ? (i + n) % n : std::clamp(i, 0, n - 1))]; };
        for (int i = 0; i < parts; i++)
            for (int k = 0; k < 24; k++) {
                const float t = float(k) / 24;
                const auto a = point(i - 1), b = point(i), c = point(i + 1), d = point(i + 2);
                line.push_back((b * 2 + (c - a) * t + (a * 2 - b * 5 + c * 4 - d) * (t * t) + (b * 3 - a - c * 3 + d) * (t * t * t)) * .5f);
            }
        line.push_back(point(parts));
        far.push_back(0);
        for (size_t i = 1; i < line.size(); i++)
            far.push_back(far.back() + length(line[i] - line[i - 1]));
        at = ahead;
        if (far.back() < .01f)
            throw std::runtime_error("the objects along the way are all in one place");
    }
    Vec3 place(float to) const {
        const size_t i = size_t(std::clamp<ptrdiff_t>(std::upper_bound(far.begin(), far.end(), to) - far.begin(), 1, ptrdiff_t(far.size()) - 1));
        return mix(line[i - 1], line[i], std::clamp((to - far[i - 1]) / std::max(far[i] - far[i - 1], 1e-6f), 0.f, 1.f));
    }
    void update(float dt) override {
        const float whole = far.back();
        if (!channel || world->on(channel))
            at += speed * dt;
        at = loop ? std::fmod(at + whole, whole) : std::clamp(at, 0.f, whole);
        auto t = world->object(self).transform;
        const auto way = place(std::min(at + .1f, whole)) - place(std::max(at - .1f, 0.f));
        if (turn && length(way) > 0)
            world->plane() == Plane::None ? t.rotation.y += wrap(-std::atan2(way.x, way.z) - t.rotation.y) : t.rotation.z += wrap(-std::atan2(way.y, way.x) - t.rotation.z);
        world->move(self, place(at), t.rotation);
    }
    std::vector<float> save() const override { return {at}; }
    void inspect(Values& v) override { v("at", at); }
    void load(const std::vector<float>& v) override { at = v.at(0); }
};
Script script({.name = "SplineFollowerComponent",
               .help = "Moves along a smooth curve: carts, trains and cameras. Text: the name that all the places have. Their order in the hierarchy counts",
               .fields = {{"speed", 4, -200, 200, false, "Meters per second"},
                          {"loop", 1, 0, 1, true, "From the last place to the first again. Off: it stops at the end"},
                          {"turn", 1, 0, 1, true, "Look where it goes"},
                          {"ahead", 0, 0, 100000, false, "Meters from the first object where it starts, for the wagons of a train"},
                          {"channel", 0, 0, 64, true, "Only while this channel is on. 0: always"}},
               .needs = ComponentType::Needs::Still,
               .make = makeBehaviour<Code>,
               .text = true, .names = true});
}
