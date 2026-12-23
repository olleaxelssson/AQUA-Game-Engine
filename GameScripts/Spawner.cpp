#include <engine/component.hpp>
#include <engine/math.hpp>
using namespace engine;
namespace {
struct Code : Behaviour {
    float every, wide, deep, left;
    int channel;
    bool ready = false;
    std::string name;
    std::vector<size_t> all;
    std::minstd_rand random;
    explicit Code(const Component& c)
        : every(c.values.at("every")), wide(c.values.at("wide")), deep(c.values.at("deep")), left(every), channel(int(c.values.at("channel"))), name(c.text) {}
    void start() override {
        random.seed(unsigned(self + 1));
        for (auto i : world->find(name))
            if (i != self) {
                if (world->object(i).parent >= 0)
                    throw std::runtime_error(name + " must have no parent");
                if (world->object(i).body == Body::Fixed && world->object(i).components.empty())
                    throw std::runtime_error(name + " is static and has no component, so it cannot move. Set its body to Dynamic or None");
                all.push_back(i), world->show(i, false);
            }
        if (all.empty())
            throw std::runtime_error(name.empty() ? "write the name of the objects to bring" : "no other object is named " + name);
    }
    void update(float dt) override {
        if (channel && !world->on(channel))
            return;
        if ((left -= dt) > 0)
            return;
        left = every;
        const auto next = std::find_if(all.begin(), all.end(), [&](size_t i) { return world->hidden().contains(i); });
        if (next == all.end()) // They are all here.
            return;
        auto part = [&](float size) { return (float(random() % 10001) / 10000 - .5f) * size; };
        const float x = part(wide), z = part(deep);
        const auto at = world->position(self) + (world->plane() == Plane::Above ? Vec3{x, z, 0} : Vec3{x, 0, world->plane() == Plane::None ? z : 0});
        if (world->object(*next).body == Body::Dynamic) {
            auto pose = world->physics().pose(*next);
            world->show(*next, true);
            pose.position = at, pose.velocity = pose.spin = {};
            world->physics().pose(*next, pose);
        } else {
            world->move(*next, at, world->object(*next).transform.rotation);
            world->show(*next, true);
        }
    }
    std::vector<float> save() const override { return {left}; }
    void load(const std::vector<float>& v) override { left = v.at(0); }
};
Script script({.name = "Spawner",
               .help = "Brings objects, one after another: enemies, coins and crates. Text: the name that they all have. One that is gone can come again",
               .fields = {{"every", 2, .05f, 3600, false, "Seconds between two"},
                          {"wide", 4, 0, 1000, false, "Meters of the area along x"},
                          {"deep", 4, 0, 1000, false, "Meters of the area along z"},
                          {"channel", 0, 0, 64, true, "Only while this channel is on. 0: always"}},
               .make = makeBehaviour<Code>,
               .text = true});
} // namespace
