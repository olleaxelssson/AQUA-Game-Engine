#include <engine/component.hpp>
#include <engine/math.hpp>
using namespace engine;
namespace {
struct Code : Behaviour {
    float every, wide, deep, left;
    int channel;
    int total, done, copies, brought = 0;
    bool sent = false;
    std::string name;
    std::vector<size_t> all;
    std::minstd_rand random;
    explicit Code(const Component& c)
        : every(c.values.at("every")), wide(c.values.at("wide")), deep(c.values.at("deep")), left(every), channel(int(c.values.at("channel"))), total(int(c.values.at("total"))), done(int(c.values.at("done"))), copies(int(c.values.at("copies"))), name(c.text) {}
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
        for (int k = int(all.size()); k < copies; k++)
            world->copy(all[0]);
    }
    void made(size_t object) override { all.push_back(object); }
    void update(float dt) override {
        if (channel && !world->on(channel))
            return;
        if (total && brought >= total) {
            if (done && !sent && std::all_of(all.begin(), all.end(), [&](size_t i) { return world->hidden().contains(i); }))
                world->send(done, sent = true);
            return;
        }
        if ((left -= dt) > 0)
            return;
        left = every;
        const auto next = std::find_if(all.begin(), all.end(), [&](size_t i) { return world->hidden().contains(i); });
        if (next == all.end())
            return;
        auto part = [&](float size) { return (float(random() % 10001) / 10000 - .5f) * size; };
        const float x = part(wide), z = part(deep);
        const auto at = world->position(self) + (world->plane() == Plane::Above ? Vec3{x, z, 0} : Vec3{x, 0, world->plane() == Plane::None ? z : 0});
        world->bring(*next, at), brought++;
    }
    std::vector<float> save() const override { return {left, float(brought), float(sent)}; }
    void inspect(Values& v) override { v("left", left), v("brought", brought), v("sent", sent); }
    void load(const std::vector<float>& v) override {
        left = v.at(0);
        if (v.size() > 2)
            brought = int(v[1]);
        if (v.size() > 2 && v[2] > 0 && done)
            world->send(done, sent = true);
    }
};
Script script({.name = "SpawnerComponent",
               .help = "Brings objects, one after another: enemies, coins and crates. Text: the name that they all have. One that is gone can come again",
               .fields = {{"every", 2, .05f, 3600, false, "Seconds between two"},
                          {"wide", 4, 0, 1000, false, "Meters of the area along x"},
                          {"deep", 4, 0, 1000, false, "Meters of the area along z"},
                          {"channel", 0, 0, 64, true, "Only while this channel is on. 0: always"},
                          {"total", 0, 0, 100000, true, "How many in all, for a wave. 0: without an end"},
                          {"done", 0, 0, 64, true, "On when all of the wave are gone. 0: none"},
                          {"copies", 0, 0, 2000, true, "Makes copies until there are this many. 0: only those in the level"}},
               .make = makeBehaviour<Code>,
               .text = true, .names = true});
}
