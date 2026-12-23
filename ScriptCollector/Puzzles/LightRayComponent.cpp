#include <engine/component.hpp>
#include <engine/math.hpp>
using namespace engine;
namespace {
struct Code : Behaviour {
    float length, size;
    int times, channel;
    Color color;
    std::vector<std::string> names;
    Particles ray;
    bool sent = false;
    explicit Code(const Component& c)
        : length(c.values.at("length")), size(c.values.at("size")), times(int(c.values.at("times"))), channel(int(c.values.at("channel"))), color{c.values.at("red"), c.values.at("green"), c.values.at("blue")}, names(splitNames(c.text)) {}
    void sound() {
        if (!world->object(self).sound.file.empty())
            world->play(self);
    }
    void tell(bool now) {
        if (channel && now != sent)
            world->send(channel, sent = now);
    }
    void start() override {
        if (world->plane() != Plane::None)
            throw std::runtime_error("it is for 3D levels");
        if (names.size() != 2)
            throw std::runtime_error("write the name of the mirrors and that of the goal, such as: Mirror, Goal");
    }
    void update(float) override {
        const auto m = world->pose(self);
        auto from = world->position(self), way = unit(Vec3{m.m[8], m.m[9], m.m[10]});
        float left = length;
        size_t last = self;
        bool hits = false;
        ray.all.clear(), ray.glow = 4;
        for (int i = 0; i <= times && left > 0; i++) {
            const auto hit = world->physics().raycast(from, way, left, 0xffff, last);
            const auto to = hit ? hit->point : from + way * left;
            if (ray.all.size() < 3000)
                addLine(ray, from, to, color, size);
            if (!hit)
                break;
            left -= hit->distance;
            const auto& name = world->object(hit->object).name;
            if (name == names[1])
                hits = true;
            if (name != names[0])
                break;
            way = way + hit->normal * (-2 * dot(way, hit->normal)), from = to + hit->normal * .01f, last = hit->object;
        }
        if (hits && !sent)
            sound();
        tell(hits);
    }
    const Particles* particles() override { return &ray; }
};
Script script({.name = "LightRayComponent",
               .help = "A ray along its blue axis that mirrors throw back. A channel is on while it hits its goal. Text: the name of the mirrors, and that of the goal. Both need a body",
               .fields = {{"length", 40, 1, 1000, false, "Meters"},
                          {"times", 8, 0, 32, true, "How often mirrors can throw it back"},
                          {"size", .08f, .01f, 10, false, "Meters across"},
                          {"red", 1, 0, 1, false, "Color"},
                          {"green", .9f, 0, 1, false, "Color"},
                          {"blue", .5f, 0, 1, false, "Color"},
                          {"channel", 1, 0, 64, true, "On while the ray hits its goal"}},
               .make = makeBehaviour<Code>,
               .text = true});
}
