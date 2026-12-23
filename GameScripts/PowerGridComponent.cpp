#include <engine/component.hpp>
#include <engine/flat.hpp>
#include <engine/math.hpp>
using namespace engine;
namespace {
struct Code : Behaviour {
    float makes, reach, wait = 0;
    int channel;
    bool on = false;
    Particles wires;
    explicit Code(const Component& c) : makes(c.values.at("makes")), reach(c.values.at("reach")), channel(int(c.values.at("channel"))) {}
    static float of(const Component& c, const char* name) {
        if (const auto it = c.values.find(name); it != c.values.end())
            return it->second;
        for (auto& f : findComponent("PowerGridComponent")->fields)
            if (f.name == name)
                return f.value;
        return 0;
    }
    bool first() const {
        for (size_t i = 0; i < self; i++)
            if (findComponent(world->object(i), "PowerGridComponent") && !world->hidden().contains(i))
                return false;
        return true;
    }
    void join() {
        struct Pole {
            size_t object;
            Vec3 at, top;
            float makes, reach;
            bool in = false;
        };
        std::vector<Pole> all;
        for (size_t i = self; i < world->size(); i++)
            if (auto* c = findComponent(world->object(i), "PowerGridComponent"); c && !world->hidden().contains(i)) {
                const auto at = world->position(i);
                all.push_back({i, at, at + Vec3{0, world->object(i).transform.scale.y / 2, 0}, of(*c, "makes"), of(*c, "reach")});
            }
        for (size_t start = 0; start < all.size(); start++) {
            if (all[start].in)
                continue;
            std::vector<size_t> net{start};
            all[start].in = true;
            float sum = 0;
            for (size_t n = 0; n < net.size(); n++) {
                const auto a = all[net[n]];
                sum += a.makes;
                for (size_t k = 0; k < all.size(); k++) {
                    auto& b = all[k];
                    if (k == net[n] || length(b.at - a.at) > std::max(a.reach, b.reach))
                        continue;
                    if (k > net[n])
                        addLine(wires, a.top, b.top, {.08f, .08f, .1f}, .05f);
                    if (!std::exchange(b.in, true))
                        net.push_back(k);
                }
            }
            for (auto k : net)
                world->set(all[k].object, "PowerGridComponent", "on", sum >= 0);
        }
    }
    void update(float dt) override {
        if ((wait -= dt) > 0)
            return;
        wait = .25f, wires.all.clear();
        const bool shows = !world->hidden().contains(self);
        if (shows && first())
            join();
        const bool now = shows && of(*findComponent(world->object(self), "PowerGridComponent"), "on") > 0;
        if (channel && now != on)
            world->send(channel, now);
        on = now;
    }
    const Particles* particles() override { return &wires; }
};
Script script({"PowerGridComponent",
               "Objects with this near each other are one net. The channel is on while the net makes as much as it uses",
               {{"makes", -1, -100000, 100000, false, "What it gives, such as 10 for a windmill. Below 0: what it uses"},
                {"reach", 8, .1f, 1000, false, "Meters to the next one"},
                {"channel", 0, 0, 64, true, "On while it has power: lamps, doors, a ProductionQueueComponent. 0: none"}},
               ComponentType::Needs::Nothing,
               makeBehaviour<Code>});
}
