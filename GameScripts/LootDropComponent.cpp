#include <engine/component.hpp>
#include <engine/math.hpp>
using namespace engine;
namespace {
struct Code : Behaviour {
    std::string name;
    float chance, speed;
    int count, copies;
    std::optional<bool> was;
    std::vector<size_t> all;
    std::minstd_rand random;
    explicit Code(const Component& c) : name(c.text), chance(c.values.at("chance") / 100), speed(c.values.at("speed")), count(int(c.values.at("count"))), copies(int(c.values.at("copies"))) {}
    void start() override {
        random.seed(unsigned(self + 1));
        for (auto i : world->find(name))
            if (i != self) {
                if (world->object(i).parent >= 0)
                    throw std::runtime_error(name + " must have no parent");
                all.push_back(i), world->show(i, false);
            }
        if (all.empty())
            throw std::runtime_error(name.empty() ? "write the name of the objects to drop" : "no other object is named " + name);
        for (int k = int(all.size()); k < copies; k++)
            world->copy(all[0]);
    }
    void made(size_t object) override { all.push_back(object); }
    float part() { return float(random() % 2001) / 1000 - 1; }
    void update(float) override {
        const bool now = world->hidden().contains(self);
        if (!std::exchange(was, now).value_or(true) && now)
            for (int k = 0; k < count; k++) {
                if (float(random() % 10000) / 10000 >= chance)
                    continue;
                const auto next = std::find_if(all.begin(), all.end(), [&](size_t i) { return world->hidden().contains(i); });
                if (next == all.end())
                    return;
                const auto side = world->plane() == Plane::Above ? Vec3{part(), part(), 0} : Vec3{part(), 0, world->plane() == Plane::None ? part() : 0};
                const auto up = Vec3{0, world->plane() == Plane::Above ? 0.f : speed, 0};
                world->bring(*next, world->position(self) + side * (count > 1 ? .4f : 0.f), side * speed + up);
            }
    }
};
Script script({.name = "LootDropComponent",
               .help = "Drops things when this object goes away: loot from an enemy, or the pieces of a crate. Text: the name that they all have. They hide until then",
               .fields = {{"count", 1, 1, 200, true, "How many"},
                          {"chance", 100, 0, 100, false, "Percent, for each one"},
                          {"speed", 2.5f, 0, 100, false, "Meters per second that dynamic ones fly apart"},
                          {"copies", 0, 0, 2000, true, "Makes copies until there are this many. 0: only those in the level"}},
               .make = makeBehaviour<Code>,
               .text = true, .names = true});
}
